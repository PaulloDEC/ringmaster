# visit.sh tag "keys after main menu, main menu has New Game selected"  -> quits by the menu, diffs the saved files
export DISPLAY=:98; K=/tmp/wp/drive_c/KPC; tag=$1; shift
pkill -f CLIENT.EXE; sleep 2
cp ${AE:-/tmp/ae_before.cfg} $K/autoexec.cfg; cp ${PF:-/tmp/pf_before.cfg} $K/profiles/Player.cfg
bash /tmp/drive.sh 120 >/dev/null 2>&1; sleep 6
xdotool key Return; sleep 2
for k in "$@"; do case $k in snap*) sleep 0.8; import -window root /tmp/v_${tag}_$k.png; convert /tmp/v_${tag}_$k.png -crop 1920x1440+760+0 +repage -resize 900x /tmp/v_${tag}_$k.png;; t:*) xdotool type "${k#t:}"; sleep 0.5;; *) xdotool key $k; sleep 0.7;; esac; done
for i in 1 2 3; do cp $K/profiles/Player.cfg /tmp/v_${tag}_midpf.cfg; done
# back to the main menu and quit
for i in 1 2 3 4; do xdotool key Escape; sleep 0.8; done
import -window root -resize 900x /tmp/v_${tag}_end.png
for i in $(seq 1 ${N:-2}); do xdotool key Down; sleep 0.5; done; xdotool key Return; sleep 1.5; import -window root -resize 900x /tmp/v_${tag}_q.png; xdotool key y; sleep 2; if pgrep -f CLIENT.EXE >/dev/null; then xdotool key Left; sleep 0.5; xdotool key Return; fi; sleep 5
pgrep -f CLIENT.EXE >/dev/null && echo "still running"
s() { tr -d "\r" < $1 | sed "s/ *$//" | grep -v "numruns\|nabledevice" | grep -v "Pad A\|\"Wheel\|\"F8\"" | sed -E "s/(\.[0-9]*[1-9])0+\"/\1\"/; s/\.0+\"/\"/" | sort; }
echo "== $tag autoexec"; diff <(s ${AE:-/tmp/ae_before.cfg}) <(s $K/autoexec.cfg) | grep '^[<>]'
echo "== $tag profile"; diff <(s ${PF:-/tmp/pf_before.cfg}) <(s $K/profiles/Player.cfg) | grep '^[<>]'
