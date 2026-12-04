# Firmware brief

This is what the board has to do, on one page. The reasons are in the longer notes; this is only the rules.

Everything here can be watched in the emulator at https://wocketfone.github.io/earth-dashboard/. Its timings are still being tuned by eye, so please keep them as settings.

The ESP32 does all of it, in C++ on the Arduino framework. The baseline code is in `firmware/`, tested against the files and recordings below.

## What does the board fetch?

One small JSON file, under 300 bytes, over HTTPS:

`https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/frame-N.json`

`N` is the scale the board is on. It starts at 0 and is kept in flash.

```json
{"v":1,"seq":12,"made":"2026-11-16T14:26:34.683Z","poll":3600,"era":0,"ready":false,"glow":"",
 "d":["488379667","587379665","467376776","555555555"],
 "slow":["000001110","000000000","000000000","000000000"]}
```

- **`d`** is four strings, for buttons 1 to 4. Each has nine characters, one per tube. A character is `1` to `9`, or `-` for a dark tube.
- **`slow`** is four strings in the same layout, each `0` or `1`. The marker lamps were dropped, so the board checks `slow` but doesn't use it.
- **Tube order in every string:** LITHO, OCEAN, ATMOS, CRYO, CHEMO, CYCLO, ANTH, PALIN, SOLAR.
- **`poll`** is how many seconds to wait before fetching again.
- **`seq`** goes up whenever anything changes. If it matches the last one seen for the same scale, there's nothing to do.

## What checks must the file pass?

Use the file only if every one of these holds. If any fails, throw the whole file away and keep showing the last good one.

1. It parses as one JSON object.
2. `v` is exactly 1.
3. `seq` is a whole number, 0 or more.
4. `poll` is a whole number, 60 or more.
5. `made` is a date and time.
6. `era` is a whole number, 0 or more. `ready` is true or false.
7. `glow` is empty, or exactly six hex characters.
8. `d` holds four strings of nine characters, each `1` to `9` or `-`.
9. `slow` holds four strings of nine characters, each `0` or `1`.

Ignore any field not listed here. A failed fetch, a timeout, or any answer other than 200 is treated the same as a bad file.

## What happens on a button press?

Every press of buttons 1 to 4 runs the same sequence on all nine tubes together.

| Step | What the tubes do | Timing |
|---|---|---|
| Sweep up | 0, 1, 2 … 9 | 220 ms a digit |
| Fall back | 8, 7, 6, 5 | 220 ms a digit |
| Idle | Hold at 5 | 2 s |
| Walk out | Each tube steps one digit a beat toward its reading | 700 ms a beat |

- **A tube whose reading is `-`** sweeps and idles with the rest, then goes dark on the first beat of the walk.
- **A tube never skips a digit** on the walk. The longest walk is four beats.
- **A press during the sweep or the idle** doesn't restart anything. It only changes which button's readings the walk goes to.
- **A press during the walk** starts the whole sequence again from the sweep.
- **0 is never a reading.** It only appears in the sweep and the lamp test.

## What else does it do?

- **New data while resting.** No sweep. Each tube that changed steps one digit a beat, 700 ms a beat, starting at once.
- **Sleep.** When the motion sensor has seen nobody for ten minutes, blank every tube, every LED and the reset lamp.
- **Wake.** On motion, run the full sequence with a 5 s idle. A button press while asleep does the same, for that button.
- **Lamp test.** Holding any button for 3 s shows 0 to 9 on every tube, 1 s a digit. Then every tube goes straight back to its reading. It also wakes a sleeping board.
- **Power-up.** Show the last good frame from flash, as for a wake, before WiFi is back.
- **Losing contact.** If no good file has arrived for a day, or the file's `made` time is more than 26 hours behind the server's clock (the job rewrites it at least every 20 hours, so it has stopped), every tube walks to 0, one digit a beat. 0 is never a reading, so it can only mean that. The next good file walks them back. The bench test files have fixed dates, so the second check is off for them.

## How does the reset work?

1. When `ready` is true in the file the board is on, fetch the next scale's file too. Once it has passed the checks, light the lamp by the covered button.
2. If the covered button is pressed while that lamp is lit, add 1 to the stored scale number, fetch `frame-N.json` for the new number, and run the full sequence with a 5 s idle.
3. If the lamp isn't lit, the covered button does nothing.
4. `glow` is the colour for the light at the base of each tube. Empty means off. It's empty on scale 0.

Each scale's file keeps its own `seq`, so `frame-1.json` starts again at 1. Compare `seq` only within one scale. The board never sends anything to the server.

## Which way up do the tubes go?

With 0 at the top. The digits only read upright that way, so 5, which is normal, sits at the bottom. The glow travels clockwise as the digit rises. Nothing in the frame file changes; this is only about how each tube is turned in its socket.

## What can I test against?

**Test files.** Made-up frames at fixed addresses, listed in `public/test/index.json`. Ten must be accepted and fifteen must be rejected. Each entry says what the tubes should show, or why the file is bad. They're served from:

`https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/test/`

- `spread.json` puts 1 to 9 across the tubes, which shows every digit and the wiring order.
- `moving.json` changes on the hour, so a board left resting shows the quiet walk with nobody pressing anything. GitHub sometimes runs late, so it can sit for two or three hours and then move several digits at once.
- `reset/frame-0.json` and `reset/frame-1.json` are a lit reset lamp and the scale it leads to.
- `bad/` holds the fifteen files to reject.

The emulator's address box offers all of them, so you can see what each should do.

**Recorded sequences.** `docs/sequences/` holds twelve recordings from the emulator: a press at rest, a wake, a press during each phase, new data at rest, the lamp test, dark tubes, sleep, and the reset. Each gives the frame, the presses, and every change to the nine digits and nine lamps with its time in milliseconds. Times are good to about 20 ms.

## What isn't settled?

- **The message to the display modules.** Each tube sits on its own module, on its own keyed ribbon cable from the motherboard, with its position set by the socket. The calls are "tube N, show digit D, LED colour" and "tube N, blank, LED colour". All nine must be able to change at the same moment, for the sweep. The speed, the bytes and how a module answers are Aaron's to define.
- **The LED.** It only ever carries the reset colour, set by the controller. A module never changes it by itself.
- **Faults.** Each module senses whether its tube struck, and whether its supply has failed, and reports that to the ESP32. What the board does about a fault isn't decided; for now it is logged.
