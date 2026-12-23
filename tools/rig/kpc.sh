cd /tmp/wp/drive_c/KPC; rm -f *.log error.log
env -i HOME=/root PULSE_SERVER=unix:/tmp/pr/psock PATH=/usr/bin:/bin DISPLAY=:98 WINEPREFIX=/tmp/wp WINEDEBUG=${DBG:--all} WINEDLLOVERRIDES="dinput=n,b" timeout ${T:-40} wine CLIENT.EXE -windowtitle "The Nightmare Child" -exedir 'C:\KPC' $REZ -rez 'C:\KPC' -rez 'C:\KPC\KPCPatch.rez' "$@" > /tmp/kpc.out 2>&1
