#include "frame.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace earth {
namespace {

// A small strict JSON reader. It accepts exactly what JavaScript's JSON.parse accepts (so the board and the
// emulator agree on every file), keeps only the fields the board needs, and checks the rest is well formed.

enum Kind { kNone, kNull, kBool, kNum, kStr, kArr, kObj };

struct Val {
  Kind kind = kNone;
  bool b = false;
  double num = NAN;
  char s[48];          // a short string, decoded; `sTooLong` if it didn't fit
  size_t sLen = 0;
  bool sTooLong = false;
  int count = 0;       // array length
  bool allShortStrings = true;
  char item[kButtons][16];
  size_t itemLen[kButtons];
};

struct Reader {
  const char* p;
  const char* end;
  void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
  bool lit(const char* w) {
    size_t n = strlen(w);
    if ((size_t)(end - p) < n || memcmp(p, w, n) != 0) return false;
    p += n;
    return true;
  }
};

int hexval(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// At an opening quote. Decodes into out[cap] (always terminated) and says if it didn't fit.
bool readString(Reader& r, char* out, size_t cap, size_t& len, bool& tooLong) {
  len = 0;
  tooLong = false;
  if (r.p >= r.end || *r.p != '"') return false;
  r.p++;
  auto put = [&](char c) {
    if (len + 1 < cap) out[len++] = c;
    else tooLong = true;
  };
  while (r.p < r.end) {
    unsigned char c = (unsigned char)*r.p++;
    if (c == '"') { out[len] = 0; return true; }
    if (c < 0x20) return false;
    if (c != '\\') { put((char)c); continue; }
    if (r.p >= r.end) return false;
    char e = *r.p++;
    switch (e) {
      case '"': put('"'); break;
      case '\\': put('\\'); break;
      case '/': put('/'); break;
      case 'b': put('\b'); break;
      case 'f': put('\f'); break;
      case 'n': put('\n'); break;
      case 'r': put('\r'); break;
      case 't': put('\t'); break;
      case 'u': {
        if (r.end - r.p < 4) return false;
        int v = 0;
        for (int i = 0; i < 4; i++) {
          int h = hexval(r.p[i]);
          if (h < 0) return false;
          v = v * 16 + h;
        }
        r.p += 4;
        put(v < 0x80 ? (char)v : (char)0x80);   // anything outside ASCII can't be a digit, a date or a colour
        break;
      }
      default: return false;
    }
  }
  return false;
}

bool readNumber(Reader& r, double& out) {
  const char* start = r.p;
  if (r.p < r.end && *r.p == '-') r.p++;
  if (r.p >= r.end) return false;
  if (*r.p == '0') r.p++;
  else if (*r.p >= '1' && *r.p <= '9') { while (r.p < r.end && *r.p >= '0' && *r.p <= '9') r.p++; }
  else return false;
  if (r.p < r.end && *r.p == '.') {
    r.p++;
    if (r.p >= r.end || *r.p < '0' || *r.p > '9') return false;
    while (r.p < r.end && *r.p >= '0' && *r.p <= '9') r.p++;
  }
  if (r.p < r.end && (*r.p == 'e' || *r.p == 'E')) {
    r.p++;
    if (r.p < r.end && (*r.p == '+' || *r.p == '-')) r.p++;
    if (r.p >= r.end || *r.p < '0' || *r.p > '9') return false;
    while (r.p < r.end && *r.p >= '0' && *r.p <= '9') r.p++;
  }
  char buf[64];
  size_t n = (size_t)(r.p - start);
  if (n >= sizeof buf) { out = NAN; return true; }   // well formed, but too long to be a field we use
  memcpy(buf, start, n);
  buf[n] = 0;
  out = strtod(buf, nullptr);
  return true;
}

bool readValue(Reader& r, Val& v, int depth);

bool readArray(Reader& r, Val& v, int depth) {
  r.p++;  // [
  v.kind = kArr;
  v.count = 0;
  v.allShortStrings = true;
  r.ws();
  if (r.p < r.end && *r.p == ']') { r.p++; return true; }
  while (true) {
    r.ws();
    Val item;
    if (!readValue(r, item, depth + 1)) return false;
    if (item.kind != kStr || item.sTooLong || item.sLen >= sizeof v.item[0]) v.allShortStrings = false;
    else if (v.count < kButtons) { memcpy(v.item[v.count], item.s, item.sLen + 1); v.itemLen[v.count] = item.sLen; }
    v.count++;
    r.ws();
    if (r.p >= r.end) return false;
    if (*r.p == ',') { r.p++; continue; }
    if (*r.p == ']') { r.p++; return true; }
    return false;
  }
}

bool readObject(Reader& r, int depth, Val* fields, const char* const* names, int nNames);

bool readValue(Reader& r, Val& v, int depth) {
  if (depth > 16) return false;   // the real file is two levels deep; this keeps the stack small
  r.ws();
  if (r.p >= r.end) return false;
  char c = *r.p;
  if (c == '{') { v.kind = kObj; return readObject(r, depth, nullptr, nullptr, 0); }
  if (c == '[') return readArray(r, v, depth);
  if (c == '"') { v.kind = kStr; return readString(r, v.s, sizeof v.s, v.sLen, v.sTooLong); }
  if (c == 't') { v.kind = kBool; v.b = true; return r.lit("true"); }
  if (c == 'f') { v.kind = kBool; v.b = false; return r.lit("false"); }
  if (c == 'n') { v.kind = kNull; return r.lit("null"); }
  v.kind = kNum;
  return readNumber(r, v.num);
}

// Reads an object. If `fields` is given, the value of each key in `names` lands in the matching field
// (the last one wins if a key repeats, as in JavaScript); every other value is checked and dropped.
bool readObject(Reader& r, int depth, Val* fields, const char* const* names, int nNames) {
  r.p++;  // {
  r.ws();
  if (r.p < r.end && *r.p == '}') { r.p++; return true; }
  while (true) {
    r.ws();
    char key[16];
    size_t keyLen;
    bool keyTooLong;
    if (!readString(r, key, sizeof key, keyLen, keyTooLong)) return false;
    r.ws();
    if (r.p >= r.end || *r.p != ':') return false;
    r.p++;
    int slot = -1;
    if (fields && !keyTooLong)
      for (int i = 0; i < nNames; i++)
        if (strcmp(key, names[i]) == 0) slot = i;
    Val v;
    if (!readValue(r, v, depth + 1)) return false;
    if (slot >= 0) fields[slot] = v;
    r.ws();
    if (r.p >= r.end) return false;
    if (*r.p == ',') { r.p++; continue; }
    if (*r.p == '}') { r.p++; return true; }
    return false;
  }
}

bool wholeNumber(const Val& v, uint64_t& out) {
  if (v.kind != kNum || !isfinite(v.num) || v.num < 0 || v.num != floor(v.num) || v.num > 9007199254740991.0) return false;
  out = (uint64_t)v.num;
  return true;
}

bool nineOf(const char* s, size_t len, const char* allowed) {
  if (len != (size_t)kTubes) return false;
  for (int i = 0; i < kTubes; i++)
    if (!s[i] || !strchr(allowed, s[i])) return false;
  return true;
}

int64_t daysFromCivil(int64_t y, unsigned m, unsigned d) {   // Howard Hinnant's algorithm
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}

int digits(const char*& p, const char* end, int n) {   // exactly n digits, or -1
  int v = 0;
  for (int i = 0; i < n; i++) {
    if (p >= end || *p < '0' || *p > '9') return -1;
    v = v * 10 + (*p++ - '0');
  }
  return v;
}

}  // namespace

bool parseIsoTime(const char* s, size_t n, int64_t& out) {
  const char *p = s, *end = s + n;
  int y = digits(p, end, 4), mo = 1, d = 1, h = 0, mi = 0, se = 0;
  if (y < 0) return false;
  if (p < end && *p == '-') { p++; if ((mo = digits(p, end, 2)) < 0) return false;
    if (p < end && *p == '-') { p++; if ((d = digits(p, end, 2)) < 0) return false; } }
  int64_t offset = 0;
  if (p < end && *p == 'T') {
    p++;
    if ((h = digits(p, end, 2)) < 0 || p >= end || *p++ != ':' || (mi = digits(p, end, 2)) < 0) return false;
    if (p < end && *p == ':') {
      p++;
      if ((se = digits(p, end, 2)) < 0) return false;
      if (p < end && *p == '.') { p++; if (p >= end || *p < '0' || *p > '9') return false; while (p < end && *p >= '0' && *p <= '9') p++; }
    }
    if (p < end && (*p == 'Z' || *p == 'z')) p++;
    else if (p < end && (*p == '+' || *p == '-')) {
      int sign = *p++ == '-' ? -1 : 1, oh, om;
      if ((oh = digits(p, end, 2)) < 0 || p >= end || *p++ != ':' || (om = digits(p, end, 2)) < 0 || oh > 23 || om > 59) return false;
      offset = sign * (oh * 3600 + om * 60);
    }
  }
  if (p != end) return false;
  if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 24 || mi > 59 || se > 59 || (h == 24 && (mi || se))) return false;
  out = daysFromCivil(y, (unsigned)mo, (unsigned)d) * 86400 + h * 3600 + mi * 60 + se - offset;
  return true;
}

