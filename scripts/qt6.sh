# SPDX-License-Identifier: GPL-3.0-or-later

# Arch puts qtpaths6 in Qt's private bin directory, but ships qmake6 in /usr/bin.
windtrail_qt_query() {
    if command -v qtpaths6 >/dev/null 2>&1; then
        qtpaths6 --query "$1"
    elif command -v qmake6 >/dev/null 2>&1; then
        qmake6 -query "$1"
    else
        echo "WindTrail needs qtpaths6 or qmake6 (qt6-base on Arch Linux)." >&2
        return 1
    fi
}

windtrail_plugin_dir() {
    local dir
    dir="$(windtrail_qt_query QT_INSTALL_PLUGINS)" || return 1
    if [[ "$dir" != /* || "$dir" == / ]]; then
        echo "Invalid Qt 6 plugin directory: $dir" >&2
        return 1
    fi
    printf '%s\n' "$dir"
}
