#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

# Exercise the real KConfig CLI in isolation. Record paths instead of running
# privileged file operations, and never contact the desktop compositor.
export XDG_CONFIG_HOME
XDG_CONFIG_HOME="$(mktemp -d)"
trap 'rm -rf -- "$XDG_CONFIG_HOME"' EXIT
export DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent
cat > "$XDG_CONFIG_HOME/kwinrc" <<'DATA'
[Effect-proxyx_windtrail]
Color=35,72,157
UseHighlight=true
Smoothness=4

[Plugins]
proxyx_windtrailEnabled=true
otherEnabled=true
DATA
# Only the isolated directory is on PATH when uninstall.sh runs.
bin="$XDG_CONFIG_HOME/bin"
mkdir "$bin"
for program in bash dirname kwriteconfig6; do
    ln -s "$(command -v "$program")" "$bin/$program"
done
printf '#!/bin/sh\necho /test/qt6/plugins\n' > "$bin/qtpaths6"
cat > "$bin/sudo" <<'MOCK'
#!/bin/bash
set -eu
[[ "$1" == rm && "$2" == -f && $# == 6 ]]
printf '%s\n' "${@:3}" > "$XDG_CONFIG_HOME/paths"
MOCK
chmod +x "$bin/qtpaths6" "$bin/sudo"
PATH="$bin" bash "$1"
grep -q '/plugins/proxyx_windtrail.so$' "$XDG_CONFIG_HOME/paths"
grep -q '/configs/kwin_proxyx_windtrail_config.so$' "$XDG_CONFIG_HOME/paths"
for lang in fr pt_BR; do
    grep -qx "/usr/share/locale/$lang/LC_MESSAGES/kwin_windtrail.mo" "$XDG_CONFIG_HOME/paths"
done
grep -qx 'UseHighlight=true' "$XDG_CONFIG_HOME/kwinrc"
grep -qx 'Color=35,72,157' "$XDG_CONFIG_HOME/kwinrc"
if grep -q proxyx_windtrailEnabled "$XDG_CONFIG_HOME/kwinrc"; then
    exit 1
fi
PATH="$bin" bash "$1" --purge-settings
if grep -Eq '^(Color|UseHighlight|Smoothness)=' "$XDG_CONFIG_HOME/kwinrc"; then
    exit 1
fi
grep -qx 'otherEnabled=true' "$XDG_CONFIG_HOME/kwinrc"
