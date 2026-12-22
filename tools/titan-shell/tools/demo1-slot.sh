#!/bin/sh
# The [demo1] slot of nvt.app.ini points here; what the slot runs is chosen below.
R=/mtd_rwarea/apdat/titan-shell
R2=/mtd_rwarea/apdat/titan-shell-252
# One-shot test: the flag is removed before the test starts, so the next start is the normal home.
F=$R2/var/run-once
if [ -f "$F" ] && rm "$F" && [ ! -f "$F" ]; then exec /bin/sh $R2/demo1-once.sh; fi
# Home page on WPE 2.52.6. The 2.42 one runs instead if $R2/home.disabled exists, if MODE=phi is set,
# or if the last 3 starts on 2.52.6 all ended without a working page (delete $R2/var/home-fails to try again).
if [ -x $R2/titan-render ] && [ -f $R2/demo1-shell-252.sh ] && [ ! -f $R2/home.disabled ] && ! grep -q '^MODE=phi' $R/var/demo1.conf; then
  N=$(cat $R2/var/home-fails 2>/dev/null)
  case "$N" in ''|*[!0-9]*) N=0 ;; esac
  # A start that closed normally (Home, TV / EXIT, an app came up) is not a failure.
  # The log is put away here: a start that dies before writing one must not find an old "[done]".
  L=$R2/var/log/demo1-shell.log
  if [ -f $L ]; then
    grep -q '^\[done\]' $L && N=0
    mv $L $L.1 || rm $L
  fi
  if [ "$N" -lt 3 ] && echo $((N+1)) > $R2/var/home-fails; then
    # titan-render deletes home-fails once the page has reported itself ready and drawn.
    exec /bin/sh $R2/demo1-shell-252.sh
  fi
fi
exec $R/demo1-shell.sh
