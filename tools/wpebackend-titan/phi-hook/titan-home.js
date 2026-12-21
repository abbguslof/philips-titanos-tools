/* titan-home.js: the remote's Home button opens the titan shell.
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
 * to switch processes on:
 *   Home        RpcSystemSwitchOnProcess({params:{name:"demo1"}}), then
 *               Scheduler.exit({type:14, exitAlexa:true}), what PHI does after
 *               it starts an app, so its own pages close.
 *   Home twice  (a second press within 800 ms) RpcSystemSwitchOffProcess for the
 *               shell, then PHI's stock Home (shim.checkAndStartLauncher).
 * Held Home repeats its keydown (~480 ms, then every ~105 ms, often with no
 * keyup), so a keydown without a keyup counts as a second press only if no
 * further keydown follows within 250 ms.
 *
 * Home stays stock when the kill-switch file exists
 * (/mtd_rwarea/apdat/titan-shell/home-hook.disabled, checked through
 * RpcSystemCheckFileExist), when PHI lacks the RPC, or when switching on fails.
 * Nothing here throws into PHI.
 *
 * The listeners capture on window, so they run before PHI's own capture
 * listener on document.body (win-manager.js dispatchKey) and the shim's
 * VK_HOME case, as Cactarium's hook did.
 */
(function () {
    'use strict';
    var APP = 'demo1';
    var KILL_FILE = '/mtd_rwarea/apdat/titan-shell/home-hook.disabled';
    var DOUBLE_MS = 800;     /* a second press within this of the first gives stock Home */
    var SETTLE_MS = 250;     /* a keydown without keyup is a second tap if nothing follows */
    var REPEAT_GAP_MS = 400; /* keydowns closer than this, without keyup, are a held key */

    var w = window;
    var disabled = false;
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

    function refreshKillSwitch() {
        var check = fn('RpcSystemCheckFileExist');
        if (!check) return;
        try {
            Promise.resolve(check({ params: { filePath: KILL_FILE } })).then(function (res) {
                var on = !!(res && (res.isFileExist === 1 || res.isFileExist === true));
                if (on !== disabled) log('kill switch ' + (on ? 'on: Home is stock' : 'off'));
                disabled = on;
            }, function () { /* keep the last answer */ });
        } catch (e) { /* ignore */ }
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
        log('stock Home (' + why + ')');
        var shim = getShim();
        if (!shim || typeof shim.checkAndStartLauncher !== 'function') return;
        try {
            var noop = function () {};
            shim.checkAndStartLauncher({
                type: 'keydown', keyCode: w.VK_HOME || 'VK_HOME', __titanHome: true,
                preventDefault: noop, stopPropagation: noop, stopImmediatePropagation: noop
            });
        } catch (e) { log('stock Home failed: ' + e); }
    }

    function toStock(p, why) {
        p.stock = true;
        var off = fn('RpcSystemSwitchOffProcess');
        if (off) {
            try { Promise.resolve(off({ params: { name: APP } })).then(null, function () {}); } catch (e) { /* ignore */ }
        }
        stockHome(why);
    }

    function switchOn(p) {
        var on = fn('RpcSystemSwitchOnProcess');
        Promise.resolve().then(function () {
            return on({ params: { name: APP } });
        }).then(function (res) {
            var code = resultCode(res);
            if (code !== 0) throw new Error('result ' + code);
            if (p.stock) return; /* a second press already chose the stock launcher */
            var S = sched();
            try { if (S && typeof S.exit === 'function') S.exit({ type: 14, exitAlexa: true }); } catch (e) { log('Scheduler.exit: ' + e); }
            log(APP + ' switched on');
        }).then(null, function (err) {
            log('switching ' + APP + ' on failed: ' + err);
            if (!p.stock) toStock(p, 'switch-on failed');
        });
    }

    function onKeyDown(e) {
        var t = Date.now();
        var p = press;
        var fresh = !p || (t - p.at >= DOUBLE_MS && t - p.last > REPEAT_GAP_MS);
        if (fresh) {
            if (disabled || !fn('RpcSystemSwitchOnProcess')) return; /* stock Home */
            press = p = { at: t, last: t, downs: 1, up: false, stock: false, decided: false, settle: null };
            swallow(e);
            refreshKillSwitch();
            switchOn(p);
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

    try {
        w.addEventListener('keydown', onKey, true);
        w.addEventListener('keyup', onKey, true);
        refreshKillSwitch();
        log('loaded: Home opens ' + APP);
    } catch (e) { /* PHI keeps working without us */ }
}());
