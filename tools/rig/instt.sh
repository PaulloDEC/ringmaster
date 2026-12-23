bash /tmp/xv.sh; cd /home/claude/ringmaster/modules/launcher
env -i HOME=/root PATH=/usr/local/bin:/usr/bin:/bin DISPLAY=:98 WINEPREFIX=/tmp/wp WINEDEBUG=-all timeout 580 python3 test/wine/inst_test.py /home/claude/rel/g10 /home/claude/rel/u113 /tmp/inst > /tmp/inst.txt 2>&1; tail -60 /tmp/inst.txt
