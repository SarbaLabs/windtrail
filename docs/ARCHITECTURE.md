# WindTrail architecture

WindTrail installs the native KWin effect `proxyx_windtrail.so` and a settings
module, `kwin_proxyx_windtrail_config.so`. Both use the same settings reader,
layer colors and distance-based smoothing code.

## Motion and drawing

1. `Trail::move` receives logical coordinates and monotonic times in milliseconds.
   It accumulates small movements, coalesces short intervals, caps history at
   512 samples and resets after a jump over 420 logical pixels. The speed
   threshold starts a stroke. Below 55% of that speed, the old stroke can
   fade away while the pointer continues moving slowly.
2. `Trail::path` clips the oldest segment at the duration cutoff. The time
   window is shared by the whole stroke. Width responds gently to the filtered
   speed so a slow corner keeps its center line.
3. Level zero keeps the recorded points. Levels 1–4 resample by distance,
   with at most 257 points. A moving average uses nominal radii of 24, 48,
   78 and 120 logical pixels. Reflecting input at the ends keeps both endpoints
   fixed. The settings preview uses the same function on a sample path.
4. At pre-paint, up to sixteen groups of neighboring points define the
   repaint region, expanded for the halo. After painting, the effect schedules
   that region for the next frame, including the frame that erases the tail.
   KWin supplies the output scale, projection, damage and destination color space.
5. The renderer uses a 1024 × 1024 RGBA8 texture, allocated on the first
   stroke. For each visible tile it draws all segments in one batch. The
   fragment shader measures distance to the nearest point on each segment.
   Arc length controls taper and opacity. Premultiplied colors combine with
   `GL_MAX` so overlapping caps do not accumulate brightness.
6. KWin's texture shader composites the tile over the damaged rectangles only.
   Its color transform maps sRGB to the output. The same 4 MiB texture is
   reused across tiles. The settings preview uses a lightweight QPainter
   approximation and never requires a compositor GL context.

The KWin 6.8 paint hook checks the result of downstream rendering before
using OpenGL. KWin 6.7 uses the older void return type.

## Settings and translations

Settings live in the `Effect-proxyx_windtrail` group of `kwinrc`. Missing
`UseHighlight` means fixed color, preserving older installations. When enabled,
the effect reads the active palette's Highlight role on each draw. The stored
`Color` remains available when returning to a fixed color. The module syncs
its changes before calling `reconfigureEffect` over the session bus.

The KCM uses the KI18n domain `kwin_windtrail`. English is the source language.
To add another translation, run KDE's extraction tooling with `src/Messages.sh`,
translate `po/<locale>/kwin_windtrail.po`, and add localized Name and Description
entries in `src/metadata.json`. Add the locale to the removal script and tests.
`ki18n_install(po)` compiles and installs the message catalogs at build time.
