#!/usr/bin/env bash
set -e

gcc -O2 -Wall -Wextra cozy_core.c linux/platform_linux.c -I. -o cozydesk \
  $(pkg-config --cflags --libs gtk4 gtk4-layer-shell-0) -lm

mkdir -p "$HOME/.config/autostart"
cat > "$HOME/.config/autostart/cozydesk.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=CozyDesk
Exec=$(pwd)/cozydesk --mode snow
X-KDE-autostart-after=panel
EOF

if command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
  x86_64-w64-mingw32-gcc -O2 -mwindows -Wall -Wextra cozy_core.c windows/platform_win32.c \
    -I. -o cozydesk-win64.exe -lgdi32 -luser32 -lshell32 -lm
fi