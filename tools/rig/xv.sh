pgrep -x Xvfb >/dev/null || { rm -f /tmp/.X98-lock; (setsid Xvfb :98 -screen 0 3440x1440x24 +extension GLX >/dev/null 2>&1 &); sleep 2; }
