# UberWatch case: 3.2" capacitive ESP32-2432S032C

A two-part case for the Sunton / DIYmalls ESP32-2432S032C-I, the board the
[`cyd32c`](../../docs/BUILD.md) build is for. The front is black. The back is red,
with the hooded figure and the UberWatch name set into it in black. Closed, it is
108.1 × 63.1 × 21.6 mm.

![Front and back, apart, from behind](preview_assembly_back.png)

![Front and back, apart, showing the inside of the back](preview_assembly.png)

| Closed | Back |
|---|---|
| ![Closed](preview_closed.png) | ![Back](preview_back.png) |

## Files

| File | What |
|---|---|
| `UberWatch_RC4_Front.stl` | The front, ready to slice |
| `UberWatch_RC4_Rear-R+B.3mf` | The back in both colors, already lined up: red cover, black logo and name |
| `UberWatch_RC4_Rear-BASE.stl` | The red cover on its own |
| `UberWatch_RC4_Rear-LOGO.stl` | The black logo and name on their own |
| `UberWatch_RC4_Front.scad` | OpenSCAD source of the front |
| `UberWatch_RC4_Rear-R+B.scad` | OpenSCAD source of the back |
| `UberGuidoZ_silhouette.svg`, `UberWatch_Orbitron_engraving.svg` | The logo and the name, which the back's source loads. Keep them in the same folder |

## Parts to buy

**Screws**, 4 per case:

| | |
|---|---|
| Size | M3 × 19 mm recommended. M3 × 18 mm can work too |
| Type | Self-tapping, coarse thread for plastic |
| Head | Flat, countersunk, 90°, so it sits flush with the back |
| Drive | Phillips |

The length matters. The first 16 mm or so only crosses the case, and the post in the front
has 3.85 mm of thread depth after that:

| Length | Thread in the post | |
|---|---|---|
| 16 mm | None | Too short |
| 18 mm | About 2 mm | Can work, with less grip |
| **19 mm** | About 3 mm | **Recommended** |
| 20 mm | All of it | Can hit the front face. Shorten it by 1 mm |

These lengths come from the design files and have not been tested in a printed case yet.
Turn the first screw in slowly, and stop if it gets tight before the head is seated.

**Battery:**

| | |
|---|---|
| Model | 605060 |
| Type | Rechargeable lithium polymer (LiPo) |
| Voltage | 3.7 V |
| Capacity | 2500 mAh (9.25 Wh) |
| Size | 60 × 50 × 6 mm |

The walls inside the back were tested with this battery. Buy one with a protection
circuit, and check that its red and black wires match the + and - of the board's battery
socket before you plug it in: sellers do not all wire the plug the same way.

