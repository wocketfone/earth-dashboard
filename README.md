# Earth Dashboard

This repository feeds a wall instrument that shows how nine Earth systems compare with normal. The instrument has nine Philips Z550M "Pixie" tubes from the early 1960s. Each tube lights one digit, 1 to 9.

If you've found this because the instrument has stopped updating, start with "What do I do if it stops?" below.

## How do you read the instrument?

- **5 is normal.** Normal is the 2001–2020 value for that system.
- **Above 5 means more of the thing measured. Below 5 means less.** It never means better or worse.
- **1 and 9 mean "this far or further."**
- **A dark tube means there's no reading.**
- **A small lamp beside a tube** means its source reports more slowly than the button you pressed, or has gone quiet.

The nine tubes, in order: LITHO (earthquakes), OCEAN (sea temperature), ATMOS (air temperature), CRYO (sea ice), CHEMO (carbon dioxide), CYCLO (the El Niño cycle), ANTH (world electricity use), PALIN (renewable share of electricity), and SOLAR (sunspots). `docs/channel-names.md` explains the names.

The four buttons pick the time window: today, 90 days, a year, and the baseline.

## Where is the file the instrument reads?

https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/frame-0.json

The board inside the instrument fetches that address about once an hour. The file is tiny. It holds nine digits for each of the four buttons, and a few flags. `docs/mapping-rules.md` explains how a measurement becomes a digit.

## How does it stay up to date?

A job on GitHub runs twice an hour. It reads each data source, works out the digits, and saves the file if anything changed. Nobody has to do anything.

| Job | What it does | When |
|---|---|---|
| Build the frame | Reads the sources and publishes the file | Twice an hour, or by hand. GitHub sometimes skips a run; the next one catches up |
| Second timer | Starts "Build the frame" at different minutes, in case GitHub leaves the first timer unstarted | Twice an hour |
| Work out the normals | Recalculates "normal" from 2001–2020 | By hand only |
| Probe data sources | Tests each source and writes a report | By hand only |
| Rehearse a reset | Pretends a reset is due and reports what would happen. Changes nothing the instrument reads | By hand only |
| Publish the emulator | Puts the emulator on the web | Whenever the emulator changes |
| Firmware | Tests the controller code and builds it for the ESP32 | Whenever the firmware or its test files change |

To run one by hand: open the **Actions** tab, pick the job, and press **Run workflow**.

## What's in here?

- `fetcher/`: the code. `sources.js` lists every data address. `mapping.js` turns values into digits. `build.js` is the regular job.
- `data/normals-0.json`: what "normal" is for each tube. It's saved here so it survives even if a source's history disappears.
- `public/frame-0.json`: the file the instrument reads.
- `status/latest.json`: the real figures behind the digits, and a note for any tube in trouble. Look here first.
- `data/cache/`: kept copies of three large source files, so they're fetched once a day and still answer if their source is down.
- `data/year-history.csv`: one line a day, used to decide when the scale needs resetting.
- `docs/firmware-brief.md`: what the instrument's own board has to do, on one page.
- `firmware/`: the controller code for the ESP32, and its tests. `firmware/README.md` explains it.
- `public/test/`: made-up frames for bench testing a board. `index.json` in that folder lists them and says what each should do.
- `docs/sequences/`: recordings of exactly what the tubes do in twelve situations, for checking firmware against.
- `site/start/`: the start-here page for whoever inherits the instrument. It's a draft until the instrument is built.
- `docs/card/`: the draft text and QR code for the etched card on the bottom of the box. Parked until the build.
- `emulator/`: two web pages that imitate the tubes. The main one is live at https://wocketfone.github.io/earth-dashboard/ and has a button that fetches the real file and says whether the fetch was good. The single-tube one is at https://wocketfone.github.io/earth-dashboard/z550m.html.

## What happens at a reset?

If the planet moves so far that three or more tubes sit pinned at 1 or 9 for a whole year, the regular job builds a new scale by itself. Nobody has to run anything.

- A second file appears, `public/frame-1.json`, measured against the ten years ending that day.
- The first file starts saying `"ready": true`. That lights the lamp by the covered button on the instrument.
- When someone presses the covered button, the instrument switches to the new file. Until then it carries on as before.
- Both files keep updating on every run. The new normal is saved in `data/normals-1.json` and never changes.

The full rules are in `docs/mapping-rules.md`.

## What do I do if it stops?

1. **Open `status/latest.json`.** Each tube says whether its source answered, and why not if it didn't.
2. **Check the Actions tab.** A red cross on "Build the frame" means the job itself failed. Click it to read why.
3. **A source has probably moved.** Agencies change their file addresses every few years. Every address is in `fetcher/sources.js`. Find the new address, change that one line, and run "Probe data sources" to check it.
4. **GitHub pauses scheduled jobs on repositories with no activity for 60 days.** If that's happened, the Actions tab will offer a button to turn it back on. Turn on both "Build the frame" and "Second timer".
5. **GitHub sometimes just runs late.** Gaps of a few hours between runs are normal and do no harm. A whole day with no run is not normal.

When one source fails, the others carry on. That tube keeps its last reading and its lamp lights.

To test changes on your own computer, install Node.js and run the test files in `fetcher/`, for example `node fetcher/mapping.test.js`.

## What isn't finished?

- **The reset colours are placeholders.** They're the `GLOWS` list near the top of `fetcher/build.js`.
- **The controller firmware is a baseline.** It's in `firmware/` and runs on a bare ESP32, but the driver for Aaron's display modules is still to come.


## Who made it?

Atif, with boards by Aaron at oscilloclock.com, and software written with Claude.
