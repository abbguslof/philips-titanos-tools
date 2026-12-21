#!/bin/sh
# Rebuilds both GStreamer plugin caches on the TV outside WebKit and reports blacklisted plugins.
# The harness runs with GST_REGISTRY_UPDATE=no, so run this after adding or changing plugins.
# (A cache rebuilt from inside a WPE run once blacklisted libgstopengl.so, which silently
# turned off the GL video path.)
HERE=$(dirname "$0")
ssh tv 'R=/mtd_rwarea/apdat/titan-shell
common="GST_PLUGIN_SYSTEM_PATH_1_0=$R/usr/lib/gstreamer-1.0 GST_PLUGIN_SCANNER=$R/usr/libexec/gstreamer-1.0/gst-plugin-scanner XDG_RUNTIME_DIR=/tmp WAYLAND_DISPLAY=wayland-0 MALI_EGL_PLATFORM=wayland ALSA_CONFIG_PATH=/mtd_apexe/board/etc/alsa.conf"
rm -f $R/var/gst-registry.bin $R/var/gst-registry-nvt.bin
echo "== software path cache:"
env $common LD_LIBRARY_PATH=$R/mali_shim:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:$R/usr/lib LD_PRELOAD=/mtd_apexe/board/lib/libs/libasound.so.2.0.0 GST_REGISTRY=$R/var/gst-registry.bin $R/usr/bin/gst-inspect-1.0 -b 2>&1 | grep -v wayland-egl
echo "== hardware path cache:"
cd /mtd_apexe/board && env $common '"$(cat "$HERE/nvt-env.txt")"' $R/usr/bin/gst-inspect-1.0 -b 2>&1 | grep -v wayland-egl
ls -la $R/var/ | awk "{print \$5, \$9}" | grep registry'
