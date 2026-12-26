# Hardware acceptance checklist

Before claiming full hardware stability for v8.0.1, use a backed-up test SD card
and the actual PhotoPainter B RP2350. Observe the USB serial log when possible
(Linux: /dev/ttyACM0 or the device assigned by the system).

- [ ] Boot and display a supported 24-bit Waveshare BMP, JPEG and PNG.
- [ ] Confirm EXIF portrait pair, skip, cover/fit, divider and colour settings.
- [ ] Compare wood, brown/orange surfaces and skin against v8.0.0 on the same
      source photos, in the same ambient light. Check red/yellow graphics and
      cooler/neutral regions. Confirm an old cached slide is converted again
      once, then reused. Record any darkening or visible texture.
- [ ] Verify manual NEXT and normal sleep, both on battery and on USB.
- [ ] Set interval_minutes=2, S1 ON; observe at least two scheduled refreshes.
      Verify manual-only at 0 and restore the desired interval afterward.
- [ ] With image_cache=true, show one slide twice. After the first MISS and
      creation, observe a HIT with the same displayed image. Record [TIME].
- [ ] Use a card with several uncached photos. Connect a normal USB charger,
      observe precache start without a special display refresh. Also verify
      normal operation with a fully charged battery and external power.
- [ ] Unplug the charger during precache decoding. Confirm it stops and the
      frame resumes ordinary battery behaviour. Reconnect and verify existing
      entries are not reconverted. Check the SD filesystem on a computer.
- [ ] During USB-powered precache, use NEXT and exercise a scheduled refresh;
      verify neither changes image quality, and no cache operation causes
      unexpected refreshes or missed user controls.
- [ ] Enter USB disk mode during precache (hold NEXT 3 seconds). Copy several
      files, eject the disk safely, exit USB disk mode; confirm no read-only
      remount, watchdog timeout or missing files. Verify precache resumes.
- [ ] Test malformed files and an almost-full *test* card. No panic or
      unexpected screen refresh; normal existing-slide display remains possible.
- [ ] Test at least several hundred, then the intended ~5,000 photos. Verify
      repeated power cycles, resume, cache space and slideshow order.
- [ ] Compare real uncached and cached processing times and battery behaviour
      at the same slideshow interval. Record current/energy only if suitable
      non-invasive measurement equipment is available.

The host scheduler tests power-enable gating; actual analog voltage sensing
and the 3.55 V threshold have not been measured. Do not intentionally
deep-discharge the Li-ion battery to test them. Use normal safe operating
conditions. The device has not undergone electrical or long-duration testing
as part of this package, and host tests do not demonstrate FAT32 safety under
abrupt power cuts.

Acceptance: no unexpected reset, SD corruption, loss of photos, repeated
conversion of unchanged valid cached slides, or unexpected panel refresh.
Record test dates, failures, firmware hash, SD card and observed behaviour.
