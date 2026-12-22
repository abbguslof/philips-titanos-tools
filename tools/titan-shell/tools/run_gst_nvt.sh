#!/bin/sh
# Usage: run_gst_nvt.sh <log prefix> <seconds> <gst-launch pipeline ...>
# Runs a standalone GStreamer pipeline on the TV with the vendor decoder/sink environment
# (nvt-env.txt) and records the kernel log for the same period.
# Writes <prefix>.log (gst-launch output) and <prefix>.kmsg (kernel messages).
# With nvtvideosink in the pipeline the video goes to the TV's video plane: it is VISIBLE
# unless an opaque window (the launcher) covers the screen.
HERE=$(dirname "$0"); PREFIX=$1; SECS=$2; shift 2
ssh tv 'R=/mtd_rwarea/apdat/titan-shell; mkdir -p $R/var/tmp
MARK=titan-mark-$$-$(date +%s); echo "$MARK" > /dev/kmsg
cat /dev/kmsg > $R/var/tmp/titan-kmsg.txt 2>/dev/null &
K=$!
cd /mtd_apexe/board && env GST_PLUGIN_SYSTEM_PATH_1_0=$R/usr/lib/gstreamer-1.0 GST_PLUGIN_SCANNER=$R/usr/libexec/gstreamer-1.0/gst-plugin-scanner GST_REGISTRY_UPDATE=no XDG_RUNTIME_DIR=/tmp WAYLAND_DISPLAY=wayland-0 MALI_EGL_PLATFORM=wayland ALSA_CONFIG_PATH=/mtd_apexe/board/etc/alsa.conf '"$(cat "$HERE/nvt-env.txt")"' '"$EXTRA_ENV"' timeout '"$SECS"' $R/usr/bin/gst-launch-1.0 '"$*"' 2>&1
echo "gst-launch exit=$?"
sleep 1; kill $K; echo "=== KMSG"; sed -n "/$MARK/,\$p" $R/var/tmp/titan-kmsg.txt; rm $R/var/tmp/titan-kmsg.txt' > "$PREFIX.all" 2>&1
sed -n '1,/^=== KMSG/p' "$PREFIX.all" > "$PREFIX.log"; sed -n '/^=== KMSG/,$p' "$PREFIX.all" > "$PREFIX.kmsg"; rm "$PREFIX.all"
echo "log lines=$(wc -l < "$PREFIX.log") kmsg lines=$(wc -l < "$PREFIX.kmsg")"
