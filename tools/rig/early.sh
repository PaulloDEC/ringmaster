# $1 dll, $2 label, $3 runs, $4 pause between Escapes: Escape from the very first moment
G=/tmp/wp/drive_c/KPC; export PULSE_SERVER=unix:/tmp/pr/psock DISPLAY=:98
for i in $(seq $3); do cp $1 $G/dinput.dll; rm -f $G/ringmaster_ren.log $G/dinput_proxy.log
 for w in $(seq 20); do pgrep wineserver >/dev/null || break; sleep 1; done; sync; echo 3 > /proc/sys/vm/drop_caches 2>/dev/null
 (T=60 bash /tmp/kpc.sh +ErrorLog 1 +AlwaysFlushLog 1 >/dev/null 2>&1 &); r=FROZEN; q=0; last=-1
 for k in $(seq 100); do xdotool key Escape; sleep $4; grep -q "Start3D #1 " $G/ringmaster_ren.log 2>/dev/null && { r=menu; break; }; n=$(wc -l < $G/ringmaster_ren.log 2>/dev/null || echo 0); [ $n = $last ] && q=$((q+1)) || q=0; last=$n; [ $k -gt 20 ] && awk "BEGIN{exit !($q*$4>14)}" && break; done
 echo "$2 $i: $r after $k presses; $(tail -1 $G/ringmaster_ren.log | cut -c1-70)"
 if [ $r = FROZEN ]; then import -window root -resize 500x /tmp/frz_$2_$i.png; P=$(pgrep -f 'CLIENT.EXE' | tail -1); for t in /proc/$P/task/*; do echo "   $(cat $t/comm) $(awk '{print $3,$14}' $t/stat)"; done; fi
 for p in $(pgrep -f CLIENT.EXE); do kill $p 2>/dev/null; done; sleep 2; done
