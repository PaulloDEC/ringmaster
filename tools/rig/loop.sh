# $1 = runs, $2 = label
G=/tmp/wp/drive_c/KPC; export PULSE_SERVER=unix:/tmp/pr/psock DISPLAY=:98
for i in $(seq $1); do
  (timeout 24 parec -d null.monitor --format=s16le --rate=44100 --channels=2 > /tmp/mus/l.raw) &
  (T=40 bash /tmp/kpc.sh +ErrorLog 1 +AlwaysFlushLog 1 &) ; sleep 7; for k in 1 2 3 4 5 6 7 8; do xdotool key Escape; sleep 1; grep -q "Start3D" $G/ringmaster_ren.log && break; done; sleep 2
  a=$(wc -l < $G/ringmaster_ren.log); sleep 6; b=$(wc -l < $G/ringmaster_ren.log)
  s=ok; [ $a = $b ] && s=FROZEN; echo "$2 $i: $s 3D $(grep -c 'Start3D #1 ' $G/ringmaster_ren.log)"; 
  if [ $s = FROZEN ]; then P=$(pgrep -f '^CLIENT.EXE\|C:.*CLIENT.EXE' | tail -1); tail -2 $G/ringmaster_ren.log | cut -c1-90; for t in /proc/$P/task/*; do echo "  $(cat $t/comm) $(awk '{print $3,$14}' $t/stat) $(cat $t/wchan)"; done; W=$(env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/wp WINEDEBUG=-all winedbg --command "info proc" 2>/dev/null | grep -i client.exe | awk '{print $1}'); env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/wp WINEDEBUG=-all timeout 40 winedbg --command "attach 0x$W
bt all
detach
quit" 2>/dev/null > /tmp/bt$i.txt; echo "  backtrace $(wc -l < /tmp/bt$i.txt)"; fi
  for p in $(pgrep -f 'CLIENT.EXE'); do kill $p 2>/dev/null; done; sleep 4
done
