cp "$1" /tmp/wp/drive_c/KPC/Ringmaster.exe; cd /tmp/wp/drive_c/KPC; (/tmp/w.sh wine Ringmaster.exe >/dev/null 2>&1 &)
sleep 12; [ -n "$3" ] && { xdotool mousemove $3 click 1; sleep 2; }
import -window root /tmp/s.png; /tmp/w.sh wineserver -k; convert /tmp/s.png -trim +repage $2; identify $2; convert /tmp/s.png -format "%@" info:
