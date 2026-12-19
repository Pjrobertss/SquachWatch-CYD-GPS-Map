# Freenove 3.5" with GPS: a build guide

This fork adds a GPS module, a bigger battery and a map to
[SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) on the
Freenove ESP32-S3 3.5". SquachWatch is TalkingSasquach's project, and so is
nearly everything here; this is a modified version, not an official release.
For anything that is not about the GPS, start with the [README](../README.md).

It has been built and driven with once, on the parts below. Other parts may
work and have not been tried.

<p align="center">
  <img src="gps_map.png" width="640"
       alt="The MAP screen three ways: following the board, dragged to look back along the route, and zoomed out with a pin picked from a crowd">
</p>

The map following the board, dragged, and zoomed out with one pin of nine
picked. These are from the simulator, with made-up places.

## Parts

| Part | What was used |
|---|---|
| Board | Freenove ESP32-S3 Display 3.5", FNK0104N |
| GPS | Beitian BK-280, 28 x 28 x 8.4 mm, serial at 115200 baud as it arrived |
| Battery | 125054 LiPo pouch, 3.7 V, 4000 mAh. The one used measured 52.2 x 50.3 x 11.4 mm |
| Card | microSD, for the wardrive log |
| Case | a remix of TalkingSasquach's 3.5" case, see [below](#the-case) |
| Small things | the cable for the board's UART port, a battery plug that fits the board, soft foam |

## Wiring the GPS

The module plugs into the board's UART port. Four wires:

| BK-280 | Board | |
|---|---|---|
| V | 5V | power |
| G | GND | ground |
| T | RXD (GPIO44) | the module talks, the board listens |
| R | TXD (GPIO43) | lets the board put the module to sleep |
| P | not connected | a pulse each second, not used |
| B | not connected | backup power. **Do not put 5 V on it** |

- Go by the letters printed on the module, not the wire colours, and check
  which way up it is: turned over, the row of pins reads backwards.
- T goes to RXD and R goes to TXD. Swapped, the board hears nothing.
- Without the R wire the GPS still works, but keeps running, and draining the
  battery, when the board is off.
- The antenna is the side **without** the label. It faces the sky.

## The battery

The 125054 is much thicker than the 6 mm cell this case was first used with,
and most of the case's extra size is there for it.

- **Check the polarity before plugging it in.** Match the battery's red and
  black to the **+** and **-** printed beside the board's BAT socket. Plugs that
  fit are sold wired both ways round, and the wrong way can destroy the board.
- If the plug has to be changed, cut and solder one wire at a time, so the two
  battery leads can never touch.
- Use a cell with a protection circuit.
- Never squeeze, bend or puncture it. Leave some room for swelling, and use
  foam only to stop it sliding.
- The name means about 12.5 x 50 x 54 mm, and the cell used here is smaller
  than that. Measure yours before printing a case around it.

The board has no power switch. Holding BOOT for three seconds is POWER OFF, a
deep sleep that still draws a little. How long the battery lasts, on or off,
has not been measured.

## The case

| | Length | Width | Depth |
|---|---|---|---|
| Original 3.5" case | 108.1 mm | 63.1 mm | 19.4 mm |
| This one | 139.9 mm | 68.1 mm | 23.4 mm |

- **Longer by 31.8 mm**, at the end away from the USB-C, where the GPS lies flat
  with its antenna toward the screen side.
- **Wider by 5 mm**, for the battery and for the GPS wires to run beside it.
- **Deeper by 4 mm**, for the battery's thickness.
- A notch inside the wall for the UART plug, which sticks out past the board.

The case files are not in this repository.

## What the GPS adds

- **Alerts say where.** An alert card has an AT row with the position it was
  caught at. Privacy mode rounds it to about a kilometre.
- **The GPS screen** shows the fix, satellites, speed, heading, and whether the
  module is being heard at all.
- **The MAP screen** draws your route and a pin for each detection, at the spot
  where its signal was strongest. There are no streets on it.
  - Drag to move it. **ME** goes back to following you.
  - **+** and **-** zoom.
  - Tap a pin to see what it is. Where pins are crowded, tap the same spot again
    for the next one; the box counts them, as in 2/9.
  - The route and pins are kept in memory only. A restart clears them.
- **Wardriving**, which SquachWatch already had, writes to the SD card in
  WiGLE's format. This fork gives the GPS a bigger buffer and the log a longer
  queue, which ended the lost rows seen on this board.
- **POWER OFF puts the GPS to sleep too**, with the R wire connected. It
  remembers the satellites: on the bench a fix came back 5 seconds after waking.

A wardrive file is a record of where you have been, home included. Look at it
before you share or upload it.

## Build and flash

There is no ready-made download. With [PlatformIO](https://platformio.org/)
installed and the board on USB:

```
pio run -e freenove-s3-35-gps -t upload
```

[BUILD.md](BUILD.md) has the rest. The GPS settings are the
`freenove-s3-35-gps` section of `platformio.ini`.

**Do not use UPDATE FIRMWARE on the board or the web flasher afterwards.** They
install the official firmware, which replaces this one.

## Checking it

Open a serial console at 115200 baud and type `GPS STATUS`.

| It says | It means |
|---|---|
| raw bytes 0 | nothing is arriving: check V and G, then that T goes to RXD |
| good sentences climbing, used 0 | the wiring is right; give it a view of the sky |
| fixed at ... | working |

The very first fix took about five minutes by a window. `GPS SLEEP` and
`GPS WAKE` test the R wire: after `GPS SLEEP` the raw bytes stop climbing.

## Credit and licence

SquachWatch-CYD is by TalkingSasquach and its contributors, and the
`freenove-s3-35-gps` build this started from is by bobsdinner-cell. The firmware
is under the GPL-3.0, like the original: see [LICENSE](../LICENSE). The case is
a remix of TalkingSasquach's on MakerWorld, which is CC BY-NC-SA.
