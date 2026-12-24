# WindTrail

**WindTrail** is a native KWin effect that draws a smooth, speed-reactive wind ribbon behind the mouse cursor on KDE Plasma Wayland.

The bright center and translucent halo follow the pointer through turns and taper to a fading point at the back.

## Preview

![WindTrail using the system highlight on Plasma Wayland](media/windtrail-plasma.png)

## Features

- Adjustable rounding for tight turns and a gentle width response to speed
- Crimson Slash, Wind White, Ice Blue, Custom and System highlight presets
- Settings in English, French and Brazilian Portuguese through KDE Frameworks
- Adjustable thickness, intensity, duration, activation speed, and smoothing
- Native preview and configuration button in Plasma's Desktop Effects page
- Optional automatic disablement in full-screen apps and games
- Multi-monitor support
- No network access, telemetry, or background service

## Compatibility

- KDE Plasma / KWin **6.7 or newer**
- Wayland session
- OpenGL compositing with OpenGL ES 3 or EXT_blend_minmax
- Linux

The current branch was tested on **CachyOS with KWin 6.8.4 and Qt 6.12.1**. The original 1.0.0 release was validated on **Fedora 44, Plasma 6.7.3, KWin 6.7.3, Wayland, x86_64**. Native KWin plugins are linked against KWin and may need recompilation after KWin upgrades.

## Install from source

### CachyOS / Arch Linux with Plasma Wayland

Run these commands from a fresh checkout of this branch in your desktop session.
KWin supplies the development files on Arch. Its CMake package also requires the
Vulkan headers, even though WindTrail renders with OpenGL.

```bash
sudo pacman -S --needed base-devel cmake ninja extra-cmake-modules vulkan-headers ki18n gettext
./scripts/install.sh && ./scripts/verify.sh
```

The installer recreates `build/`, compiles both modules, requests sudo for
installation, and enables WindTrail for the current user. Look for two
`[OK]` lines and `Loaded by KWin: (true,)`. Move the pointer quickly over
the desktop to test the ribbon. Full-screen suppression is on by default.
If you upgraded a loaded copy, log out and back in before testing.

To remove both modules and keep your settings, run `./scripts/uninstall.sh`.

### Release archive

Download and extract the release archive, then run:

```bash
cd windtrail-1.0.0
./scripts/install.sh
```

On Fedora 44, install the required development packages with:

```bash
sudo dnf install \
  gcc-c++ cmake extra-cmake-modules ninja-build \
  qt6-qtbase-devel \
  kf6-kcoreaddons-devel kf6-kconfig-devel kf6-kcmutils-devel kf6-ki18n-devel gettext \
  kwin-devel libepoxy-devel libdrm-devel
```

The installer builds the effect, installs both native plugin modules into the Qt 6 plugin directory, enables WindTrail, and reports whether a logout/login is required.

## Configure

Open:

**System Settings → Apps & Windows → Window Management → Desktop Effects → WindTrail**

Click the configuration button. **System highlight** follows the active Plasma
selection color. Switch back to **Custom** to recover the previous fixed color.
Choosing a color manually leaves highlight mode.

**Curve smoothness** runs from 0 (raw path) to 4 (strongest smoothing).
It reduces small side-to-side hand movements as the tip advances. At level 4
the tip can shift up to four logical pixels across the direction of travel.
The filter relaxes in turns. The visible tail keeps its shape, and the effect
never moves the actual cursor.
The preview illustrates each level on a sample path. **Trail duration**
controls how long positions remain in the trail. **Minimum speed** starts
a stroke, with a lower stopping threshold to avoid gaps during turns.

Plasma selects the language automatically. WindTrail supplies its own KI18n
catalogs and falls back to English for untranslated strings. See
[the architecture notes](docs/ARCHITECTURE.md) for translation instructions.

## Verify installation

```bash
./scripts/verify.sh
```

## Uninstall

```bash
./scripts/uninstall.sh
```

To remove saved settings too:

```bash
./scripts/uninstall.sh --purge-settings
```

## Building manually

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j"$(nproc)"
sudo cmake --install build
```

## Reporting bugs

Open an issue at <https://github.com/wesleyyach/windtrail/issues> and include the output of:

```bash
./scripts/verify.sh
journalctl --user -b --no-pager | grep -iE 'windtrail|proxyx_windtrail|kwin'
```

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
