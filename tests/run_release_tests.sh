#!/usr/bin/env bash
# Linux host test suite; no hardware required.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=${CC:-gcc}
python=${PYTHON:-python3}
"$python" -c 'import numpy, PIL'
flags=(-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie -ffunction-sections -fdata-sections
  -Itests/stubs -Ilib/GUI -Ilib/Config -Ilib/png -Ilib/tjpgd -Iexamples -Ilib/e-Paper -Ilib/RTC -Ilib/Fonts
  -DUBYTE=uint8_t -DUWORD=uint16_t -DUDOUBLE=uint32_t
  -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_DEFLATE_APIS -DMINIZ_NO_ZLIB_APIS -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DMINIZ_NO_MALLOC -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES -DMINIZ_USE_UNALIGNED_LOADS_AND_STORES=0)
common=(lib/GUI/GUI_RenderControl.c lib/GUI/GUI_Dither.c lib/GUI/GUI_ImageTarget.c lib/GUI/GUI_ImageProbe.c lib/GUI/GUI_Resize.c lib/GUI/GUI_JPGfile.c lib/GUI/GUI_PNGfile.c lib/png/png_stream.c lib/png/miniz.c lib/png/miniz_tinfl.c lib/tjpgd/tjpgd.c)
extra=(lib/GUI/GUI_BMPfile.c lib/GUI/GUI_Paint.c lib/Fonts/font16.c examples/PP_BulkCache.c examples/PP_FrameCache.c examples/PP_SlideCache.c examples/PP_Slides.c examples/EPD_7in3e_test.c)
obj() { local f; for f in "$@"; do printf '%s\n' "$tmp/$(basename "$f" .c).o"; done; }
for f in "${common[@]}" "${extra[@]}"; do
  "$cc" "${flags[@]}" -c "$f" -o "$(obj "$f")"
done
mapfile -t shared < <(obj "${common[@]}")
mapfile -t additional < <(obj "${extra[@]}")
link() { local name=$1; shift; "$cc" "${flags[@]}" -Wl,--gc-sections "tests/$name.c" "$@" -o "$tmp/$name"; }
stub=(-include tests/stubs/render_stub.h)
link bulk_host examples/PP_BulkCache.c examples/PP_Slides.c lib/GUI/GUI_RenderControl.c
link bulk_render_host "${shared[@]}" "${additional[@]}"
link render_host "${stub[@]}" "${shared[@]}"
link dither_host "${stub[@]}" "$tmp/GUI_Dither.o" "$tmp/GUI_ImageTarget.o"
link portrait_host "${stub[@]}" "${shared[@]}" "$tmp/GUI_BMPfile.o" "$tmp/PP_Slides.o"
link probe_host "${stub[@]}" "$tmp/GUI_ImageProbe.o" "$tmp/GUI_RenderControl.o"
link cache_host "${stub[@]}" "$tmp/PP_FrameCache.o" "$tmp/PP_SlideCache.o" "$tmp/GUI_RenderControl.o"
link settings_host "${stub[@]}" -include tests/stubs/rtc_stub.h examples/PP_Settings.c examples/PP_Interval.c lib/RTC/waveshare_PCF85063.c "$tmp/GUI_Dither.o" "$tmp/GUI_ImageTarget.o" "$tmp/GUI_Resize.o" "$tmp/GUI_RenderControl.o"
link resize_host "${stub[@]}" "$tmp/GUI_Resize.o" "$tmp/GUI_RenderControl.o" "$tmp/GUI_ImageTarget.o"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1
mkdir "$tmp/standalone"
(cd "$tmp/standalone"; "$tmp/cache_host"; "$tmp/settings_host" "$root/settings.txt")
"$python" tests/test_ink_baseline.py "$tmp/dither_host"
"$python" tests/test_warm_colours.py "$tmp/dither_host"
"$python" tests/test_bulk.py "$tmp/bulk_host" "$tmp/bulk_render_host"
"$python" tests/test_ink_decoders.py "$tmp/render_host" "$tmp/portrait_host"
"$python" tests/test_preprocessed.py "$tmp/render_host" "$tmp/portrait_host"
"$python" tests/test_portraits.py "$tmp/probe_host" "$tmp/portrait_host" "$tmp/render_host"
"$python" tests/test_fit.py "$tmp/resize_host" "$tmp/render_host"
printf '\nAll release host tests passed.\n'
