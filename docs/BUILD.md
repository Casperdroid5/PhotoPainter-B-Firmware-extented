# Build and test

## Toolchain

The verified release uses:

- Raspberry Pi Pico SDK 2.2.0 (including TinyUSB at the SDK's pinned revision).
- Arm GNU embedded compiler 13.2.1.
- picotool 2.2.0.
- CMake and Ninja.
- Board target `pico2` (ARM / RP2350).

See the [Pico SDK instructions](https://github.com/raspberrypi/pico-sdk)
for installing the toolchain. The supplied release was built locally using the xPack Arm GCC toolchain; you can also use the Raspberry Pi Pico VS Code extension
with the same SDK and target. Do not select an RP2040 target.

Example for Linux (install the ARM cross compiler, Git, CMake, Ninja, a host
C/C++ compiler and standard development packages first):

```sh
git clone --branch 2.2.0 --depth 1 https://github.com/raspberrypi/pico-sdk.git
git -C pico-sdk submodule update --init lib/tinyusb
export PICO_SDK_PATH="$(realpath pico-sdk)"
# From the firmware source directory:
cmake -S . -B build -G Ninja -DPICO_BOARD=pico2 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

If picotool 2.2.0 is not already installed, the SDK can fetch/build picotool;
that requires network access. To use a local installation, pass
`-Dpicotool_DIR=/path/to/install/lib/cmake/picotool` to CMake. An exact build
toolchain matters for reproducibility; a different compiler may produce
different UF2 bytes even from the same source.

The output is `build/epd.uf2`. Inspect with `picotool info -a build/epd.uf2`
to confirm RP2350, pico2 and version 8.0.1. Back up the SD card before flashing.

## Automated tests

Linux with GCC, Python 3, Pillow and NumPy:

```sh
python3 -m venv .venv
. .venv/bin/activate
pip install -r tests/requirements.txt
bash tests/run_release_tests.sh
```

The suite compiles the actual processing, cache and scheduler code against
host stubs. It uses AddressSanitizer (leak detection disabled) and
UndefinedBehaviorSanitizer. All test inputs are generated, not personal photos.

Test coverage: original non-warm ink-vivid hashes, v8.0.1 full-frame hashes,
continuous warm-colour mixtures, six-ink anchors, six-ink decoder output,
orientation/pairs, preprocessed PNGs, crop/fit, cache validity, 5,000-slide
scheduler, cancellation/resume, a shared rendering path, settings/default
consistency and RTC interval planning. Physical SD/USB/RTC and panel
validation still requires the actual device.

GitHub Actions runs the host suite and a firmware build check. The included
workflow does not automatically publish any release or binary.

## Warm-colour lookup table

The table is checked into source; ordinary firmware builds require no Python
colour processing. To regenerate it, install NumPy and run:

```sh
python tools/generate_warm_lut.py
```

Only numerical reference pigment measurements are used. The runtime projects
warm input into the precomputed black/white/yellow/red mixture in linear light
and uses tetrahedral interpolation plus bounded integer area-error diffusion.
Do not change the default palette/table without validating real panel output
and invalidating incompatible frame caches.
