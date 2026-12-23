#!/bin/sh
exec env -i HOME=/root PATH=/usr/bin:/bin DISPLAY=:98 WINEPREFIX=/tmp/wp WINEDEBUG=-all "$@"
