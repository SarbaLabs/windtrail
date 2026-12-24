# Testing report template

- Distribution:
- Architecture:
- Plasma version:
- KWin version:
- Qt version:
- Session type:
- GPU:
- Driver:
- Monitor count / layout:

## Results

- Build: pass / fail
- Install: pass / fail
- Effect loads: pass / fail
- Settings module opens: pass / fail
- Settings apply live: pass / fail
- Multi-monitor movement: pass / fail
- Full-screen suppression: pass / fail
- Screen lock/unlock: pass / fail
- Uninstall: pass / fail

## Notes / logs

Use:

```bash
./scripts/verify.sh
journalctl --user -b --no-pager | grep -iE 'windtrail|proxyx_windtrail|kwin'
```

## Automated checks

Build with tests enabled and a non-C UTF-8 locale available for gettext
(the Arch CI image generates en_US.UTF-8).

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The plugin tests run offscreen with a temporary configuration and no session
bus. They check the two plugin factories, three languages, saving, changing
the application palette and returning to a fixed color. The removal test
isolates the KConfig file and records removal commands without privilege.

The trajectory test includes a dense and a sparse right-angle path, simulated
8 kHz movement, stopping, slow motion and pointer warps. It also checks a
50-pixel-radius circle across frames at all levels with 60 and 480 Hz input.
Surviving vertices must keep their coordinates after new input and during
expiration. Other cases cover short pauses, coalescing across a paint
boundary, a right-angle join and a 650 ms stroke at 240 Hz.

The trajectory test also replays 1.5 seconds of motion with a ±3 px wobble.
It measures lateral RMS error at the newest vertex of each nonempty frame,
including startup. Error must decrease at each smoothing level. Cases cover
horizontal, vertical and diagonal strokes at 480–2,400 px/s, 4 and 10 Hz
wobble, and direction changes from 5° to 180°. Run `build/bin/trail_check`
to inspect the results.

The rendering test uses a surfaceless Mesa EGL context and the production
shaders. It checks
taper, color, tile boundaries, corners, reversals, clipping, GL state and a
scaled viewport with a negative origin. CTest uses software rendering and
reports a skip when a surfaceless context is unavailable. To run on the
available GPU and save the rendered test image, use the following command.

```bash
build/bin/ribbon_check build/ribbon.png
```

## Desktop checks

- Set the system highlight preset, then Apply. Compare with the selection
  color. Change the smoothing from 0 to 4 and check a sharp right-angle turn.
- At level 4, move in small circles just above the activation speed. The
  visible arc should stay on its path as the pointer changes direction.
- Sweep horizontally with small vertical movements at levels 0 and 4.
  Compare the tip as it draws, then change direction and watch the part
  already painted. Repeat along a diagonal.
- Pause after a fast movement. Check that no fragments remain after the
  configured duration, including over a static dark window.
- Repeat in a full-screen window with suppression enabled, then leave full
  screen and verify the trail resumes. Check lock and unlock separately.
- On mixed-scale displays, cross both ways and inspect the join and erasure.
