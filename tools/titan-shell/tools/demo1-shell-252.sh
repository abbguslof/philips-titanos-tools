#!/bin/sh
# Home page on the WPE 2.52.6 runtime, in the app manager's [demo1] slot (the 2.42 version is
# titan-shell/demo1-shell.sh). Same settings file: $R/var/demo1.conf.
. /mtd_rwarea/apdat/titan-shell-252/env.sh
LOG=$R2/var/log/demo1-shell.log
mkdir -p $R2/var/log $R2/var/cache $R2/var/data 2>/dev/null
if ( : >>"$LOG" ) 2>/dev/null; then exec >>"$LOG" 2>&1; else exec >/dev/console 2>&1; fi
echo "=== demo1 shell 2.52 pid $$ $(cat /proc/self/attr/current 2>/dev/null) $(date +%T)"
C=$R/var/demo1.conf
URL=$(sed -n 's/^URL=//p' $C 2>/dev/null | head -n 1)
TIMEOUT_MS=$(sed -n 's/^TIMEOUT_MS=//p' $C 2>/dev/null | head -n 1)
ORDER=$(sed -n 's/^ORDER=//p' $C 2>/dev/null | head -n 1)
APPS=$(sed -n 's/^APPS=//p' $C 2>/dev/null | head -n 1)
case "$APPS" in *[!a-z0-9_.,]*) APPS= ;; esac
[ -n "$URL" ] || URL=about:blank
case "$TIMEOUT_MS" in ''|*[!0-9]*) TIMEOUT_MS=60000 ;; esac
case "$ORDER" in [1-9]) ;; *) ORDER=4 ;; esac
exec env -i $COMMON GST_REGISTRY_UPDATE=no TITAN_RENDER_ORDER=$ORDER WPE_TITAN_STATS=0 \
  TITAN_RENDER_NAM_APP=COM.NOVATEK.DEMO1 TITAN_RENDER_TIMEOUT_MS=$TIMEOUT_MS TITAN_RENDER_APPS=$APPS TITAN_RENDER_OK_FILE=$R2/var/home-fails \
  TITAN_RENDER_SETTINGS_TOKEN=/swdl/UI/page/titan-token.js \
  $R2/titan-render "$URL"
