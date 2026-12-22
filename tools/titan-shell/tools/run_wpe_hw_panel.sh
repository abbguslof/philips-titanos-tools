#!/bin/sh
# Usage: run_wpe_hw_panel.sh <log file> <timeout ms> <page URL>
# VISIBLE AND AUDIBLE: shows the page on the TV panel (window order 7, above the launcher) with
# hardware video decoding on the TV's video plane behind it (hole punch).  Run only when the
# user is at the TV.
HERE=$(dirname "$0")
# STOCK=1 adds the GStreamer/OMX settings the stock NVT browser runs its vendor plugins with
# (not needed for decoding in the tests so far; try it if the video sink misbehaves).
STOCK_GST_ENV="GST_DRM_SETTOKEN=yes GST_EFFECT_BAR_DELAY_TIME=40 GST_IMAGE_DISPLAY_FRAME_RATE=3000 GST_IMAGE_REFER_TO_PANEL_SIZE=yes GST_MEDIA_CODEC_PATH=/mtd_apexe/board/media_codecs.xml GST_ONLY_DISABLE_DOLBYVISION=yes GST_SEND_OUT_RENDER_SETTING=0 GST_TCL_DIVX34_NOTSUPPORT=yes GST_TIZEN3_MM=yes GST_VIDEO_PIC_MODE_ORIGINAL_MAY_SCALE=yes OMX_AUD_OUPUT_BUFFER_SIZE=81760 OMX_DISABLE_MMAP=1 OMX_OUPUT_BUFFER_SIZE=81760"
[ "$STOCK" = 1 ] || STOCK_GST_ENV=""
# DIRECT=1: the web process draws straight to the TV's compositor (libWPEBackend-titan) instead
# of going through the harness's own window; prints per-second "[wpe-titan] N fps" lines.
[ "$DIRECT" = 1 ] && EXTRA_ENV="TITAN_RENDER_DIRECT=1 WPE_TITAN_STATS=1 $EXTRA_ENV"
EXTRA_ENV="$(cat "$HERE/nvt-env.txt") $STOCK_GST_ENV TITAN_RENDER_PRESENT=1 TITAN_RENDER_ALPHA=1 TITAN_RENDER_ORDER=${ORDER:-7} WEBKIT_GST_HOLEPUNCH_SINK=titanvideosink TITAN_VIDEO_VIEW_SIZE=1920x1080 GST_DEBUG=titanvideosink:5 GST_DEBUG_NO_COLOR=1 $EXTRA_ENV" \
  "$HERE/run_wpe_smoke.sh" "$1" "$2" board "$3"
