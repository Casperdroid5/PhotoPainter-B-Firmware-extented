# Third-party provenance and licensing status

This release package is prepared for community testing, pending applicable
redistribution permissions.
There is no assertion that the entire combined project is MIT-licensed or
otherwise cleared for public redistribution.

## Base firmware

- Waveshare PhotoPainter B: https://github.com/waveshareteam/PhotoPainter_B
- Felix Chen community fork: https://github.com/felixchen-tw/PhotoPainter_B
  Base snapshot used: commit 65de06f0afed653c422ccc1e5b6b6b01c9bca80b.
  Many individual Waveshare source files carry permissive notices, which are
  retained. The inspected fork snapshot had no project-wide license file.
  A license/permission review is required for otherwise unlicensed files and
  fork contributions before any public release or downstream licensing claim.

## Components and retained notices

- FatFs: ChaN, see lib/FatFs_SPI/ff14a/LICENSE.txt and source notices.
- SPI SD driver: Carl John Kugler III, Apache 2.0; source headers and
  licenses/Apache-2.0.txt.
- TJpgDec: ChaN, R0.03; copyright and redistribution terms in lib/tjpgd/tjpgd.c
  and associated files.
- miniz 3.1.0: see lib/png/LICENSE and source notices.
- Colour-conversion reference: epaper-image-convert, Wei-Ning Huang;
  see LICENSE-epaper-image-convert.txt.
- Warm-colour numerical reference measurements: OpenDisplay epaper-dithering,
  SPECTRA_7_3_6COLOR_V2 (7.3-inch Spectra 6 reference panel).
  https://github.com/OpenDisplay/epaper-dithering/blob/main/examples/palettes/spectra_7_3_6color_v2.json
  The new table generator and firmware mixer use the numerical colour
  measurements, not external conversion code. The values do not constitute a
  calibration of this particular unit.
- Raspberry Pi Pico SDK 2.2.0: licenses/Pico-SDK-LICENSE.txt.
- TinyUSB (SDK submodule): licenses/TinyUSB-LICENSE.txt.
- Remaining toolchain runtime, SDK subcomponent and asset notices require a
  complete audit before public redistribution; this list is not a legal clearance.

Hardware names identify the compatible device, not an official Waveshare
release or endorsement. The unneeded upstream logo, legacy desktop converter
and obsolete project overview are not included. Firmware source notices remain
intact. The built-in factory demonstration data is inherited from the base
firmware, not supplied by the maintainer; include it in the clearance review.
