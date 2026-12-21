#!/bin/sh
# Started on the TV by the app manager for its [demo1] slot (nvt.app.ini): the WPE shell in
# direct mode with hardware video and remote-control input (TITAN_RENDER_NAM_APP).
# The page, run time and window order come from $R/var/demo1.conf: lines URL=<page>,
# TIMEOUT_MS=<ms> (0 = no limit), ORDER=<1-9>, APPS=<names> and MODE=phi.
R=/mtd_rwarea/apdat/titan-shell
# Log, web cache and page storage (localStorage) go to flash, not to /tmp: /tmp is a RAM drive on this TV and the shell runs
# without a time limit. One previous log is kept.
LOG=$R/var/log/demo1-shell.log
mkdir -p $R/var/log $R/var/cache $R/var/data 2>/dev/null
[ -f "$LOG" ] && mv "$LOG" "$LOG.1" 2>/dev/null
if ( : >>"$LOG" ) 2>/dev/null; then exec >>"$LOG" 2>&1; else exec >/dev/console 2>&1; fi
echo "=== demo1 shell pid $$ $(cat /proc/self/attr/current 2>/dev/null) $(date +%T)"
URL=$(sed -n 's/^URL=//p' $R/var/demo1.conf 2>/dev/null | head -n 1)
TIMEOUT_MS=$(sed -n 's/^TIMEOUT_MS=//p' $R/var/demo1.conf 2>/dev/null | head -n 1)
ORDER=$(sed -n 's/^ORDER=//p' $R/var/demo1.conf 2>/dev/null | head -n 1)
# APPS=<name,name,...>: the TV's own apps (nvt.app.ini names) the home page may switch on.
APPS=$(sed -n 's/^APPS=//p' $R/var/demo1.conf 2>/dev/null | head -n 1)
case "$APPS" in *[!a-z0-9_.,]*) APPS= ;; esac
# MODE=phi: host the TV's own UI page (TITAN_RENDER_PHI_HOST) instead of a home page of ours.
MODE=$(sed -n 's/^MODE=//p' $R/var/demo1.conf 2>/dev/null | head -n 1)
PHI_ENV=
if [ "$MODE" = phi ]; then
  [ -n "$URL" ] || URL=file:///mtd_apexe/board/mframework/webui/PHI/page/index.html
  PHI_ENV="TITAN_RENDER_PHI_HOST=1 TITAN_RENDER_PHI_SHIM=/swdl/telnet/phi-host-shim.js TITAN_RENDER_KEYLOG=1"
fi
[ -n "$URL" ] || URL=about:blank
case "$TIMEOUT_MS" in ''|*[!0-9]*) TIMEOUT_MS=60000 ;; esac
# Window order: the stock UI's window sits at 5. Below it (4) the stock overlays (volume bar,
# on-screen keys) can show over our page; 7 puts our page above everything.
case "$ORDER" in [1-9]) ;; *) ORDER=4 ;; esac
# Start from an empty environment: the app manager passes on the firmware's own GStreamer
# settings (plugin path, registry, scanner), and with those WebKit loads the firmware's
# GStreamer 1.18 plugins instead of the runtime's (seen on the TV: "element qtdemux not found").
exec env -i PATH=/bin:/usr/bin:/sbin:/usr/sbin HOME=/root \
  LD_LIBRARY_PATH=$R/nvt/prefer:$R/mali_shim:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:$R/usr/lib:/mtd_apexe/board/lib/nlib \
  LD_PRELOAD=/mtd_apexe/board/lib/libs/libasound.so.2.0.0:$R/mali_shim/libmali-nodelay.so:$R/nvt/libnvtcompat.so \
  XDG_RUNTIME_DIR=/tmp XDG_DATA_HOME=$R/var/data XDG_DATA_DIRS=$R/share WAYLAND_DISPLAY=wayland-0 XDG_CACHE_HOME=$R/var/cache \
  MALI_EGL_PLATFORM=wayland MALI_WAYLAND_ORDER=5 MALI_WAYLAND_WIDTH=1920 MALI_WAYLAND_HEIGHT=1080 \
  MALI_FBDEV_WIDTH=1920 MALI_FBDEV_HEIGHT=1080 FRAMEBUFFER=/dev/fb0 \
  WAYLAND_OUTPUT_SIZE=1920x1080 OPERA_EGL_SCREEN_SIZE=1920x1080 \
  FONTCONFIG_FILE=/mtd_apexe/board/com.tpv.opera/browser_dir/Fontconfig/fonts.conf \
  WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 WPE_SHELL_DISABLE_MEDIA_DISK_CACHE=1 \
  THUNDER_WV_STORAGE=/mtd_rwarea/thunder-widevine-store \
  GST_PLUGIN_PATH_1_0=$R/nvt/plugins GST_OMX_CONFIG_DIR=$R/nvt \
  GST_REGISTRY=$R/var/gst-registry-nvt.bin GST_REGISTRY_UPDATE=no \
  ALSA_CONFIG_PATH=/mtd_apexe/board/etc/alsa.conf \
  WEBKIT_GST_HOLEPUNCH_SINK=titanvideosink TITAN_VIDEO_VIEW_SIZE=1920x1080 \
  TITAN_RENDER_DIRECT=1 TITAN_RENDER_ORDER=$ORDER WPE_TITAN_STATS=0 \
  TITAN_RENDER_NAM_APP=COM.NOVATEK.DEMO1 TITAN_RENDER_TIMEOUT_MS=$TIMEOUT_MS TITAN_RENDER_APPS=$APPS $PHI_ENV \
  /swdl/telnet/titan-render "$URL"
