# Environment for the WPE 2.52 runtime ($R2) with the shared TV pieces from $R. Sourced by the run scripts.
R=/mtd_rwarea/apdat/titan-shell
R2=/mtd_rwarea/apdat/titan-shell-252
COMMON="PATH=/bin:/usr/bin:/sbin:/usr/sbin HOME=/root
 LD_LIBRARY_PATH=$R2/nvt/prefer:$R/mali_shim:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:$R2/usr/lib:/mtd_apexe/board/lib/nlib
 LD_PRELOAD=/mtd_apexe/board/lib/libs/libasound.so.2.0.0:$R/mali_shim/libmali-nodelay.so:$R/nvt/libnvtcompat.so
 XDG_RUNTIME_DIR=/tmp XDG_DATA_HOME=$R2/var/data XDG_DATA_DIRS=$R/share XDG_CACHE_HOME=$R2/var/cache WAYLAND_DISPLAY=wayland-0
 MALI_EGL_PLATFORM=wayland MALI_WAYLAND_ORDER=5 MALI_WAYLAND_WIDTH=1920 MALI_WAYLAND_HEIGHT=1080
 MALI_FBDEV_WIDTH=1920 MALI_FBDEV_HEIGHT=1080 FRAMEBUFFER=/dev/fb0 WAYLAND_OUTPUT_SIZE=1920x1080 OPERA_EGL_SCREEN_SIZE=1920x1080
 FONTCONFIG_FILE=/mtd_apexe/board/com.tpv.opera/browser_dir/Fontconfig/fonts.conf
 WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 WPE_SHELL_DISABLE_MEDIA_DISK_CACHE=1 THUNDER_WV_STORAGE=/mtd_rwarea/thunder-widevine-store
 GST_PLUGIN_SYSTEM_PATH_1_0=$R2/usr/lib/gstreamer-1.0 GST_PLUGIN_SCANNER=$R2/usr/libexec/gstreamer-1.0/gst-plugin-scanner
 GST_PLUGIN_PATH_1_0=$R/nvt/plugins GST_OMX_CONFIG_DIR=$R/nvt GST_REGISTRY=$R2/var/gst-registry-nvt.bin
 ALSA_CONFIG_PATH=/mtd_apexe/board/etc/alsa.conf WEBKIT_GST_HOLE_PUNCH_QUIRK=titan WEBKIT_GST_HOLEPUNCH_SINK=titanvideosink TITAN_VIDEO_VIEW_SIZE=1920x1080
 TITAN_RENDER_RUNTIME=$R2 TITAN_RENDER_DIRECT=1"
