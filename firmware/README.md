# Controller firmware

The baseline code for the ESP32 inside the instrument: C++ on the Arduino framework, as Aaron proposed. It does everything in `docs/firmware-brief.md`: fetches the frame file over HTTPS, checks it, keeps the last good one in flash, runs the sweep, the walk, the lamp test, sleep and wake, and the covered-button reset.

It drives the tubes through two calls, "tube N, show digit D, LED colour" and "tube N, blank, LED colour" (`src/core/display.h`). Until Aaron's display modules exist, a stand-in driver prints those calls on the USB serial port, so the whole thing runs on a bare ESP32 board.

## How is it laid out?

| File | What it does |
|---|---|
| `src/core/frame.cpp` | The nine checks on the file. Refuses a bad file whole. |
| `src/core/sequencer.cpp` | The choreography: sweep, idle, walk, lamp test, sleep. A port of the emulator's. |
| `src/core/controller.cpp` | The rules around it: which file to fetch, the reset, losing contact, sending changes to the tubes. |
| `src/main.cpp` | The hardware: WiFi and HTTPS (on its own task, so a slow server never stalls the tubes), flash, buttons, motion sensor, reset lamp. |
| `src/config.h` | Every setting: the address, the timings, the pins. |
| `src/log_display.h` | The stand-in display driver. |

Everything in `src/core/` is plain C++ with no Arduino calls, so the desktop tests run exactly the code the board runs.

## How do I build it?

1. Install [PlatformIO](https://platformio.org/install/cli).
2. Copy `src/secrets.example.h` to `src/secrets.h` and put in the WiFi name and password.
3. `pio run -t upload`, then `pio device monitor` to watch it.

For the bench, set `FRAME_URL` in `src/config.h` to one of the test files in `public/test/`.

## How is it tested?

`node firmware/test/run-tests.js` (needs Node.js and a C++ compiler) builds a desktop simulator from `src/core/` and checks it against:

- the 25 bench test files: the ten good ones are accepted and the fifteen bad ones refused;
- the 12 recordings in `docs/sequences/`: same frame, same presses, and the tubes pass through the same digits within 50 ms of the emulator;
- 3,000 damaged copies of a frame file, which the board and the emulator must judge the same way;
- 200 random runs of presses, new frames, sleeps and lamp tests, in which no tube may ever skip a digit;
- the rules the recordings don't cover: the reset, a repeated `seq`, and losing contact.

The **Firmware** job on GitHub runs the same tests and builds for the ESP32 whenever any of this changes.

## Where does it differ from the brief?

- **No marker lamps.** They were dropped. The board still checks `slow` but doesn't use it. The one LED under each tube shows `glow`, and is off on the original scale.
- **Losing contact.** If no good file has arrived for a day, or the file's `made` time is more than 26 hours behind the server's clock (so the job that writes it has stopped), every tube walks to 0. 0 is never a reading, so it can only mean that. A good file brings the readings back.
- **The reset lamp** lights only once the next scale's file has actually been fetched, so pressing the covered button always does something when the lamp is on.
- **The server's certificate isn't checked.** The file is public and every byte is checked before use. Checking the certificate would risk stranding the board, years from now, on a certificate it doesn't recognise.

## What's still to come?

- The real display driver, once the module message format is settled with Aaron.
- What to do when a module reports a digit that didn't strike or a supply fault. For now the board logs it; the LED stays the reset colour.
- Setting up the WiFi without a computer, for whoever inherits it.
