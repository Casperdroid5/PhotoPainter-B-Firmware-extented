PHOTOPAINTER B - v8.0.1
======================
RP2350 / Pico 2, 800x480, six colours.

USE
- Use a FAT32 microSD card. Put JPG, JPEG, PNG or supported 24-bit BMP
  files in pic/. Keep settings.txt and README.txt in the root.
- NEXT short press: next slide.
- NEXT held for 3 seconds with USB connected: USB disk mode.
- AUTO-NEXT (S1) ON: automatic playback.
- Safely eject the USB disk before disconnecting or leaving disk mode.
- After editing the card in a separate reader, restart the frame.

SETTINGS (settings.txt)
interval_minutes       0 = manual; 1..10080 minutes (720 = 12 hours)
play_order             random / sequential
profile                ink-vivid
saturation             0..250
contrast               50..160
brightness             50..150
dither_strength        0..100 (less = fewer dots, fewer mixed tones)
sharpness              0..100
auto_enhance           true / false
detect_preprocessed    true / false (recognize six-colour PNGs)
image_cache            true / false (reuse native frames)
precache_usb           true / false (prepare frames on USB power)
image_fit              cover = crop / fit = whole photo
background             white / black (borders)
portrait_mode          auto = rotate / pair = side-by-side / skip
portrait_divider       0..16 pixels
portrait_divider_color black / white

CACHE
Enabled by default. Each native slide is written once (192,024 bytes).
Original photos remain in pic/. Changing render settings or file
metadata or firmware render version causes reconversion automatically. With the frame off, delete
only cache/ if you need to reclaim space or force reconversion.
New cache writes are inhibited below 3.55 V.

USB PREPARATION
Enabled by default. Missing slides are prepared while USB power is
present, even with a full battery. NEXT and timed refreshes have
priority; USB disk mode pauses preparation. Disconnecting USB stops
preparation and in-flight writes finish when power remains available.
Existing valid cache entries are reused. The panel is not refreshed
just for cache preparation.

TROUBLESHOOTING
USB serial (Linux: /dev/ttyACM0):
[SETTINGS] applied settings
[CACHE] HIT = reused; MISS = conversion
[PRECACHE] USB preparation progress
[TIME] processing / refresh time
[SKIP] unsupported or invalid photo
Use baseline JPEG or non-interlaced PNG if a photo fails.
