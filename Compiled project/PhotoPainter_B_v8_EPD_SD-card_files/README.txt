WAVESHARE PHOTOPAINTER B - V8
============================
RP2350 / Raspberry Pi Pico 2, 800x480, six colours.

USAGE
- Put JPG, JPEG, PNG or 24-bit BMP files in the pic/ folder on the FAT32 card.
- Place settings.txt and README.txt in the root of the SD card.
- Press NEXT briefly: next photo.
- Hold NEXT for 3 seconds with USB connected: USB disk mode.
- Switch S1 on for automatic photo changes.
- Safely eject the SD card after making changes and restart the photo frame.

SETTINGS (settings.txt)
interval_minutes       0 = manual; 1..10080 minutes (720 = 12 hours)
play_order             random / sequential
profile                ink-vivid
saturation             0..250   (colour saturation)
contrast               50..160  (contrast)
brightness             50..150  (brightness)
dither_strength        0..100   (lower = fewer dots, less tonal detail)
sharpness              0..100   (sharpening)
auto_enhance           true / false (local image enhancement)
detect_preprocessed    true / false (detects compatible six-colour PNGs)
image_cache            true / false (stores display-ready photos)
precache_usb           true / false (pre-builds the cache over USB)
image_fit              cover = crop / fit = entire photo
background             white / black (borders)
portrait_mode          auto = rotate / pair = side by side / skip
portrait_divider       0..16 pixels
portrait_divider_color black / white

CACHE
During the first conversion, the display-ready slide is stored in
cache/ (192,024 bytes per slide, including paired portrait photos).
On subsequent displays, it is loaded directly from the cache.
The original photos are preserved. Changes to image settings,
file size or modification date trigger reconversion. If a cache file
is corrupted, the photo is also converted again.
No new cache files are written below 3.55 V.
Delete cache/ with the frame switched off if you want to free up space
or have replaced a photo while retaining the same name, size and timestamp.
Set image_cache=false to disable caching.

AUTOMATIC CONVERSION USING USB POWER
With precache_usb=true and image_cache=true, all missing slides are
converted in advance as soon as USB power is available (even when
the battery is fully charged). Normal playback order is preserved.
The display is not refreshed specifically for conversion.
NEXT and scheduled photo changes take priority; USB disk mode
pauses preparation. Disconnecting USB stops conversion; any SD card
write in progress is completed. During the next charging session,
the frame skips existing cache files and resumes preparation.
Preparation waits when the battery voltage is below 3.55 V.
Existing cache files are checked quickly using their metadata;
their full contents are also checked when displayed.
If the SD card is full or a write error occurs, bulk conversion stops
for that session. Normal playback remains available.

TROUBLESHOOTING
USB serial (Linux: /dev/ttyACM0):
[SETTINGS] loaded settings
[CACHE] HIT = loaded from cache; MISS = reprocess
[PRECACHE] progress while USB power is connected
[TIME] processing time and display refresh
[SKIP] photo skipped; previous image remains visible

Use baseline JPEG or non-interlaced PNG if compatibility issues occur.
