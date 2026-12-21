#!/bin/sh
# Usage: kmsg_capture.sh start            (prints nothing; starts recording the TV's kernel log)
#        kmsg_capture.sh stop <out file>  (stops and stores what was logged since "start")
case "$1" in
start) ssh tv 'MARK=titan-mark-$$-$(date +%s); echo "$MARK" > /tmp/titan-kmsg.mark; echo "$MARK" > /dev/kmsg; cat /dev/kmsg > /tmp/titan-kmsg.txt 2>/dev/null </dev/null & echo $! > /tmp/titan-kmsg.pid' ;;
stop)  ssh tv 'kill $(cat /tmp/titan-kmsg.pid); sed -n "/$(cat /tmp/titan-kmsg.mark)/,\$p" /tmp/titan-kmsg.txt; rm /tmp/titan-kmsg.txt /tmp/titan-kmsg.pid /tmp/titan-kmsg.mark' > "$2"; echo "kmsg lines=$(wc -l < "$2")" ;;
esac
