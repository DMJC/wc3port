Wing Commander III port for Linux
=================================

A native C port of WC3W.EXE. It needs the original game's files: Wing
Commander III from the Kilrathi Saga or the Wing Commander 3 30th
Anniversary Edition (for example the GOG release). No game files are
included.

Running
-------

    ./wc3port --game-dir /path/to/Kilrathi_Saga

Give the folder that holds WC3W.EXE and the .TRE files. The folder is
remembered, so later runs need only ./wc3port. Game arguments go after it,
e.g. ./wc3port 5 -Mitchell -Safe -MMISNLG04 -C3 flies a mission directly.

The game folder is only read. Saves, settings and the log (wc3sa.log) are
kept in ~/.local/share/wc3port (set WC3PORT_DATA for another folder).

Needs
-----

- an x86-64 Linux system;
- SDL2 (libSDL2-2.0.so.0; the package libsdl2-2.0-0 or SDL2);
- for the HD cutscenes and comm clips (when the game folder has
  Master_FMVs_Upscaled): the FFmpeg libraries this release was built
  against (libavcodec, libavformat, libavutil; see the release notes).
  Without them the game plays its own cutscenes.

bin/wc3-x86_64 is the 64-bit build and runs by default. bin/wc3-i686 is the
32-bit build (WC3PORT_32=1 ./wc3port); it needs the 32-bit SDL2 and FFmpeg.

Settings
--------

Environment variables: WC3SA_FULLSCREEN=0 starts in a window (Alt+Enter
switches at any time), WC3SA_SCALE sets the window scale, WC3SA_HDMOVIES=0
plays the game's own cutscenes, WC3SA_HDAUDIO=0 keeps the game's own
cutscene sound, WC3SA_NOSOUND=1, WC3SA_NOJOY=1, SDL_AUDIODRIVER (pipewire,
pulseaudio, alsa).

Licence: GNU GPL v3 (LICENSE). Source: https://github.com/DMJC/wc3port
