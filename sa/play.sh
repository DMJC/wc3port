#!/bin/sh
# usage: sa/play.sh [game args...]   the standalone build, with sound, from
# run_sa (the game's data linked there, its own saves). Runs on $DISPLAY;
# e.g. DISPLAY=:9 sa/play.sh, or with a mission: sa/play.sh 5 -Mitchell -Safe -MMISNLG04 -C3
# Fullscreen by default; Alt+Enter switches to a window and back. HD cutscenes
# and in-flight comm clips from Master_FMVs_Upscaled when present, else the
# game's own (WC3SA_HDMOVIES=0: always the game's own).
# Options in the environment: WC3SA_FULLSCREEN=0 (start in a window),
# WC3SA_SCALE (window scale, default 2), WC3SA_NOSOUND=1, WC3SA_NOJOY=1, WC3SA_KEEPFOCUS=1
# (keeps playing when the window loses focus), SDL_AUDIODRIVER (pulseaudio,
# pipewire, alsa), WC3SA_64=1 (the 64-bit build, build/sa64/wc3: sa/build64.sh).
# The log is run_sa/wc3sa.log.
cd "$(dirname "$0")/../run_sa" || exit 1
[ "${WC3SA_64:-0}" != 0 ] && exec ../build/sa64/wc3 "$@"
exec ../build/sa/wc3 "$@"
