# PhotoPainter B v8.0.1

Community hardware-test release for the PhotoPainter B RP2350 / Pico 2,
800 × 480 six-colour panel. No hardware modifications.

## Warm-colour improvement

The previous ink-vivid converter used discrete saturation and yellow-ink
eligibility thresholds on warm pixels, which could create strong red/yellow
patches in brown wood, orange and skin tones.

The new single ink-vivid profile fits continuous black, white, yellow and red
area coverage to the target in linear light, using a reference Spectra 6 palette.
An offline-generated 17³ table (14,739 bytes in flash) and fixed-point
tetrahedral interpolation avoid floating-point colour processing on device.
Bounded serpentine area-coverage diffusion needs only 9,624 bytes of extra
static RAM, not an additional framebuffer. Bright saturated red/yellow anchors
are smoothly preserved; original neutral and cool output in mixed frames is
unchanged. The reference palette is an approximation, not a calibration of
each individual frame.

Default settings stay the same as v8.0.0: saturation 168, contrast 100,
brightness 100, dither strength 72, sharpening disabled, auto enhancement
disabled, image cache and USB precaching enabled. No additional profile
or new setting is needed. At saturation 168, warm targets use unboosted
source saturation; contrast, brightness and detail controls still apply.
Warm coverage diffusion is full strength at dither_strength=72 and reduced
below that; zero still disables diffusion.

## Upgrade

Flash the new UF2. You can retain your existing settings.txt and all photos.
The English SD files are supplied if needed. The render-cache version changed,
so old cached slides are automatically treated as stale and converted once
with the improved algorithm; USB-powered preparation can do this in advance.
No manual cache deletion and no SD formatting are necessary.
Source files are never modified.

## Validation

Built for pico2 (RP2350 ARM) with Pico SDK 2.2.0, Arm GCC 13.2.1 and picotool
2.2.0. Host tests use generated input data, AddressSanitizer and
UndefinedBehaviorSanitizer (leak detection disabled). They validate:

- Bit-for-bit preservation of non-warm pixels from the v8.0.0 reference
  in generated mixed-colour frames, plus v8.0.1 complete-frame hashes.
- Seven representative warm swatches, smooth transitions at the old thresholds,
  exact native pigment anchors, neutral and extreme settings.
- Lower spatial-average error against the reference pigment model. This
  is a mathematical model, not measurement of your physical panel.
- Direct JPEG/PNG/BMP decoding, preprocessed PNGs, EXIF and portrait pairs,
  fit/cover, settings parser, RTC and USB precache scheduler.
- Rejection of the previous cache format, corruption checks, cancellation,
  resume and 5,000-slide simulated scheduling.

The warm path performs more work at initial conversion, intentionally keeping
the old RGB error propagation for the nearby cool/neutral pixels. Cached
slides take the same fast display path. Real conversion timing, actual colour
appearance, battery consumption and long-duration SD/USB reliability still
require a hardware test. Very large PNGs may have less available heap due to
the new row buffers. Unsupported progressive JPEG/interlaced PNG behaviour
and inherited compiler warnings are unchanged. GitHub Actions has not yet
run on GitHub.

See HARDWARE_TEST_CHECKLIST.md. Public source and binary redistribution
still require the upstream licensing clearance in LICENSE.md and
THIRD_PARTY_NOTICES.md.
