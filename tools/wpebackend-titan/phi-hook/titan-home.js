/* titan-home.js: the titan shell is the TV's home screen.
 *
 * PHI (the TV's own UI, mframework/webui/PHI/page) runs from the copy the
 * stock run_custom_impl.sh bind-mounts from /swdl/UI/page. This file goes next
 * to that copy's index.html, loaded by one line before </body>:
 *     <script src="titan-home.js"></script>
 * Give it the same SELinux label as the other page files (default_t); a
 * changed index.html needs a cold boot.
 *
 * The shell is appmgr app "demo1" (nvt.app.ini, property IPCKEY). This hook
 * only asks appmgr to bring it to the foreground, with the call PHI itself uses
 * to switch processes on, RpcSystemSwitchOnProcess({params:{name:"demo1"}}),
 * then Scheduler.exit({type:14, exitAlexa:true}), what PHI does after it starts
 * an app, so its own pages close. It does that:
 *   - on Home;
 *   - when PHI asks for the stock home itself: RpcAppsWakeup with appName
 *     "saphilauncher" or "homelauncher" (the Home key's stock path, back from
 *     apps and the internet source, the network page, remote pairing, demos...);
 *   - at power-on, once PHI has started, if the TV comes up on the home source
 *     (SmartTV 9) or the internet source (14);
 *   - a moment after waking from standby (setup.system.fastboot.remind.UI), on
 *     the same sources;
 *   - after leaving an app the shell started. The native side shows the stock
 *     home then, without asking PHI. The shell writes
 *     /tmp/titan-shell.launched-app just before it switches an app on (appmgr
 *     then kills the shell) and deletes it when it starts or when the switch-on
 *     fails. While the shell is the home the hook polls every 2 s. Once the
 *     marker is there and an app has held the front (shell gone, idtv
 *     behind), idtv coming back to the front on the home source brings the
 *     shell back. A marker no app follows within 60 s is ignored; Home wins
 *     over a pending return; double Home ends it.
 * Home twice (a second press within 800 ms) switches the shell off and runs
 * PHI's stock Home (shim.checkAndStartLauncher). The stock home then stays,
 * including for PHI's own requests, until the next single Home or a wake.
 * Held Home repeats its keydown (~480 ms, then every ~105 ms, often with no
 * keyup), so a keydown without a keyup counts as a second press only if no
 * further keydown follows within 250 ms.
 *
 * Home and PHI's home requests stay stock:
 *   - when the kill-switch file exists
 *     (/mtd_rwarea/apdat/titan-shell/home-hook.disabled, checked through
 *     RpcSystemCheckFileExist);
 *   - during first-run setup (IS_VIRGIN);
 *   - until the terms of use are known to be accepted
 *     (/mnt/browser/tou/accepted_tou, or PHI's window.touFile = 1): without
 *     them the native side answers the launcher request so that PHI shows the
 *     terms, and that flow must run;
 *   - when PHI lacks the RPC, or switching on fails.
 * A watchdog asks appmgr 10 s after a switch-on whether the shell runs
 * (RpcSystemGetProcessState state 1-3). titan-render quits when another app
 * comes to the front, so a shell that is gone counts as failed only when the
 * TV's own UI (idtv, state 3) is back in front on the home source (9 or 14),
 * with no app marker, and PHI has had no global key since the switch-on (Guide,
 * Source, the app buttons...; Home and volume don't count). Then the watchdog
 * switches it off and runs the stock home. Nothing here throws into PHI.
 *
 * The listeners capture on window, so they run before PHI's own capture
 * listener on document.body (win-manager.js dispatchKey) and the shim's
 * VK_HOME case, as Cactarium's hook did.
 */
