#!/bin/sh
# Runs the original WC3W.EXE with build/WC3EN.dll under Wine in a private
# prefix. By default the game gets its own nested X display (Xephyr :9,
# 640x480) so screenshots can capture only the game:
#   import -display :9 -window root shot.png
# NESTED=0 runs on the current display instead. Extra env (WC3PORT_VERIFY=1,
# WC3PORT_NOHOOK=1) is passed through. Log: run/wc3port.log
cd "$(dirname "$0")/run"
WINE=${WINE:-$HOME/.local/share/lutris/runners/wine/wine-staging-11.2-x86_64/bin/wine}
export WINEPREFIX=${WINEPREFIX:-$(cd .. && pwd)/prefix} WINEDEBUG=${WINEDEBUG:--all}
# XDISP=10 uses another nested display (and WC3PORT_LOG another log name) so
# test runs can go on beside a game being played on :9.
XD=${XDISP:-9}
if [ "${NESTED:-1}" = 1 ]; then
  if ! xdpyinfo -display :$XD >/dev/null 2>&1; then
    Xephyr :$XD -screen 640x480x24 -title wc3port-$XD -no-host-grab >/dev/null 2>&1 &
    sleep 1
  fi
  export DISPLAY=:$XD
  unset WAYLAND_DISPLAY
  # Xephyr lists 480x640 before 640x480, so Wine's switch to 640x480 picks
  # the portrait mode rotated left and the window shows the game on its
  # side (screenshots of the root window still look right). Put it back to
  # the real 640x480, unrotated, whenever that happens; ends with the display.
  ( while out=$(xrandr -display :$XD 2>/dev/null); do
      echo "$out" | sed -n 2p | grep -Eq " (left|right|inverted) \(" &&
        xrandr -display :$XD -s 640x480 -o normal
      sleep 1
    done ) &
fi
exec "$WINE" "$PWD/WC3W.EXE" "$@"
