#!/usr/bin/env bash
set -Eeuo pipefail

readonly EFFECT_ID="proxyx_windtrail"
readonly CONFIG_ID="kwin_proxyx_windtrail_config"

source "$(dirname -- "${BASH_SOURCE[0]}")/qt6.sh"
command -v kwriteconfig6 >/dev/null 2>&1 || { echo "kwriteconfig6 not found" >&2; exit 1; }

purge_settings=false
if [[ "${1:-}" == "--purge-settings" ]]; then
    purge_settings=true
elif [[ $# -gt 0 ]]; then
    echo "Usage: $0 [--purge-settings]" >&2
    exit 2
fi

qt_plugin_dir="$(windtrail_plugin_dir)"

gdbus call --session \
    --dest org.kde.KWin \
    --object-path /Effects \
    --method org.kde.kwin.Effects.unloadEffect \
    "$EFFECT_ID" >/dev/null 2>&1 || true

sudo rm -f \
    "${qt_plugin_dir}/kwin/effects/plugins/${EFFECT_ID}.so" \
    "${qt_plugin_dir}/kwin/effects/configs/${CONFIG_ID}.so" \
    /usr/share/locale/{fr,pt_BR}/LC_MESSAGES/kwin_windtrail.mo

kwriteconfig6 --file kwinrc --group Plugins \
    --key "${EFFECT_ID}Enabled" --delete

if $purge_settings; then
    for key in Color UseHighlight Thickness Intensity TrailDuration ActivationSpeed Smoothness DisableInFullscreen; do
        kwriteconfig6 --file kwinrc \
            --group "Effect-${EFFECT_ID}" \
            --key "$key" --delete
    done
fi

gdbus call --session \
    --dest org.kde.KWin \
    --object-path /KWin \
    --method org.kde.KWin.reconfigure \
    >/dev/null 2>&1 || true

echo "WindTrail removed."
if $purge_settings; then
    echo "Saved settings were removed too."
fi
