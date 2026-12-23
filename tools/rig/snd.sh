# sound for the rig: PulseAudio with a silent output that can be recorded. It dies when idle too long: run this again
unset PULSE_SERVER; pgrep -x pulseaudio >/dev/null || { rm -rf /tmp/pr; mkdir -m700 /tmp/pr; XDG_RUNTIME_DIR=/tmp/pr pulseaudio --start --exit-idle-time=-1 --load="module-null-sink" --load="module-native-protocol-unix auth-anonymous=1 socket=/tmp/pr/psock" 2>/dev/null; sleep 1; }
PULSE_SERVER=unix:/tmp/pr/psock pactl set-default-source null.monitor