(function () {
    'use strict';
    var APP = 'demo1';
    var TV_UI = 'idtv';      /* appmgr's name for the TV's own UI (framework-daemon) */
    var KILL_FILE = '/mtd_rwarea/apdat/titan-shell/home-hook.disabled';
    var TOU_FILE = '/mnt/browser/tou/accepted_tou';
    var HOME_APPS = { saphilauncher: true, homelauncher: true };
    var HOME_SOURCES = { 9: true, 14: true }; /* SmartTV (home), Internet */
    var WAKE_NOTIFICATION = 'setup.system.fastboot.remind.UI';
    var DOUBLE_MS = 800;     /* a second press within this of the first gives stock Home */
    var SETTLE_MS = 250;     /* a keydown without keyup is a second tap if nothing follows */
    var REPEAT_GAP_MS = 400; /* keydowns closer than this, without keyup, are a held key */
    var START_POLL_MS = 1000;   /* power-on: how often to look whether PHI has started */
    var START_POLLS = 180;      /* ... and for how long */
    var TERMS_WAIT_POLLS = 30;  /* power-on and wake wait this many polls for the terms and kill-switch answers */
    var TERMS_UNKNOWN = 'terms not checked yet';
    var WAKE_DELAY_MS = 3000;   /* wake: let PHI and the native side settle first */
    var WATCHDOG_MS = 10000;    /* after a switch-on: is the shell running? */
    var MARKER_FILE = '/tmp/titan-shell.launched-app'; /* written by the shell before it starts an app */
    var APP_POLL_MS = 2000;     /* while the shell is the home: watch for an app it started */
    var MARKER_TTL_MS = 60000;  /* a marker no app follows within this is ignored */

    var w = window;
    var disabled = false;    /* kill switch */
    var killKnown = false;   /* the kill-switch check has answered */
    var stockMode = false;   /* double Home or a failed shell chose the stock home */
    var touAccepted = null;  /* null until the terms check answers */
    var gen = 0;             /* bumped by every decision; stale replies check it */
    var shellHome = false;   /* the shell is the home (we switched it on, no stock choice since) */
    var appWatch = null;     /* {since, appSeen, expired} while the marker exists */
    var polling = false;
    var lastFeatureKeyAt = -1; /* when PHI last got a global key that opens a feature */
    var NO_FEATURE_KEYS = { VK_HOME: true, VK_VOLUME_UP: true, VK_VOLUME_DOWN: true, VK_MUTE: true };
    var press = null;

    function log(msg) {
        try {
            if (typeof w.uiLog === 'function') w.uiLog('[titan-home] ' + msg);
            else if (w.console) w.console.log('[titan-home] ' + msg);
        } catch (e) { /* ignore */ }
    }

    function fn(name) {
        try { return typeof w[name] === 'function' ? w[name] : null; } catch (e) { return null; }
    }

    function sched() {
        try { return w.Scheduler || w.S || null; } catch (e) { return null; }
    }

    function isHome(e) {
        var k = e && e.keyCode;
        return k === 'VK_HOME' || (typeof w.VK_HOME !== 'undefined' && k === w.VK_HOME);
    }

    function swallow(e) {
        try { e.preventDefault(); } catch (x) { /* ignore */ }
        try {
            if (typeof e.stopImmediatePropagation === 'function') e.stopImmediatePropagation();
            else e.stopPropagation();
        } catch (x) { /* ignore */ }
    }

    function resultCode(res) {
        if (typeof res === 'number') return res;
        if (res && typeof res.result === 'number') return res.result;
        return 0;
    }

    function fileExists(path, then) {
        var check = fn('RpcSystemCheckFileExist');
        if (!check) return;
        try {
            Promise.resolve(check({ params: { filePath: path } })).then(function (res) {
                then(!!(res && (res.isFileExist === 1 || res.isFileExist === true)));
            }, function () { /* keep the last answer */ });
        } catch (e) { /* ignore */ }
    }

    function refreshKillSwitch() {
        fileExists(KILL_FILE, function (on) {
            if (on !== disabled) log('kill switch ' + (on ? 'on: home is stock' : 'off'));
            disabled = on;
            killKnown = true;
        });
    }

    function refreshTerms() {
        fileExists(TOU_FILE, function (accepted) { touAccepted = accepted; });
    }

    function termsAccepted() {
        try { if (w.touFile === 1) return true; } catch (e) { /* ignore */ }
        return touAccepted === true;
    }

    function firstRun() {
        try { return !!w.IS_VIRGIN; } catch (e) { return false; }
    }

    /* Why the shell may not replace the home now, or '' if it may. */
    function stockReason() {
        if (disabled) return 'kill switch';
        if (!fn('RpcSystemSwitchOnProcess')) return 'no RpcSystemSwitchOnProcess';
        if (firstRun()) return 'first-run setup';
        if (!termsAccepted()) return touAccepted === null ? TERMS_UNKNOWN : 'terms not accepted';
        return '';
    }

    function getShim() {
        var S = sched(), P = w.Pages;
        if (!S || !P) return null;
        try {
            var page = S.getWindow(-1).getPageByPath(P.shim);
            if (page) return page;
        } catch (e) { /* try the next way */ }
        try { return S.getWindowByPath('/base/shim').getPageByPath(P.shim); } catch (e) { return null; }
    }

    function stockHome(why) {
        log('stock home (' + why + ')');
        var shim = getShim();
        if (!shim || typeof shim.checkAndStartLauncher !== 'function') return;
        try {
            var noop = function () {};
            shim.checkAndStartLauncher({
                type: 'keydown', keyCode: w.VK_HOME || 'VK_HOME', __titanHome: true,
                preventDefault: noop, stopPropagation: noop, stopImmediatePropagation: noop
            });
        } catch (e) { log('stock home failed: ' + e); }
    }

    /* Leave the shell for the stock home until the next single Home or a wake.
     * The stock launcher's own RpcAppsWakeup then passes through. */
    function enterStock(why, thenHome) {
        stockMode = true;
        shellHome = false;
        appWatch = null;
        gen++;
        var off = fn('RpcSystemSwitchOffProcess');
        if (off) {
            try { Promise.resolve(off({ params: { name: APP } })).then(null, function () {}); } catch (e) { /* ignore */ }
        }
        if (thenHome) thenHome(why);
    }

    function startWatchdog(my, since) {
        setTimeout(function () {
            if (my !== gen || stockMode) return;
            var get = fn('RpcSystemGetProcessState');
            if (!get) return;
            Promise.resolve().then(function () {
                return get({ params: { name: APP } });
            }).then(function (res) {
                if (my !== gen || stockMode) return;
                var state = res && res.state;
                if (state === 1 || state === 2 || state === 3) return; /* running, in front or not */
                /* Not running. titan-render also quits when another app comes to
                 * the front, so act only if the TV's own UI is back in front. */
                return Promise.resolve(get({ params: { name: TV_UI } })).then(function (tv) {
                    if (my !== gen || stockMode) return;
                    if (!tv || tv.state !== 3) return; /* another app has the screen, or no answer */
                    return exists(MARKER_FILE).then(function (marked) {
                        if (my !== gen || stockMode) return;
                        if (marked !== false) return; /* the shell started an app: the app watch decides */
                        if (lastFeatureKeyAt >= since) { /* the user went to a PHI feature (Guide, Source, an app...) */
                            log('watchdog: ' + APP + ' gone after a global key; leaving it');
                            return;
                        }
                        var getSource = fn('RpcSourceGet');
                        if (!getSource) return;
                        return Promise.resolve(getSource()).then(function (res) {
                            if (my !== gen || stockMode) return;
                            var type = res && res.type;
                            if (!HOME_SOURCES[type]) { /* live TV, HDMI...: the user is somewhere on purpose */
                                log('watchdog: ' + APP + ' gone, source ' + type + ' is not home; leaving it');
                                return;
                            }
                            log('watchdog: ' + APP + ' is in state ' + state + ' and ' + TV_UI + ' is in front ' +
                                WATCHDOG_MS + ' ms after switch-on');
                            enterStock('watchdog', stockHome);
                        });
                    });
                });
            }).then(null, function () { /* no answer: leave it */ });
        }, WATCHDOG_MS);
    }

    /* Bring the shell to the front. Resolves 'on', 'stale' (a newer decision
     * came first) or 'failed' (after onFail ran). */
    function showShell(why, onFail, exitType) {
        var my = ++gen;
        var since = Date.now();
        var on = fn('RpcSystemSwitchOnProcess');
        return Promise.resolve().then(function () {
            return on({ params: { name: APP } });
        }).then(function (res) {
            var code = resultCode(res);
            if (code !== 0) throw new Error('result ' + code);
            if (my !== gen) return 'stale';
            var S = sched();
            try { if (S && typeof S.exit === 'function') S.exit({ type: exitType || 14, exitAlexa: true }); } catch (e) { log('Scheduler.exit: ' + e); }
            log(APP + ' switched on (' + why + ')');
            shellHome = true;
            startWatchdog(my, since);
            startAppWatch();
            return 'on';
        }).then(null, function (err) {
            if (my !== gen) return 'stale';
            log('switching ' + APP + ' on failed (' + why + '): ' + err);
            try { onFail(); } catch (e) { log('fallback failed: ' + e); }
            return 'failed';
        });
    }

    /* Resolves true/false, or null when the RPC is missing or fails. */
    function exists(path) {
        var check = fn('RpcSystemCheckFileExist');
        if (!check) return Promise.resolve(null);
        return Promise.resolve().then(function () {
            return check({ params: { filePath: path } });
        }).then(function (res) {
            return !!(res && (res.isFileExist === 1 || res.isFileExist === true));
        }, function () { return null; });
    }

    /* Resolves appmgr's state number for an app, or null. */
    function processState(name) {
        var get = fn('RpcSystemGetProcessState');
        if (!get) return Promise.resolve(null);
        return Promise.resolve().then(function () {
            return get({ params: { name: name } });
        }).then(function (res) {
            return res && typeof res.state === 'number' ? res.state : null;
        }, function () { return null; });
    }

    function running(state) { return state === 1 || state === 2 || state === 3; }

    /* ---- back from an app the shell started ----
     * The shell writes MARKER_FILE just before it switches an app on (appmgr
     * then kills the shell) and deletes it when it starts. While the shell is
     * the home, poll: once the marker is there and an app has held the front
     * (shell gone, idtv behind), the TV UI coming back to the front on the home
     * source means the app was left: bring the shell back. */
    function startAppWatch() {
        if (polling) return;
        polling = true;
        setTimeout(appTick, APP_POLL_MS);
    }

    function appTick() {
        if (!shellHome || stockMode || disabled) { polling = false; appWatch = null; return; }
        var t = Date.now();
        var marked, shell;
        exists(MARKER_FILE).then(function (m) {
            marked = m;
            return processState(APP);
        }).then(function (st) {
            shell = st;
            if (running(shell)) return null;
            return processState(TV_UI);
        }).then(function (tv) {
            if (!shellHome || stockMode) { polling = false; appWatch = null; return; }
            if (marked === null) { setTimeout(appTick, APP_POLL_MS); return; } /* no answer: try again */
            if (!marked) {
                appWatch = null;
                if (!running(shell) && tv === 3) { /* left without an app: EXIT, or the shell died */
                    shellHome = false;
                    polling = false;
                    log('the shell was left; home watch ends');
                    return;
                }
                setTimeout(appTick, APP_POLL_MS);
                return;
            }
            if (!appWatch) appWatch = { since: t, appSeen: false, expired: false };
            var w = appWatch;
            if (!w.expired && !w.appSeen && t - w.since > MARKER_TTL_MS) {
                w.expired = true;
                log('app marker without an app for ' + (MARKER_TTL_MS / 1000) + ' s: ignored');
            }
            if (w.expired || running(shell)) { setTimeout(appTick, APP_POLL_MS); return; }
            if (tv !== 3) { /* an app has the front */
                if (tv !== null) w.appSeen = true;
                setTimeout(appTick, APP_POLL_MS);
                return;
            }
            if (!w.appSeen) { setTimeout(appTick, APP_POLL_MS); return; }
            /* the app was left and the TV UI is in front */
            var get = fn('RpcSourceGet');
            return Promise.resolve(get ? get() : null).then(function (res) {
                var type = res && res.type;
                appWatch = null;
                if (!HOME_SOURCES[type]) {
                    log('left the app for source ' + type + '; home watch ends');
                    shellHome = false;
                    polling = false;
                    return;
                }
                var reason = stockReason();
                if (reason || stockMode) { polling = false; shellHome = false; log('back from app stays stock: ' + (reason || 'stock mode')); return; }
                polling = false; /* showShell starts the watch again */
                showShell('back from app', function () { enterStock('back from app failed'); }, type);
            });
        }).then(null, function (e) {
            log('app watch error: ' + e);
            setTimeout(appTick, APP_POLL_MS);
        });
    }

    /* ---- Home key ---- */

    function toStock(p, why) {
        p.stock = true;
        enterStock(why, stockHome);
    }

    function onKeyDown(e) {
        var t = Date.now();
        var p = press;
        var fresh = !p || (t - p.at >= DOUBLE_MS && t - p.last > REPEAT_GAP_MS);
        if (fresh) {
            var reason = stockReason();
            if (reason) { /* stock Home */
                log('Home is stock: ' + reason);
                press = null;
                refreshKillSwitch();
                refreshTerms();
                return;
            }
            press = p = { at: t, last: t, downs: 1, up: false, stock: false, decided: false, settle: null };
            swallow(e);
            stockMode = false;
            appWatch = null; /* the user's choice wins over a pending return from an app */
            refreshKillSwitch();
            refreshTerms();
            showShell('Home', function () { if (!p.stock) toStock(p, 'switch-on failed'); });
            return;
        }
        swallow(e); /* part of a press we own */
        var sinceLast = t - p.last;
        p.last = t;
        p.downs++;
        if (p.decided) return;
        if (p.up && t - p.at < DOUBLE_MS) { /* keydown, keyup, keydown: a second press */
            p.decided = true;
            toStock(p, 'double press');
            return;
        }
        if (p.settle !== null) { /* another keydown: the key is being held */
            clearTimeout(p.settle);
            p.settle = null;
            p.decided = true;
            return;
        }
        if (!p.up && t - p.at < DOUBLE_MS && sinceLast > 0) {
            /* No keyup: a held key or a second tap whose keyup was lost. A hold
             * keeps repeating; a tap is followed by silence. */
            p.settle = setTimeout(function () {
                p.settle = null;
                if (!p.decided) {
                    p.decided = true;
                    toStock(p, 'double tap');
                }
            }, SETTLE_MS);
        }
    }

    function onKeyUp(e) {
        if (!press) return;
        press.up = true;
        swallow(e);
    }

    function onKey(e) {
        try {
            if (!e || e.__titanHome || !isHome(e)) return;
            if (e.type === 'keydown') onKeyDown(e);
            else if (e.type === 'keyup') onKeyUp(e);
        } catch (x) {
            log('key handler error: ' + x);
        }
    }

    /* ---- PHI's own home requests ---- */

    function wrapWakeup() {
        var original = fn('RpcAppsWakeup');
        if (!original) return;
        w.RpcAppsWakeup = function (args) {
            var self = this, argv = arguments;
            function stock() { return original.apply(self, argv); }
            try {
                var name = args && args.params && args.params.appName;
                if (!HOME_APPS.hasOwnProperty(name)) return stock();
                if (stockMode) return stock();
                var reason = stockReason();
                if (reason) {
                    log('PHI home request (' + name + ') stays stock: ' + reason);
                    refreshTerms();
                    return stock();
                }
                log('PHI home request (' + name + '): opening ' + APP);
                refreshKillSwitch();
                var reply = null;
                return showShell('PHI ' + name, function () {
                    reply = stock();
                }).then(function (outcome) {
                    return outcome === 'failed' ? reply : { result: 0 };
                });
            } catch (e) {
                log('home request handler error: ' + e);
                return stock();
            }
        };
    }

    /* ---- power-on and wake ---- */

    function homeIfOnHomeSource(why, waited) {
        var reason = stockReason();
        waited = waited || 0;
        if ((reason === TERMS_UNKNOWN || !killKnown) && waited < TERMS_WAIT_POLLS) {
            /* the terms or kill-switch check has not answered yet: ask again and wait */
            if (reason === TERMS_UNKNOWN) refreshTerms();
            if (!killKnown) refreshKillSwitch();
            setTimeout(function () { homeIfOnHomeSource(why, waited + 1); }, START_POLL_MS);
            return;
        }
        if (!reason && !killKnown) reason = 'kill switch not known';
        if (reason || stockMode) {
            log(why + ': home stays stock: ' + (reason || 'stock mode'));
            return;
        }
        var get = fn('RpcSourceGet');
        if (!get) return;
        Promise.resolve().then(function () {
            return get();
        }).then(function (res) {
            var type = res && res.type;
            if (!HOME_SOURCES[type]) {
                log(why + ': source ' + type + ' is not home, staying');
                return;
            }
            if (stockReason() || stockMode) return;
            if (why !== 'power-on') { open(); return; }
            /* This page may have been restarted while an app the shell started is
             * in front: do not cover it, wait for it to be left. */
            return exists(MARKER_FILE).then(function (marked) {
                return marked ? stateOrAsk(3) : 3;
            }).then(function (tv) {
                if (stockReason() || stockMode) return;
                if (tv === 3) { open(); return; }
                log('page restarted with an app in front; waiting for it to be left');
                if (tv !== null) appWatch = { since: Date.now(), appSeen: true, expired: false };
                shellHome = true;
                startAppWatch();
            });
            /* one missing answer says nothing: ask again a few times */
            function stateOrAsk(times) {
                return processState(TV_UI).then(function (tv) {
                    if (tv !== null || times <= 1) return tv;
                    return new Promise(function (resolve) { setTimeout(resolve, 500); }).then(function () { return stateOrAsk(times - 1); });
                });
            }
            function open() {
                showShell(why, function () { enterStock(why + ' fallback', stockHome); }, type);
            }
        }, function () { /* no source: leave it */ });
    }

    function whenPhiStarted(then) {
        var polls = 0;
        (function poll() {
            var shim = getShim();
            if (shim && shim.isStarted === true) { then(); return; }
            if (++polls < START_POLLS) setTimeout(poll, START_POLL_MS);
            else log('PHI did not start within ' + (START_POLLS * START_POLL_MS / 1000) + ' s; power-on stays stock');
        }());
    }

    /* PHI's global keys (realrc.key.press, a second subscriber next to the
     * shim's): one that opens a PHI feature stands the watchdog down. */
    function onGlobalKey(e) {
        try {
            var d = e && e.data && e.data.data;
            var name = d && d.KeyCode;
            if (typeof name !== 'string' || !/^VK_/i.test(name)) return;
            if (NO_FEATURE_KEYS[name.toUpperCase()]) return;
            lastFeatureKeyAt = Date.now();
        } catch (x) { /* ignore */ }
    }

    function onWake() {
        try {
            log('wake from standby');
            stockMode = false;
            refreshKillSwitch();
            refreshTerms();
            setTimeout(function () { homeIfOnHomeSource('wake'); }, WAKE_DELAY_MS);
        } catch (e) { log('wake handler error: ' + e); }
    }

    try {
        w.addEventListener('keydown', onKey, true);
        w.addEventListener('keyup', onKey, true);
        wrapWakeup();
        refreshKillSwitch();
        refreshTerms();
        var subscribe = fn('RpcSubscribe');
        if (subscribe) {
            var map = {};
            map[WAKE_NOTIFICATION] = onWake;
            subscribe(map);
            subscribe({ 'realrc.key.press': onGlobalKey });
        }
        setTimeout(function () { whenPhiStarted(function () { homeIfOnHomeSource('power-on'); }); }, START_POLL_MS);
        log('loaded: ' + APP + ' is the home screen');
    } catch (e) { /* PHI keeps working without us */ }
}());
