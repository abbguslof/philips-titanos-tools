#!/bin/sh
# Usage: run_wpe_smoke.sh <log file> <timeout ms> <opera|board> <page URL>
# Runs the titan-render harness on the TV against one page and stores the full output locally.
# It first stops any titan-render already running on the TV, including one the app manager started.
# WPE_SHELL_DISABLE_MEDIA_DISK_CACHE=1: without it WebKit downloads a whole progressive file into
# /tmp (RAM on this TV) and keeps playback paused until the download has finished.
LOG=$1; TIMEOUT=$2; PAIR=$3; URL=$4
if [ "$PAIR" = opera ]; then
  CDMENV="THUNDER_WVSRV_PATH=/mtd_apexe/board/com.nvt.opera/lib/libwvsrvapi.so THUNDER_CDM_PATH=/mtd_apexe/board/com.nvt.opera/lib/libwidevine_ce_cdm_shared.so"
else
  CDMENV=""
fi
ssh tv "pkill -9 titan-render 2>/dev/null; pkill -9 WPEWebProcess 2>/dev/null; pkill -9 WPENetworkProce 2>/dev/null; sleep 1
env LD_LIBRARY_PATH=/mtd_rwarea/apdat/titan-shell/mali_shim:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:/mtd_rwarea/apdat/titan-shell/usr/lib \
XDG_RUNTIME_DIR=/tmp XDG_DATA_HOME=/mtd_rwarea/apdat/titan-shell/var/data XDG_DATA_DIRS=/mtd_rwarea/apdat/titan-shell/share WAYLAND_DISPLAY=wayland-0 \
MALI_EGL_PLATFORM=wayland MALI_WAYLAND_ORDER=5 MALI_WAYLAND_WIDTH=1920 MALI_WAYLAND_HEIGHT=1080 \
MALI_FBDEV_WIDTH=1920 MALI_FBDEV_HEIGHT=1080 FRAMEBUFFER=/dev/fb0 \
WAYLAND_OUTPUT_SIZE=1920x1080 OPERA_EGL_SCREEN_SIZE=1920x1080 \
FONTCONFIG_FILE=/mtd_apexe/board/com.tpv.opera/browser_dir/Fontconfig/fonts.conf \
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 \
THUNDER_SHIM_LOG=1 THUNDER_WV_LOGLEVEL=1 \
THUNDER_WV_STORAGE=/mtd_rwarea/thunder-widevine-store $CDMENV \
GST_REGISTRY=/mtd_rwarea/apdat/titan-shell/var/gst-registry.bin GST_REGISTRY_UPDATE=no XDG_CACHE_HOME=/mtd_rwarea/apdat/titan-shell/var/cache WPE_SHELL_DISABLE_MEDIA_DISK_CACHE=1 \
ALSA_CONFIG_PATH=/mtd_apexe/board/etc/alsa.conf LD_PRELOAD=/mtd_apexe/board/lib/libs/libasound.so.2.0.0:/mtd_rwarea/apdat/titan-shell/mali_shim/libmali-nodelay.so \
$EXTRA_ENV \
TITAN_RENDER_TIMEOUT_MS=$TIMEOUT \
/swdl/telnet/titan-render '$URL' 2>&1" > "$LOG" 2>&1
echo "exit=$? lines=$(wc -l < "$LOG")"
