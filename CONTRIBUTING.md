# Contributing

This project targets the RP2350A PhotoPainter B with a six-colour 800 × 480
panel. Keep battery operation, image quality and filesystem integrity as the
primary design constraints.

## Reporting an issue

Include the firmware version, hardware variant, SD card capacity and format,
settings.txt, relevant serial log, and minimal reproduction steps. For image
quality problems, provide a representative image only if you have permission
to share it. Avoid uploading personal photographs or sensitive logs publicly.

## Changes

- Prefer small, independent changes with a clear rationale.
- Keep the original ink-vivid default stable; do not silently change colour
  output, and bump the frame-cache format version if pixel output changes.
- Avoid additional idle polling, needless panel refreshes and full-resolution
  image buffers. Preserve the power-off and RTC wake paths.
- Keep the USB disk and firmware filesystem access mutually exclusive.
- Run `bash tests/run_release_tests.sh` and build for `pico2`.
- Include results from the hardware checklist for hardware-sensitive changes.
- Preserve third-party notices and establish redistribution permissions
  before publishing or accepting contributions under a new license.

See [LICENSE.md](LICENSE.md) for the current licensing status.
