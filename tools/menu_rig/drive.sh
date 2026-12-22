# skip the movies, then screenshots; $1 = seconds to stay, rest: passed on
S=$1; shift
(T=$((S+25)) DBG=${DBG:--all} bash /tmp/kpc.sh +ErrorLog 1 +AlwaysFlushLog 1 "$@" &)
export DISPLAY=:98; sleep 8
for i in 1 2 3 4 5 6; do xdotool key Escape; sleep 1.5; done
