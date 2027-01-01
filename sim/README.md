# UberWatch emulator

Builds the firmware's real screen code for a PC, so a layout change can be looked
at without flashing a board. The display, touch, settings store and radios are
small stand-ins in this folder; everything drawn comes from `../src`.

```sh
make -C sim            # squachsim and squachsim-live (g++ and make; WSL on Windows)
```

## One screen to a PNG

```sh
./squachsim <screen> out.png [--portrait] [--size WxH] [--frames N]
```

Screens include `boot clear alert log hunt settings rawscan watchalert desk squad
compose meshmenu phone spectrum sensing update diagnostics colorcheck battery
watchlist`.
Environment variables add detail, for example `SQUACHSIM_LOOK=0..2` for the color
look and `SQUACHSIM_TAPS="x,y"` to tap before the picture is taken.

- `render_all.sh` draws every screen into a folder, `compare_shots.sh` compares two
  of those folders.
- `fit_check.sh` draws every screen at eight sizes and fails if any text runs off.

## The whole firmware

`squachsim-live` runs `main.cpp` itself. It reads commands on stdin and writes
frames to stdout: `D x y` finger down, `U` finger up, `S n` run n frames and send
one, `T AIRTAG` trigger a detection, `Q` quit.

## What it cannot tell you

Detections here are made up: nothing about the radios, the timing, the memory or
the matching of real signals is tested. Shapes are drawn by this folder's own
code, so edges and curves can differ slightly from the panel.
