G=/tmp/wp/drive_c/KPC; export PULSE_SERVER=unix:/tmp/pr/psock DISPLAY=:98
(timeout 130 parec -d null.monitor --format=s16le --rate=44100 --channels=2 > /tmp/mus/game2.raw) &
bash /tmp/drive.sh 118; sleep 6
if ! grep -q menus1 $G/dinput_proxy.log; then echo STUCK; tail -3 $G/ringmaster_ren.log | cut -c1-100; import -window root -resize 600x /tmp/stuck.png; P=$(pgrep -f 'CLIENT.EXE' | tail -1); for t in /proc/$P/task/*; do echo "$(basename $t) $(cat $t/stat | awk '{print $3,$14}') $(cat $t/wchan)"; done; for k in 1 2 3 4; do xdotool key Escape; sleep 1.5; done; sleep 4; grep -c menus1 $G/dinput_proxy.log; fi
sleep 108; grep "\[music\]\|\[test\]" $G/dinput_proxy.log; tail -5 $G/error.log
ffmpeg -y -loglevel error -f s16le -ar 44100 -ac 2 -i /tmp/mus/game2.raw -lavfi "showwavespic=s=1500x240,format=rgb24" -frames:v 1 /tmp/mus/w.png