bool parseHttpDate(const char* s, int64_t& out) {
  static const char* kMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4];
  int d, y, h, mi, se;
  if (!s || sscanf(s, "%*3s, %d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &se) != 6) return false;
  const char* at = strstr(kMonths, mon);
  if (!at || (at - kMonths) % 3) return false;
  out = daysFromCivil(y, (unsigned)((at - kMonths) / 3 + 1), (unsigned)d) * 86400 + h * 3600 + mi * 60 + se;
  return true;
}

const char* parseFrame(const char* text, size_t len, Frame& out) {
  if (!text || len == 0) return "the file is empty";
  if (len > kMaxFrameBytes) return "the file is too big";
  Reader r{text, text + len};
  if (len >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) r.p += 3;
  enum { V, SEQ, POLL, MADE, ERA, READY, GLOW, D, SLOW, NFIELDS };
  static const char* const kNames[NFIELDS] = {"v", "seq", "poll", "made", "era", "ready", "glow", "d", "slow"};
  Val f[NFIELDS];
  r.ws();
  if (r.p >= r.end) return "the file is empty";
  bool isObject = *r.p == '{';
  Val top;
  bool ok = isObject ? readObject(r, 0, f, kNames, NFIELDS) : readValue(r, top, 0);
  if (ok) { r.ws(); ok = r.p == r.end; }
  if (!ok) return "it isn't valid JSON";
  if (!isObject) return "the file must be one JSON object";

  Frame fr;
  uint64_t v;
  if (!wholeNumber(f[V], v) || v != 1) return "\"v\" must be 1";
  if (!wholeNumber(f[SEQ], fr.seq)) return "\"seq\" must be a whole number, 0 or more";
  if (!wholeNumber(f[POLL], fr.poll) || fr.poll < 60) return "\"poll\" must be a whole number of seconds, 60 or more";
  if (f[MADE].kind != kStr || f[MADE].sTooLong || !parseIsoTime(f[MADE].s, f[MADE].sLen, fr.made)) return "\"made\" must be a date and time";
  if (f[D].kind != kArr || f[D].count != kButtons) return "\"d\" must list four strings, one per button";
  if (f[SLOW].kind != kArr || f[SLOW].count != kButtons) return "\"slow\" must list four strings, one per button";
  if (!wholeNumber(f[ERA], fr.era)) return "\"era\" must be a whole number, 0 or more";
  if (f[READY].kind != kBool) return "\"ready\" must be true or false";
  fr.ready = f[READY].b;
  {
    const Val& g = f[GLOW];
    bool good = g.kind == kStr && !g.sTooLong && (g.sLen == 0 || (g.sLen == 6 && strspn(g.s, "0123456789abcdefABCDEF") == 6));
    if (!good) return "\"glow\" must be empty or six hex characters";
    memcpy(fr.glow, g.s, g.sLen + 1);
  }
  static const char* const kBadD[kButtons] = {"button 1: \"d\" must be nine characters, each 1 to 9 or \"-\"", "button 2: \"d\" must be nine characters, each 1 to 9 or \"-\"",
                                             "button 3: \"d\" must be nine characters, each 1 to 9 or \"-\"", "button 4: \"d\" must be nine characters, each 1 to 9 or \"-\""};
  static const char* const kBadSlow[kButtons] = {"button 1: \"slow\" must be nine characters, each 0 or 1", "button 2: \"slow\" must be nine characters, each 0 or 1",
                                                "button 3: \"slow\" must be nine characters, each 0 or 1", "button 4: \"slow\" must be nine characters, each 0 or 1"};
  for (int b = 0; b < kButtons; b++) {
    if (!f[D].allShortStrings || !nineOf(f[D].item[b], f[D].itemLen[b], "123456789-")) return kBadD[b];
    if (!f[SLOW].allShortStrings || !nineOf(f[SLOW].item[b], f[SLOW].itemLen[b], "01")) return kBadSlow[b];
    for (int t = 0; t < kTubes; t++) fr.d[b][t] = f[D].item[b][t] == '-' ? kDark : (int8_t)(f[D].item[b][t] - '0');
  }
  out = fr;
  return nullptr;
}

}  // namespace earth