**Speaker:** [Adafruit 4227](https://www.adafruit.com/product/4227), 8 ohm, 1 W,
30 × 20 × 5 mm. Its cable is only about 10 mm long.
[Adafruit 3923](https://www.adafruit.com/product/3923) is the same size with a longer one.

## Print it

Print the front and the back as two separate jobs, both with the outside face down on a
textured PEI plate. The outsides get the same finish, and only the back needs color
changes. Neither needs supports.

| | Front | Back |
|---|---|---|
| File | `UberWatch_RC4_Front.stl` | `UberWatch_RC4_Rear-R+B.3mf` |
| Filament | Black PLA | Red PLA, with black PLA for the logo and name |
| Face down | The screen side | The logo side |
| Height | 20 mm, 100 layers | 9.75 mm, about 49 layers |
| Color changes | None | First three layers only |
| Plastic in the part | 17 cm³ or less | 12 cm³ or less of red, 0.4 cm³ of black |

The back also uses some of both colors for the prime tower and for flushing the nozzle.

### The front

1. Import `UberWatch_RC4_Front.stl` and check that the screen side is on the plate.
2. Give it black PLA.
3. Use the settings below, then slice and print.

### The back, with an AMS

1. Import `UberWatch_RC4_Rear-R+B.3mf`. Its two parts are already lined up, so do not
   move them apart. If the slicer asks whether to load them as one object with several
   parts, say yes.
2. The two parts share a name, and the branding's ends in `_2`. Give the rear body
   (`rear - two parts`) red PLA and the branding (`rear - two parts_2`) black PLA.
3. Turn the **prime tower** on.
4. Leave **flush into object's infill** and **supports** off.
5. Use the **calibrated flushing volumes**.
6. Keep the layer height and the initial layer height both at **0.20 mm**. The black is
   0.60 mm deep, which is exactly three layers.
7. Slice, then step through the preview. Layers 1 to 3 should show both colors, and
   everything from layer 4 up should be red only. If black shows up higher, check which
   part has which filament.

To start from the STLs instead, load `UberWatch_RC4_Rear-BASE.stl` (red) and
`UberWatch_RC4_Rear-LOGO.stl` (black) together, as one object with several parts.

**No AMS?** Give both parts the same filament for a one-color back. The logo and the name
will be hard to see, because they are flush with the surface.

### Filament

| Part | Filament |
|---|---|
| Front cover | Black PLA |
| Rear cover body | Red PLA |
| Logo and UberWatch lettering | Black PLA |

Use your calibrated filament profiles for temperatures, cooling and maximum volumetric
speed. PLA softens at around 55 to 60 °C, so do not leave the
case in a hot car or in strong sun. PETG stands more heat and bends more before it
breaks, but this case has only been printed in PLA, so the fit may need checking.

### Settings

For both halves, in Bambu Studio on an X1 Carbon:

| Quality | |
|---|---|
| Nozzle | 0.4 mm |
| Layer height | 0.20 mm |
| Initial layer height | 0.20 mm |
| Wall generator | Arachne |
| Seam position | Aligned |
| Ironing | Off |

| Strength | |
|---|---|
| Wall loops | 4 |
| Top shell layers | 5 |
| Bottom shell layers | 5 |
| Sparse infill density | 20% |
| Sparse infill pattern | Gyroid |
| Internal solid infill | Rectilinear |
| Top surface pattern | Monotonic |
| Bottom surface pattern | Monotonic |

| Speed | |
|---|---|
| Initial layer | 20 mm/s |
| Initial layer infill | 30 mm/s |
| Outer wall | 60 mm/s |
| Inner wall | 120 mm/s |
| Small perimeters | 50% |
| Top surface | 60 mm/s |
| Bridge | 30 mm/s |

The slow outer walls help the button openings, speaker clips and lettering come out clean.

| Support and adhesion | |
|---|---|
| Supports | Off |
| Brim | Off, unless a corner lifts |
| Raft | Off |

### Before you put it together

- Press the **PWR**, **B** and **R** tabs gently. Each should bend and spring back. If one
  is stuck, clear the thin slot around it with a knife.
- Check that the speaker clips and the four screw holes are free of strings.

## What it has

- **PWR** on the long side: a springy tab with a pusher behind it, over the board's SWT
  button.
- **B** and **R** on the back: springy tabs with posts that reach BOOT and RESET.
- Openings for **USB-C** and the **microSD card**.
- A grille and clips for the 30 × 20 mm **speaker**.
- Low walls that keep the **battery** in place beside the speaker.
- Four countersunk holes, 3.2 mm, for the **screws**. They go through the back and the
  board's corners into posts in the front, whose 2.7 mm holes the threads cut into.

What the buttons do is in the [README](../../README.md#modes).

## Put it together

1. Lay the front face down and set the board in it, screen down, on the four posts. Check
   that PWR clicks.
2. Press the speaker into its clips over the grille, and place the battery between its
   walls.
3. Plug both in and keep the wires clear of the B and R posts and the screw holes.
4. Close the back and put in the four screws. Stop when they are snug: the threads are
   plastic.

## Change it

The front's PWR button has its own settings at the top of its file: `pwr_tip_y` moves the
pusher (lower reaches further in) and `pwr_z` its height.

```bash
openscad -o UberWatch_RC4_Front.stl UberWatch_RC4_Front.scad
openscad -D 'part="rear"'  -o UberWatch_RC4_Rear-BASE.stl UberWatch_RC4_Rear-R+B.scad
openscad -D 'part="brand"' -o UberWatch_RC4_Rear-LOGO.stl UberWatch_RC4_Rear-R+B.scad
```

The PWR, B and R letters use the Liberation Sans font, so install it if your OpenSCAD lacks it.
