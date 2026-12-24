# WindTrail architecture

WindTrail installs the native KWin effect `proxyx_windtrail.so` and a settings
module, `kwin_proxyx_windtrail_config.so`. Both use the same settings reader,
layer colors and distance-based smoothing code.

## Motion and drawing

1. `Trail::move` receives logical coordinates and monotonic times in milliseconds.
   It accumulates small movements and coalesces only unpainted positions.
   A jump over 420 logical pixels resets the stroke. The speed threshold starts
   a stroke. Below 55% of that speed, the stroke fades as the pointer slows.
   Resuming before expiration preserves the visible part of the stroke.
2. At levels 1–4, `Trail::stabilize` fits a line through recent raw positions
   before storing each new vertex. It updates the weighted mean and the
   covariance of time with position in constant space. The covariance gives
   the direction of travel. Elapsed time sets the weight, with a 190 ms time
   constant once enough samples have arrived. The raw positions still drive
   speed detection. The filter only corrects the component perpendicular
   to the fitted line, up to one logical pixel per level. Signed deviations
   tend to cancel for a tremor. A sustained deviation relaxes the correction
   on a bend. A deviation of eight pixels restarts the fit. Short strokes
   get less correction until the direction is established.
3. `Trail::path` commits each new run of input once, when KWin requests the
   path. The painted prefix stays fixed. As samples expire, only the oldest
   segment is clipped by interpolating its endpoints and timestamps. The
   centerline does not rotate or straighten as the tail fades. The combined
   history is bounded at 1,024 vertices including interpolated positions.
4. Level zero keeps the recorded points. Levels 1–4 resample new motion by
   distance, with up to 257 points per batch. A moving average is limited to a
   quarter of that batch and shrinks at the endpoints. A cubic offset
   continues from the last painted tangent and dies out at the new tip or
   earlier. Its maximum reach is 24, 48, 78 or 120 logical pixels and shortens
   for abrupt turns. A reversal suppresses it. The KCM preview runs the
   distance-based smoothing on one fixed path. It has no timed input for
   the tip stabilizer.
5. At pre-paint, up to sixteen groups of neighboring points define the
   repaint region, expanded for the halo. After painting, the effect schedules
   that region for the next frame, including the frame that erases the tail.
   KWin supplies the output scale, projection, damage and destination color space.
6. The renderer uses a 1024 × 1024 RGBA8 texture, allocated on the first
   stroke. For each visible tile it draws all segments in one batch. The
   fragment shader measures distance to the nearest point on each segment.
   Arc length controls taper and opacity. Premultiplied colors combine with
   `GL_MAX` so overlapping caps do not accumulate brightness.
7. KWin's texture shader composites the tile over the damaged rectangles only.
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
