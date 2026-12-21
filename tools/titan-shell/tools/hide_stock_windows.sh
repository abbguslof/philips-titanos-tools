#!/bin/sh
# Usage: hide_stock_windows.sh <seconds before hiding> <seconds hidden>
# VISIBLE: makes the stock UI's two browser windows fully transparent for a while, then restores
# them, with the firmware's own compositor tool (nvt-wlc -a).  Needed for on-panel video tests:
# the launcher window (order 5) lies between our page (order 7) and the video plane.
# The whole sequence runs on the TV in the background, so the windows are restored even if the
# connection from the PC drops.  Result is in /mtd_rwarea/apdat/titan-shell/var/tmp/titan-alpha.log on the TV.
ssh tv 'mkdir -p /mtd_rwarea/apdat/titan-shell/var/tmp; cat > /mtd_rwarea/apdat/titan-shell/var/tmp/titan-alpha2.sh <<"EOS"
export XDG_RUNTIME_DIR=/tmp WAYLAND_DISPLAY=wayland-0 LD_LIBRARY_PATH=/mtd_apexe/board/lib
W=/mtd_apexe/board/com.nvt.wayland/bin/debug/nvt-wlc
PIDS=$($W -l 2>&1 | sed -n "s/.*pid:\([0-9]*\) top-level window .omi_worker_seamless.*/\1/p")
sleep $1
for p in $PIDS; do $W -p $p -a 0; done
echo "hidden: $(date +%T) pids: $(echo $PIDS)"
sleep $2
for p in $PIDS; do $W -p $p -a 255; done
echo "restored: $(date +%T)"; $W -l 2>&1 | grep -A1 top-level
EOS
sh /mtd_rwarea/apdat/titan-shell/var/tmp/titan-alpha2.sh '"$1"' '"$2"' </dev/null >/mtd_rwarea/apdat/titan-shell/var/tmp/titan-alpha.log 2>&1 &'
