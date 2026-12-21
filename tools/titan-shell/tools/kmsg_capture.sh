#!/bin/sh
# Usage: kmsg_capture.sh start            (prints nothing; starts recording the TV's kernel log)
#        kmsg_capture.sh stop <out file>  (stops and stores what was logged since "start")
case "$1" in
start) ssh tv 'mkdir -p /mtd_rwarea/apdat/titan-shell/var/tmp; MARK=titan-mark-$$-$(date +%s); echo "$MARK" > /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.mark; echo "$MARK" > /dev/kmsg; cat /dev/kmsg > /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.txt 2>/dev/null </dev/null & echo $! > /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.pid' ;;
stop)  ssh tv 'kill $(cat /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.pid); sed -n "/$(cat /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.mark)/,\$p" /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.txt; rm /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.txt /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.pid /mtd_rwarea/apdat/titan-shell/var/tmp/titan-kmsg.mark' > "$2"; echo "kmsg lines=$(wc -l < "$2")" ;;
esac
