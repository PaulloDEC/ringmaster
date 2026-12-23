#!/bin/bash
# A new workspace: setup.sh <ringmaster_workspace_*.zip ...>   Installs the tools, puts the game files back and starts screen and sound.
# Everything uses fixed places: /home/claude (repo, bins, decomp, levels, rel) and /tmp (scripts, Wine prefix /tmp/wp).
R=$(cd "$(dirname "$0")" && pwd); export DEBIAN_FRONTEND=noninteractive
dpkg --add-architecture i386; apt-get update -qq
apt-get install -y -qq gcc-mingw-w64-i686 gcc-mingw-w64-x86-64 imagemagick xdotool xvfb ffmpeg
apt-get install -y -qq --no-install-recommends wine wine64 wine32:i386 pulseaudio pulseaudio-utils libpulse0:i386 libasound2-plugins:i386 libgl1:i386 libgl1-mesa-dri:i386 libglx-mesa0:i386
pip install -q --break-system-packages pefile capstone numpy pillow scipy fonttools
cp "$R"/*.sh /tmp/; cp "$R"/analysis/* /tmp/; rm -f /tmp/setup.sh; mkdir -p /tmp/mus /home/claude/rel/out /home/claude/rel/tool
bash /tmp/xv.sh
[ -d /tmp/wp/dosdevices ] || env -i HOME=/root PATH=/usr/bin:/bin DISPLAY=:98 WINEPREFIX=/tmp/wp WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -i >/dev/null 2>&1
[ $# -gt 0 ] && python3 "$R/bundle.py" unpack "$@"
bash /tmp/snd.sh
