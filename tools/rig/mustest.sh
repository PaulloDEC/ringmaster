export PULSE_SERVER=unix:/tmp/pr/psock DISPLAY=:98; G=/tmp/wp/drive_c/KPC
(timeout 130 parec -d null.monitor --format=s16le --rate=44100 --channels=2 > /tmp/mus/game2.raw) &
bash /tmp/drive.sh 110; sleep 3
c() { xdotool type --delay 40 "$1"; xdotool key Return; sleep $2; }
xdotool key grave; sleep 1; import -window root -resize 900x /tmp/pm.png
c "music song2" 1; c "musicintensity 1" 12; c "musicintensity 2" 14; c "musicintensity 3" 14; c "musicintensity 1" 12; c "music song1" 2; c "musicintensity 2" 14; c "musicintensity 0" 5
import -window root -resize 900x /tmp/pm2.png
grep "\[music\]" $G/dinput_proxy.log; tail -8 $G/error.log
