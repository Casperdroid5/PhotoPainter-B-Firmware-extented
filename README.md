# PhotoPainter B — enhanced firmware

A community firmware project for the Waveshare **PhotoPainter (B)**, with the
RP2350A microcontroller, 7.3-inch 800 × 480 six-colour E6 e-paper display and
microSD storage. It lets you copy normal photos directly to the frame, without
a desktop conversion step or hardware modifications.

## Download
[![Download firmware](https://img.shields.io/badge/Download-Firmware-blue?style=for-the-badge&logo=github)](../../releases)

## Feature comparison

| Feature                        | Original Waveshare | Extended firmware |
| ------------------------------ | :----------------: | :---------------: |
| Native JPEG and PNG playback   | ❌ | ✅ |
| Automatic conversion           | ❌ | ✅ |
| Prepared BMP playback          | ✅ | ✅ |
| Portrait pairing               | ❌ | ✅ |
| Persistent framebuffer caching | ❌ | ✅ |
| USB-powered image preparation  | ❌ | ✅ |
| Configurable image processing  | ❌ | ✅ |

Regular horizontal view
<img width="2048" height="1536" alt="single" src="https://github.com/user-attachments/assets/858bac21-bf6d-406c-92e3-2ada19921fe4" />

Split image view (for vertical pictures)
<img width="2048" height="1536" alt="dual" src="https://github.com/user-attachments/assets/6a02a6ce-0b8a-4689-af3f-2e103b997ebe" />


**Release: v8.0.1.** Ink-vivid now uses continuous warm-colour mixing.
Persistent caching and USB-powered preparation are enabled. The firmware builds
and the host regression suite passes; longer-term physical testing is still
needed. See [release notes](docs/RELEASE_NOTES.md) and the
[hardware acceptance checklist](docs/HARDWARE_TEST_CHECKLIST.md).

> This is an independent community project, not official Waveshare firmware.
> Public redistribution clearance is pending; see [licensing](#licensing).

## Features

- Direct baseline JPEG, non-interlaced PNG and supported 24-bit BMP playback.
- Ink-vivid with continuous linear-light warm-colour mixing for browns,
  oranges, wood and skin. Bright red/yellow graphics remain anchored to
  the native pigments; original neutral and cool rendering is retained.
  Adjustable saturation, contrast, brightness, error diffusion and sharpening.
- Automatic JPEG EXIF orientation; crop or fit images; show two portrait photos
  together, rotate portraits or skip them.
- Random or sequential playback and an interval configurable in minutes.
- Persistent, packed native-panel framebuffer cache, calculated only when
  necessary and reused without decoding or dithering.
- Automatic preparation of missing cache entries on external USB power.
- USB Mass Storage for copying photos, plus USB serial diagnostics.
- The panel is refreshed only for normal slideshow events, not for precaching.

## Installation

This UF2 targets **PhotoPainter B, RP2350 / Pico 2 (pico2)**. Do not use it
on the seven-colour PhotoPainter, an RP2040 board or another display.

1. Back up your microSD card and keep your last known-working UF2.
2. Connect the frame to a computer using a USB data cable.
3. Enter the bootloader: hold RUN, hold BOOT, release RUN, then release BOOT.
   The RP2350 bootloader volume appears on the computer. See the
   [official PhotoPainter B hardware instructions](https://www.waveshare.com/wiki/PhotoPainter_%28B%29).
4. Copy the v8.0.1 UF2 from the release assets to this bootloader volume.
   Wait for the board to reboot. The bootloader is not the SD USB disk mode.
5. Extract the SD files archive (or copy [settings.txt](settings.txt) and
   [README.txt](README.txt)) to the root of a FAT32 microSD card. If upgrading,
   back up your existing settings and merge your preferred interval and layout.
6. Put ordinary JPG/JPEG, PNG or supported 24-bit BMP files in `pic/`.
   Eject the card safely and insert it while the frame is not accessing the card.
   Press NEXT to display an image.

```text
SD card (FAT32)
├── README.txt
├── settings.txt
└── pic/
    ├── holiday.jpg
    └── family.png
```

The firmware manages its own `fileList.txt`, `index.txt`, diagnostics and
`cache/` directory. Do not edit the generated cache files.

## Controls

| Control | Function |
| --- | --- |
| NEXT, short press | Display the next slide |
| NEXT, hold for 3 seconds with USB connected | Enter USB disk mode |
| AUTO-NEXT (S1) ON | Enable automatic RTC wake-ups |
| AUTO-NEXT (S1) OFF | Manual playback only |

In USB disk mode, the computer owns the SD filesystem. Safely eject the disk
on the computer before disconnecting or pressing NEXT to leave disk mode.
The frame reloads its settings and photo list after disk mode. For changes
made with a separate card reader, restart the frame.

## Settings

Edit the plain-text `settings.txt` in the root of the card. Values below are
the shipped settings and the firmware's fallback defaults. Use lowercase
`true` and `false`. Comments begin with `#` or `;`.

| Setting | Default | Description |
| --- | --- | --- |
| `interval_minutes` | `720` | Minutes after a completed refresh; 0 = manual only, 1–10080 otherwise |
| `play_order` | `random` | `random` or `sequential` (SD directory order) |
| `profile` | `ink-vivid` | The single supported colour pipeline |
| `saturation` | `168` | 0–250; colour intensity |
| `contrast` | `100` | 50–160; contrast adjustment |
| `brightness` | `100` | 50–150; brightness adjustment |
| `dither_strength` | `72` | 0–100; lower values trade intermediate tones for fewer dots |
| `sharpness` | `0` | 0–100; sharpening |
| `auto_enhance` | `false` | Optional local contrast/detail enhancement |
| `detect_preprocessed` | `true` | Recognize compatible six-colour PNGs and bypass dithering |
| `image_cache` | `true` | Store and reuse screen-ready native frames |
| `precache_usb` | `true` | Prepare missing cache entries on external USB power |
| `image_fit` | `cover` | `cover`: crop to fill; `fit`: preserve the entire image |
| `background` | `white` | `white` or `black` borders when fitting |
| `portrait_mode` | `pair` | `pair`: side by side; `skip`: landscape/square only; `auto`: rotate |
| `portrait_divider` | `2` | 0–16 pixels |
| `portrait_divider_color` | `black` | `black` or `white` |

Keep the default colour configuration for natural warm colours and the original vivid neutral/cool rendering. Saturation 168 now corresponds to the original source saturation for warm-colour targets.
A lone portrait in pair mode is centred. Random order avoids an immediate
repeat when possible, not all repeats across a complete cycle.

## Battery and cache behaviour

The original photo is never modified. The first conversion can write a native
packed framebuffer to `cache/` (192,024 bytes per slide, including metadata).
Subsequent displays can read that frame directly instead of decoding, resizing
and dithering again. 5,000 separate slides require about 916 MiB plus FAT
overhead; paired portraits occupy one cache entry per pair.

When both cache options are enabled and external USB VBUS is present, the
firmware incrementally prepares missing slides. It also works when the battery
is fully charged. It skips existing entries, does not independently refresh
the panel, and gives NEXT and timed refreshes priority. USB disk mode pauses
preparation; disconnecting USB cancels processing cooperatively, completing
an in-flight SD transaction when power remains available. New cache writes
are inhibited below the firmware's 3.55 V threshold. The ordinary slideshow
continues without cached frames when needed.

Changing render settings, conversion version or source metadata invalidates
a cache entry. Upgrading from v8.0.0 rebuilds incompatible cached slides. If you
replace a file with identical name, size and timestamp, or want to reclaim
orphaned cache files, delete only `cache/` while the frame is off. Originals
stay in `pic/`. No cache deletion is necessary for colour-setting changes.

The new warm mapping uses a 14,739-byte lookup table in flash and 9,624 bytes
of extra static RAM for bounded error rows. It is fixed-point at runtime and
needs no second framebuffer. Warm conversions require additional processing
the first time; cache hits use the same path as before. No battery hardware
measurements have been performed.

## Diagnostics

Use a USB serial monitor (Linux: usually `/dev/ttyACM0`). Common messages:

- `[SETTINGS]` — settings applied by firmware.
- `[CACHE] HIT` / `MISS` — cached display or conversion.
- `[PRECACHE]` — progress while on external power.
- `[TIME]` — decoding/read and screen-refresh durations.
- `[SKIP]` — unsupported or invalid image; previous display retained.

Not displaying a photo? Check the FAT32 card, file extension and file format,
and the serial log. Try baseline JPEG or non-interlaced PNG. If a USB disk
unexpectedly disconnects or becomes read-only, stop writing, eject safely,
check the filesystem using a card reader and save the serial log. Do not format
the card without a backup. This panel has six physical colours, so mixed
tones necessarily use spatial dithering.

## Build and test

See [docs/BUILD.md](docs/BUILD.md) for the exact toolchain, Linux build and
regression-test instructions. GitHub Actions configuration is included for host
tests and a Pico 2 compile check. The workflows are supplied but have not yet
run on GitHub.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Reports about image quality,
SD/USB stability or battery operation are particularly welcome. The
[hardware checklist](docs/HARDWARE_TEST_CHECKLIST.md) provides reproducible tests.

## Credits

Based on [Waveshare's PhotoPainter B example](https://github.com/waveshareteam/PhotoPainter_B)
and the [Felix Chen community fork](https://github.com/felixchen-tw/PhotoPainter_B).
The colour-conversion work also references Wei-Ning Huang's
[ESP32 photoframe project](https://github.com/aitjcize/esp32-photoframe).
Third-party notices are retained.

