// Tests for titan-home.js, run with: node phi-hook/test-titan-home.js
// The hook is loaded into a fake PHI window: the RPC globals, Scheduler,
// Pages and the shim page are stand-ins that record what the hook calls.
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');

const SOURCE = fs.readFileSync(path.join(__dirname, 'titan-home.js'), 'utf8');
let failures = 0;
function check(cond, msg) {
    if (!cond) {
        failures++;
        console.error('FAIL ' + msg);
    }
}

function makePhi(opts) {
    opts = opts || {};
    const calls = { on: [], off: [], exit: [], stock: [], fileCheck: [], wakeup: [], subscribe: [], state: [] };
    let clock = 1000;
    const listeners = {};
    const shim = { checkAndStartLauncher: (e) => calls.stock.push(e), isStarted: opts.shimStarted !== false };
    const subs = {};
    const MARKER = '/tmp/titan-shell.launched-app';
    const world = {
        processStates: Object.assign({}, opts.processStates || {}),
        files: new Set(opts.files || []),
        sourceType: opts.sourceType,
    };
    const win = {
        VK_HOME: 'VK_HOME',
        Pages: { shim: 'base/shim' },
        Scheduler: {
            exit: (o) => calls.exit.push(o),
            getWindow: () => ({ getPageByPath: (p) => (p === 'base/shim' ? shim : null) }),
        },
        addEventListener: (type, fn, capture) => {
            (listeners[type] = listeners[type] || []).push({ fn, capture });
        },
        console: { log() {} },
    };
    const pendingOn = [];
    const pendingTou = [];
    const pendingKill = [];
    if (!opts.noSwitchOn) {
        win.RpcSystemSwitchOnProcess = (a) => {
            calls.on.push(a);
            if (opts.holdSwitchOn)
                return new Promise((resolve) => pendingOn.push(resolve));
            if (opts.switchOnFails) return Promise.reject(new Error('no'));
            const result = opts.switchOnResult || 0;
            if (opts.shellModel && result === 0 && a.params.name === 'demo1') {
                // the shell starts: deletes the marker, is in front, the TV UI behind
                world.files.delete(MARKER);
                world.processStates.demo1 = 3;
                world.processStates.idtv = 2;
            }
            return Promise.resolve(result);
        };
    }
    win.RpcSystemSwitchOffProcess = (a) => {
        calls.off.push(a);
        return Promise.resolve(0);
    };
    win.RpcSystemCheckFileExist = (a) => {
        calls.fileCheck.push(a);
        const file = a && a.params && a.params.filePath;
        if (file === '/mnt/browser/tou/accepted_tou') {
            if (opts.touPending) return new Promise(() => {});
            if (opts.touLate) return new Promise((resolve) => pendingTou.push(() => resolve({ isFileExist: 1 })));
            return Promise.resolve({ isFileExist: opts.tou === false ? 0 : 1 });
        }
        if (file !== '/mtd_rwarea/apdat/titan-shell/home-hook.disabled') return Promise.resolve({ isFileExist: world.files.has(file) ? 1 : 0 });
        if (opts.killPending) return new Promise(() => {});
        if (opts.killLate) return new Promise((resolve) => pendingKill.push(() => resolve({ isFileExist: opts.killSwitch ? 1 : 0 })));
        return Promise.resolve({ isFileExist: opts.killSwitch ? 1 : 0 });
    };
    // PHI's own launcher request; the result PHI's appsWakeupHandle reads.
    win.RpcAppsWakeup = (a) => {
        calls.wakeup.push(a);
        return Promise.resolve({ result: 0, original: true });
    };
    if (opts.virgin) win.IS_VIRGIN = true;
    if (opts.sourceType !== undefined) win.RpcSourceGet = () => Promise.resolve({ type: world.sourceType });
    if (opts.processState !== undefined || opts.processStates !== undefined) {
        win.RpcSystemGetProcessState = (a) => {
            calls.state.push(a);
            const name = a && a.params && a.params.name;
            const states = world.processStates;
            if (states[name] === 'reject') return Promise.reject(new Error('no answer'));
            if (states[name] === 'none') return Promise.resolve(undefined);
            return Promise.resolve({ state: name in states ? states[name] : opts.processState });
        };
    }
    win.RpcSubscribe = (map) => {
        calls.subscribe.push(Object.keys(map));
        for (const k of Object.keys(map)) (subs[k] = subs[k] || []).push(map[k]);
    };
    // Fake timers on the fake clock: advance() runs what falls due.
    let timers = [];
    let nextTimer = 1;
    const sandbox = {
        window: win,
        Date: { now: () => clock },
        Promise,
        setTimeout: (fn, ms) => {
            const id = nextTimer++;
            timers.push({ id, at: clock + (ms || 0), fn });
            return id;
        },
        clearTimeout: (id) => { timers = timers.filter((t) => t.id !== id); },
        console: win.console,
    };
    function runDue() {
        for (;;) {
            timers.sort((a, b) => a.at - b.at);
            if (!timers.length || timers[0].at > clock)
                return;
            const t = timers.shift();
            t.fn();
        }
    }
    vm.createContext(sandbox);
    vm.runInContext(SOURCE, sandbox);
    function fire(type, keyCode, repeat) {
        const e = {
            type, keyCode, repeat: !!repeat, swallowed: false,
            preventDefault() { this.swallowed = true; },
            stopImmediatePropagation() { this.swallowed = true; },
            stopPropagation() { this.swallowed = true; },
        };
        for (const l of listeners[type] || [])
            l.fn(e);
        return e;
    }
    return {
        calls, listeners, fire, pendingOn, pendingTou, pendingKill, shim, subs, win, world, MARKER,
        notify(method, data) { for (const fn of subs[method] || []) fn({ data: data || {} }); },
        async settleAll() { for (let i = 0; i < 6; i++) await new Promise((r) => setImmediate(r)); },
        advance(ms) { clock += ms; runDue(); },
        settle() { return new Promise((r) => setImmediate(r)); },
    };
}

async function testListensInCapturePhase() {
    const phi = makePhi();
    check((phi.listeners.keydown || []).some((l) => l.capture === true), 'keydown listener is not a capture listener');
    check((phi.listeners.keyup || []).some((l) => l.capture === true), 'keyup listener is not a capture listener');
}

async function testHomeSwitchesTheShellOn() {
    const phi = makePhi();
    await phi.settle();
    const down = phi.fire('keydown', 'VK_HOME');
    check(down.swallowed, 'Home keydown reached PHI');
    await phi.settle();
    check(phi.calls.on.length === 1 && phi.calls.on[0].params.name === 'demo1',
        'expected RpcSystemSwitchOnProcess({params:{name:"demo1"}}), got ' + JSON.stringify(phi.calls.on));
    check(phi.calls.exit.length === 1 && phi.calls.exit[0].type === 14 && phi.calls.exit[0].exitAlexa === true,
        'expected Scheduler.exit({type:14, exitAlexa:true}) like a stock app launch, got ' + JSON.stringify(phi.calls.exit));
    phi.advance(250);
    const up = phi.fire('keyup', 'VK_HOME');
    check(up.swallowed, 'the matching keyup reached PHI');
    check(phi.calls.stock.length === 0, 'stock Home ran');
}

async function testOtherKeysPassThrough() {
    const phi = makePhi();
    await phi.settle();
    for (const k of [37, 38, 13, 'VK_BACK', 'VK_RED']) {
        check(!phi.fire('keydown', k).swallowed, 'key ' + k + ' was swallowed');
        check(!phi.fire('keyup', k).swallowed, 'key ' + k + ' up was swallowed');
    }
    check(phi.calls.on.length === 0, 'a non-Home key switched the shell on');
}

async function testHeldHomeIsOnePress() {
    // A held key on the IR remote: the second keydown comes ~480 ms after the
    // first, then every ~105 ms, with no keyup and e.repeat unset (Cactarium's
    // measurements on this TV).
    const phi = makePhi();
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    phi.advance(480);
    check(phi.fire('keydown', 'VK_HOME', false).swallowed, 'the first repeat reached PHI');
    for (let i = 0; i < 6; i++) {
        phi.advance(105);
        check(phi.fire('keydown', 'VK_HOME', false).swallowed, 'a repeat reached PHI');
    }
    phi.advance(2000);
    await phi.settle();
    check(phi.calls.on.length === 1, 'held Home switched on ' + phi.calls.on.length + ' times');
    check(phi.calls.stock.length === 0, 'held Home ran the stock launcher');
}

async function testDoubleTapWithoutKeyupGivesTheStockLauncher() {
    // Home keyups are often not delivered: a double tap is two keydowns ~480 ms
    // apart and then nothing, where a hold keeps repeating.
    const phi = makePhi();
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    phi.advance(480);
    check(phi.fire('keydown', 'VK_HOME').swallowed, 'second tap reached PHI');
    check(phi.calls.stock.length === 0, 'decided before the repeat window passed');
    phi.advance(400);
    await phi.settle();
    check(phi.calls.stock.length === 1, 'double tap without keyup did not run the stock launcher');
    check(phi.calls.off.length === 1, 'double tap without keyup did not switch the shell off');
}

async function testSlowSecondPressIsANewPress() {
    const phi = makePhi();
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    phi.fire('keyup', 'VK_HOME');
    phi.advance(3000);
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    await phi.settle();
    check(phi.calls.on.length === 2 && phi.calls.stock.length === 0,
        'a press 3 s later should switch on again, not give stock: on=' + phi.calls.on.length +
        ' stock=' + phi.calls.stock.length);
}

async function testDoubleHomeGivesTheStockLauncher() {
    const phi = makePhi();
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    phi.advance(120);
    phi.fire('keyup', 'VK_HOME');
    phi.advance(200);
    const second = phi.fire('keydown', 'VK_HOME');
    await phi.settle();
    check(second.swallowed, 'second Home reached PHI unhandled');
    check(phi.calls.off.length === 1 && phi.calls.off[0].params.name === 'demo1',
        'double Home did not switch the shell off: ' + JSON.stringify(phi.calls.off));
    check(phi.calls.stock.length === 1, 'double Home did not run the stock launcher');
}

async function testLateSwitchOnReplyDoesNotCloseTheStockLauncher() {
    // The double press is decided before appmgr answers the first switch-on;
    // the late answer must not run Scheduler.exit over the stock launcher.
    const phi = makePhi({ holdSwitchOn: true });
    await phi.settle();
    phi.fire('keydown', 'VK_HOME');
    phi.advance(120);
    phi.fire('keyup', 'VK_HOME');
    phi.advance(200);
    phi.fire('keydown', 'VK_HOME');
    check(phi.calls.stock.length === 1, 'double press did not run the stock launcher');
    await phi.settle(); /* the switch-on request goes out from a microtask */
    check(phi.pendingOn.length === 1, 'expected one switch-on request waiting, got ' + phi.pendingOn.length);
    phi.pendingOn.forEach((resolve) => resolve(0));
    await phi.settle();
    await phi.settle();
    check(phi.calls.exit.length === 0, 'a late switch-on reply ran Scheduler.exit over the stock launcher');
}

async function testKillSwitchLeavesHomeStock() {
    const phi = makePhi({ killSwitch: true });
    await phi.settle();
    check(phi.calls.fileCheck.length >= 1 && /home-hook\.disabled$/.test(phi.calls.fileCheck[0].params.filePath),
        'kill-switch file not checked: ' + JSON.stringify(phi.calls.fileCheck));
    const down = phi.fire('keydown', 'VK_HOME');
    check(!down.swallowed, 'Home swallowed with the kill switch on');
    await phi.settle();
    check(phi.calls.on.length === 0, 'shell switched on with the kill switch on');
}

async function testFailedSwitchOnFallsBackToStock() {
    for (const opts of [{ switchOnFails: true }, { switchOnResult: -1 }, { switchOnResult: { result: 3 } }]) {
        const phi = makePhi(opts);
        await phi.settle();
        phi.fire('keydown', 'VK_HOME');
        await phi.settle();
        await phi.settle();
        check(phi.calls.stock.length === 1, 'no stock fallback for ' + JSON.stringify(opts));
        check(phi.calls.exit.length === 0, 'Scheduler.exit after a failed switch-on ' + JSON.stringify(opts));
    }
}

async function testWithoutTheRpcHomeIsStock() {
    const phi = makePhi({ noSwitchOn: true });
    await phi.settle();
    check(!phi.fire('keydown', 'VK_HOME').swallowed, 'Home swallowed with no RpcSystemSwitchOnProcess');
}

const HOME_REQUEST = { params: { appId: '', appName: 'saphilauncher', option: 1, appType: 0, appRated: false, url: '' } };
function request(name) {
    return { params: { appId: '', appName: name, option: 1, appType: 0, appRated: false, url: '' } };
}

async function testPhiHomeRequestOpensTheShell() {
    for (const name of ['saphilauncher', 'homelauncher']) {
        const phi = makePhi();
        await phi.settleAll();
        const reply = await phi.win.RpcAppsWakeup(request(name));
        await phi.settleAll();
        check(phi.calls.wakeup.length === 0, name + ' request reached the stock launcher: ' + JSON.stringify(phi.calls.wakeup));
        check(phi.calls.on.length === 1 && phi.calls.on[0].params.name === 'demo1', name + ' request did not switch the shell on');
        check(phi.calls.exit.length === 1, name + ' request did not close PHI pages');
        check(reply && reply.result === 0, name + ' request should answer {result: 0} for PHI\'s appsWakeupHandle, got ' + JSON.stringify(reply));
    }
}

async function testOtherAppRequestsPassThrough() {
    const phi = makePhi();
    await phi.settleAll();
    for (const name of ['Netflix', 'Preloadlauncher', 'searchonlauncher', 'YouTube']) {
        const args = request(name);
        const reply = await phi.win.RpcAppsWakeup(args);
        check(phi.calls.wakeup.length && phi.calls.wakeup[phi.calls.wakeup.length - 1] === args, name + ' request was not passed on unchanged');
        check(reply && reply.original === true, name + ' did not get the original reply');
    }
    check(phi.calls.on.length === 0, 'an app request switched the shell on');
}

async function testUnacceptedTermsKeepTheStockHome() {
    // Without accepted terms the native side answers the launcher request with
    // result 1 and PHI shows the terms: that flow must stay.
    const phi = makePhi({ tou: false });
    await phi.settleAll();
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    check(phi.calls.wakeup.length === 1, 'home request with unaccepted terms was diverted');
    check(!phi.fire('keydown', 'VK_HOME').swallowed, 'Home was swallowed with unaccepted terms');
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on with unaccepted terms');
}

async function testUnknownTermsKeepTheStockHome() {
    const phi = makePhi({ touPending: true });
    await phi.settleAll();
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    check(phi.calls.wakeup.length === 1 && phi.calls.on.length === 0, 'home request diverted before the terms check answered');
}

async function testTermsAcceptedByPhiCount() {
    // PHI sets window.touFile = 1 once it has seen the accepted-terms file.
    const phi = makePhi({ touPending: true });
    await phi.settleAll();
    phi.win.touFile = 1;
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    await phi.settleAll();
    check(phi.calls.wakeup.length === 0 && phi.calls.on.length === 1, 'window.touFile = 1 did not count as accepted terms');
}

async function testFirstRunKeepsTheStockHome() {
    const phi = makePhi({ virgin: true });
    await phi.settleAll();
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    check(phi.calls.wakeup.length === 1, 'home request during first-run setup was diverted');
    check(!phi.fire('keydown', 'VK_HOME').swallowed, 'Home was swallowed during first-run setup');
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on during first-run setup');
}

async function testKillSwitchKeepsPhiRequestsStock() {
    const phi = makePhi({ killSwitch: true });
    await phi.settleAll();
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    check(phi.calls.wakeup.length === 1 && phi.calls.on.length === 0, 'home request diverted with the kill switch on');
}

async function testAfterDoubleHomePhiRequestsStayStock() {
    const phi = makePhi();
    await phi.settleAll();
    phi.fire('keydown', 'VK_HOME');
    phi.advance(120);
    phi.fire('keyup', 'VK_HOME');
    phi.advance(200);
    phi.fire('keydown', 'VK_HOME');
    await phi.settleAll();
    check(phi.calls.stock.length === 1, 'double Home did not run the stock launcher');
    // The stock launcher's own request, and later ones, go to the stock home.
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    check(phi.calls.wakeup.length === 1, 'home request after double Home was diverted');
    // A later single Home ends stock mode.
    phi.advance(3000);
    phi.fire('keydown', 'VK_HOME');
    await phi.settleAll();
    check(phi.calls.on.length === 2, 'single Home after stock mode did not switch the shell on');
    await phi.win.RpcAppsWakeup(HOME_REQUEST);
    await phi.settleAll();
    check(phi.calls.wakeup.length === 1 && phi.calls.on.length === 3, 'home request after leaving stock mode was not diverted');
}

async function testFailedSwitchOnForPhiRequestRunsTheOriginal() {
    const phi = makePhi({ switchOnFails: true });
    await phi.settleAll();
    const reply = await phi.win.RpcAppsWakeup(HOME_REQUEST);
    await phi.settleAll();
    check(phi.calls.wakeup.length === 1 && phi.calls.wakeup[0] === HOME_REQUEST, 'failed switch-on did not send PHI\'s own request');
    check(reply && reply.original === true, 'PHI did not get the stock reply after a failed switch-on');
    check(phi.calls.exit.length === 0, 'PHI pages closed after a failed switch-on');
}

async function testPowerOnWithHomeSourceOpensTheShell() {
    const phi = makePhi({ shimStarted: false, sourceType: 9 });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on before PHI had started');
    phi.shim.isStarted = true;
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1 && phi.calls.on[0].params.name === 'demo1', 'power-on with the home source did not open the shell');
    check(phi.calls.exit.length === 1, 'power-on did not close PHI pages');
    phi.advance(60000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on switched the shell on more than once');
}

async function testPowerOnWithInternetSourceOpensTheShell() {
    const phi = makePhi({ sourceType: 14 });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on with the internet source did not open the shell');
}

async function testPowerOnWithTvSourceStaysOnTv() {
    for (const type of [6, 2, 5]) {
        const phi = makePhi({ sourceType: type });
        phi.advance(1000);
        await phi.settleAll();
        phi.advance(10000);
        await phi.settleAll();
        check(phi.calls.on.length === 0, 'power-on with source ' + type + ' opened the shell');
    }
}

async function testPowerOnDuringFirstRunDoesNothing() {
    for (const opts of [{ virgin: true, sourceType: 9 }, { shimStarted: false, sourceType: 9 }, { tou: false, sourceType: 9 }, { killSwitch: true, sourceType: 9 }]) {
        const phi = makePhi(opts);
        for (let i = 0; i < 200; i++) phi.advance(1000);
        await phi.settleAll();
        check(phi.calls.on.length === 0, 'power-on opened the shell with ' + JSON.stringify(opts));
    }
}

async function testPageRestartDoesNotCoverAnApp() {
    const MARKER = '/tmp/titan-shell.launched-app';
    const phi = makePhi({ sourceType: 14, shellModel: true, files: [MARKER], processStates: { demo1: 0, idtv: 2, netflix: 3 } });
    await phi.settleAll();
    for (let i = 0; i < 10; i++) { phi.advance(1000); await phi.settleAll(); }
    check(phi.calls.on.length === 0, 'a restarted page put the shell over a running app');
    phi.world.processStates.idtv = 3; // the app is left
    for (let i = 0; i < 6; i++) { phi.advance(1000); await phi.settleAll(); }
    check(phi.calls.on.length === 1, 'the shell did not come back after the app: ' + phi.calls.on.length);
}

async function testPageRestartThenAppLeftAtOnce() {
    for (const lost of [0, 1]) {
        const phi = makePhi({ sourceType: 14, shellModel: true, files: ['/tmp/titan-shell.launched-app'], processStates: { demo1: 0, idtv: lost ? 'none' : 2 } });
        await phi.settleAll();
        phi.advance(1000); await phi.settleAll(); // the page has looked: an app is in front, or no answer
        check(phi.calls.on.length === 0, 'the shell covered the app');
        phi.world.processStates.idtv = 3; // left before the app watch looks
        for (let i = 0; i < 10; i++) { phi.advance(1000); await phi.settleAll(); }
        check(phi.calls.on.length === 1, 'app left right after a page restart (' + lost + '): the shell came back ' + phi.calls.on.length + ' times');
    }
}

async function testPageRestartAfterTheAppOpensTheShell() {
    const phi = makePhi({ sourceType: 9, shellModel: true, files: ['/tmp/titan-shell.launched-app'], processStates: { demo1: 0, idtv: 3 } });
    await phi.settleAll();
    for (let i = 0; i < 3; i++) { phi.advance(1000); await phi.settleAll(); }
    check(phi.calls.on.length === 1, 'a left-over marker kept the shell away with the TV UI in front');
}

async function testWakeFromStandbyOpensTheShell() {
    const phi = makePhi({ sourceType: 9 });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on did not open the shell');
    check(phi.calls.subscribe.some((keys) => keys.length === 1 && keys[0] === 'setup.system.fastboot.remind.UI'),
        'the hook did not subscribe to the wake notification on its own: ' + JSON.stringify(phi.calls.subscribe));
    // Double Home before standby: stock mode.
    phi.advance(3000);
    phi.fire('keydown', 'VK_HOME');
    phi.advance(120);
    phi.fire('keyup', 'VK_HOME');
    phi.advance(200);
    phi.fire('keydown', 'VK_HOME');
    await phi.settleAll();
    const before = phi.calls.on.length;
    phi.notify('setup.system.fastboot.remind.UI', { bFactoryResetStarted: false });
    await phi.settleAll();
    check(phi.calls.on.length === before, 'wake opened the shell before PHI settled');
    phi.advance(3000);
    await phi.settleAll();
    check(phi.calls.on.length === before + 1, 'wake from standby did not open the shell');
}

async function testWatchdogFallsBackWhenTheShellDies() {
    // The shell is gone and the TV's own UI (idtv) is back in front: nothing
    // else took the screen.
    for (const state of [0, 4, null]) {
        const phi = makePhi({ processStates: { demo1: state, idtv: 3 }, sourceType: 14, shimStarted: false });
        await phi.settleAll();
        phi.fire('keydown', 'VK_HOME');
        await phi.settleAll();
        check(phi.calls.on.length === 1, 'Home did not switch on');
        phi.advance(9000);
        await phi.settleAll();
        check(phi.calls.stock.length === 0, 'watchdog fired early');
        phi.advance(1000);
        await phi.settleAll();
        check(phi.calls.state.length >= 1 && phi.calls.state[0].params.name === 'demo1', 'watchdog did not ask for demo1\'s state');
        check(phi.calls.stock.length === 1, 'no stock home after the shell was found in state ' + state);
        check(phi.calls.off.length === 1, 'the dead shell was not switched off for state ' + state);
    }
}

async function testWatchdogQuietWhileTheShellRuns() {
    for (const state of [1, 2, 3]) {
        const phi = makePhi({ processState: state });
        await phi.settleAll();
        phi.fire('keydown', 'VK_HOME');
        await phi.settleAll();
        phi.advance(10000);
        await phi.settleAll();
        phi.advance(60000);
        await phi.settleAll();
        check(phi.calls.stock.length === 0, 'watchdog went to stock with the shell in state ' + state);
    }
}

async function testPowerOnWaitsForTheTermsAnswer() {
    // PHI can report itself started before the terms check has answered.
    const phi = makePhi({ sourceType: 9, touLate: true });
    await phi.settleAll(); /* the kill switch has answered; only the terms are pending */
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on before the terms were known');
    phi.pendingTou.forEach((release) => release());
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on gave up instead of waiting for the terms answer');
}

async function testPowerOnWaitsForTheKillSwitchAnswer() {
    const phi = makePhi({ sourceType: 9, killLate: true, killSwitch: true });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on before the kill switch was known');
    phi.pendingKill.forEach((release) => release());
    await phi.settleAll();
    for (let i = 0; i < 5; i++) { phi.advance(1000); await phi.settleAll(); }
    check(phi.calls.on.length === 0, 'shell switched on at power-on with the kill switch on');
}

async function testPowerOnKeepsTheSourceType() {
    for (const type of [9, 14]) {
        const phi = makePhi({ sourceType: type });
        await phi.settleAll();
        phi.advance(1000);
        await phi.settleAll();
        check(phi.calls.exit.length === 1 && phi.calls.exit[0].type === type,
            'power-on on source ' + type + ' should close PHI pages with that type, got ' + JSON.stringify(phi.calls.exit));
    }
}

async function testPowerOnStaysStockWhenTheKillSwitchNeverAnswers() {
    const phi = makePhi({ sourceType: 9, killPending: true });
    await phi.settleAll();
    for (let i = 0; i < 60; i++) { phi.advance(1000); await phi.settleAll(); }
    check(phi.calls.on.length === 0, 'shell switched on at power-on although the kill switch never answered');
}

async function testPowerOnOpensTheShellWhenTheKillSwitchAnswersOffLate() {
    const phi = makePhi({ sourceType: 9, killLate: true, killSwitch: false });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 0, 'shell switched on before the kill switch was known');
    phi.pendingKill.forEach((release) => release());
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on gave up instead of waiting for the kill-switch answer');
}

async function testWatchdogLeavesAnAppStartedFromTheShell() {
    // titan-render quits on BACKGROUND, so an app started from the shell within
    // the watchdog window leaves demo1 in state 0 with idtv still behind.
    for (const idtv of [2, 1, 'reject', null, 'none']) {
        const phi = makePhi({ processStates: { demo1: 0, idtv } });
        await phi.settleAll();
        phi.fire('keydown', 'VK_HOME');
        await phi.settleAll();
        phi.advance(10000);
        await phi.settleAll();
        check(phi.calls.stock.length === 0, 'watchdog ran the stock home over an app (idtv state ' + idtv + ')');
        check(phi.calls.off.length === 0, 'watchdog switched off with idtv state ' + idtv);
        check(phi.calls.state.some((a) => a.params.name === 'idtv'), 'watchdog did not ask whether the TV UI is in front');
    }
}

// ---- back from an app the shell started ----
function launchFromShell(phi) {
    // the shell writes the marker, switches the app on, appmgr kills the shell
    phi.world.files.add(phi.MARKER);
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 2;
}
async function homeAtPowerOn() {
    // as on the TV now: the shell is the home from power-on
    const phi = makePhi({ sourceType: 9, shellModel: true, processStates: { demo1: 3, idtv: 2 } });
    await phi.settleAll();
    phi.advance(1000);
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'power-on did not open the shell');
    return phi;
}
async function poll(phi, n) { for (let i = 0; i < n; i++) { phi.advance(2000); await phi.settleAll(); } }

async function testBackFromAnAppStartedFromTheShell() {
    const phi = await homeAtPowerOn();
    launchFromShell(phi);
    await poll(phi, 5);
    check(phi.calls.on.length === 1, 'shell switched on while the app was in front');
    phi.world.processStates.idtv = 3; /* the app exits; the TV shows its stock home */
    await poll(phi, 2);
    check(phi.calls.on.length === 2 && phi.calls.on[1].params.name === 'demo1', 'leaving the app did not bring the shell back');
    check(phi.calls.stock.length === 0, 'stock home ran on the way back from the app');
    await poll(phi, 10);
    check(phi.calls.on.length === 2, 'the shell was switched on again after it came back');
}

async function testNoReturnWithoutAnAppInFront() {
    // a marker left by a shell that died before the app started
    const phi = await homeAtPowerOn();
    phi.world.files.add(phi.MARKER);
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    await poll(phi, 40);
    check(phi.calls.on.length === 1, 'shell switched on from a marker no app ever followed');
}

async function testStaleMarkerExpires() {
    // the marker stays but no app takes the front within a minute; a later
    // app, without a new marker, must not bring the shell back
    const phi = await homeAtPowerOn();
    phi.world.files.add(phi.MARKER); /* the shell is still up */
    await poll(phi, 35);
    phi.world.processStates.demo1 = 0; /* much later an app comes to the front */
    await poll(phi, 3);
    phi.world.processStates.idtv = 3;
    await poll(phi, 3);
    check(phi.calls.on.length === 1, 'an expired marker brought the shell back');
}

async function testNoReturnOverAnotherSource() {
    const phi = await homeAtPowerOn();
    launchFromShell(phi);
    await poll(phi, 3);
    phi.world.sourceType = 3; /* the user picked HDMI from inside the app */
    phi.world.processStates.idtv = 3;
    await poll(phi, 5);
    check(phi.calls.on.length === 1, 'shell switched on over the HDMI source');
}

async function testDoubleHomeEndsTheAppWatch() {
    const phi = await homeAtPowerOn();
    launchFromShell(phi);
    await poll(phi, 3);
    phi.advance(3000);
    phi.fire('keydown', 'VK_HOME');
    phi.advance(120);
    phi.fire('keyup', 'VK_HOME');
    phi.advance(200);
    phi.fire('keydown', 'VK_HOME');
    await phi.settleAll();
    check(phi.calls.stock.length === 1, 'double Home did not give the stock home');
    const before = phi.calls.on.length;
    phi.world.files.add(phi.MARKER); /* the shell was started and killed again by appmgr */
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    await poll(phi, 5);
    check(phi.calls.on.length === before, 'the app watch overrode the user\'s double Home');
}

async function testHomeDuringTheAppWins() {
    const phi = await homeAtPowerOn();
    launchFromShell(phi);
    await poll(phi, 3);
    phi.advance(3000);
    phi.fire('keydown', 'VK_HOME'); /* the user goes home from inside the app */
    await phi.settleAll();
    check(phi.calls.on.length === 2, 'Home inside the app did not open the shell');
    await poll(phi, 10);
    check(phi.calls.on.length === 2, 'the app watch switched the shell on a third time');
}

async function testWatchdogLeavesAMarkedLaunch() {
    // an app started and closed again within the watchdog's 10 s
    const phi = await homeAtPowerOn();
    launchFromShell(phi);
    phi.advance(2000);
    await phi.settleAll();
    phi.world.processStates.idtv = 3;
    phi.advance(8000);
    await phi.settleAll();
    check(phi.calls.stock.length === 0, 'watchdog ran the stock home after a marked app launch');
}

async function testPollingStopsWhenTheShellIsLeft() {
    // EXIT: the shell leaves without a marker and the TV UI comes to the front
    const phi = await homeAtPowerOn();
    await poll(phi, 6); /* past the watchdog, which saw the shell running */
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    await poll(phi, 3);
    const n = phi.calls.fileCheck.length + phi.calls.state.length;
    await poll(phi, 20);
    check(phi.calls.fileCheck.length + phi.calls.state.length === n, 'the hook kept polling after the shell was left');
    check(phi.calls.on.length === 1, 'the shell came back after EXIT');
    check(phi.calls.stock.length === 0, 'EXIT after the watchdog window ran the stock home');
}

// ---- the watchdog and PHI's own features ----
async function homeThenWithin10s(phi) {
    // Home opens the shell; then, before the watchdog's 10 s, something ends it
    await phi.settleAll();
    phi.fire('keydown', 'VK_HOME');
    await phi.settleAll();
    check(phi.calls.on.length === 1, 'Home did not open the shell');
    phi.advance(3000);
    await phi.settleAll();
}
function globalKey(phi, name) { phi.notify('realrc.key.press', { data: { KeyCode: name, blockKeyOnLocalUI: '' } }); }

async function testWatchdogLeavesTheGuide() {
    // TV Guide: PHI shows the guide over live TV (source 26) and the shell is ended
    const phi = makePhi({ processStates: { demo1: 3, idtv: 2 }, sourceType: 14, shimStarted: false });
    await homeThenWithin10s(phi);
    globalKey(phi, 'VK_GUIDE');
    phi.world.sourceType = 26;
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    phi.advance(8000);
    await phi.settleAll();
    check(phi.calls.stock.length === 0, 'watchdog closed the TV Guide with the stock home');
}

async function testWatchdogLeavesANonHomeSource() {
    // without any key report: the source alone (live TV, HDMI) stands the watchdog down
    for (const type of [26, 6, 3]) {
        const phi = makePhi({ processStates: { demo1: 3, idtv: 2 }, sourceType: 14, shimStarted: false });
        await homeThenWithin10s(phi);
        phi.world.sourceType = type;
        phi.world.processStates.demo1 = 0;
        phi.world.processStates.idtv = 3;
        phi.advance(8000);
        await phi.settleAll();
        check(phi.calls.stock.length === 0, 'watchdog ran the stock home over source ' + type);
    }
}

async function testWatchdogLeavesSourceToHdmi() {
    const phi = makePhi({ processStates: { demo1: 3, idtv: 2 }, sourceType: 14, shimStarted: false });
    await homeThenWithin10s(phi);
    globalKey(phi, 'VK_SOURCES');
    phi.world.sourceType = 2;
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    phi.advance(8000);
    await phi.settleAll();
    check(phi.calls.stock.length === 0, 'watchdog ran the stock home after Source to HDMI');
}

async function testWatchdogLeavesAnAppButton() {
    // an app button whose app runs inside the TV UI: idtv stays in front, the source stays home
    const phi = makePhi({ processStates: { demo1: 3, idtv: 2 }, sourceType: 14, shimStarted: false });
    await homeThenWithin10s(phi);
    globalKey(phi, 'VK_NETFLIX');
    phi.world.processStates.demo1 = 0;
    phi.world.processStates.idtv = 3;
    phi.advance(8000);
    await phi.settleAll();
    check(phi.calls.stock.length === 0, 'watchdog ran the stock home after an app button');
}

async function testVolumeDoesNotStandTheWatchdogDown() {
    for (const name of ['VK_VOLUME_UP', 'VK_VOLUME_DOWN', 'VK_MUTE', 'VK_HOME']) {
        const phi = makePhi({ processStates: { demo1: 3, idtv: 2 }, sourceType: 14, shimStarted: false });
        await homeThenWithin10s(phi);
        globalKey(phi, name);
        phi.world.processStates.demo1 = 0; /* the shell died */
        phi.world.processStates.idtv = 3;
        phi.advance(8000);
        await phi.settleAll();
        check(phi.calls.stock.length === 1, name + ' stood the watchdog down for a dead shell');
    }
}

(async () => {
    for (const t of [testListensInCapturePhase, testHomeSwitchesTheShellOn, testOtherKeysPassThrough,
        testHeldHomeIsOnePress, testDoubleHomeGivesTheStockLauncher,
        testDoubleTapWithoutKeyupGivesTheStockLauncher, testSlowSecondPressIsANewPress,
        testLateSwitchOnReplyDoesNotCloseTheStockLauncher, testKillSwitchLeavesHomeStock,
        testFailedSwitchOnFallsBackToStock, testWithoutTheRpcHomeIsStock,
        testPhiHomeRequestOpensTheShell, testOtherAppRequestsPassThrough, testUnacceptedTermsKeepTheStockHome,
        testUnknownTermsKeepTheStockHome, testTermsAcceptedByPhiCount, testFirstRunKeepsTheStockHome,
        testKillSwitchKeepsPhiRequestsStock, testAfterDoubleHomePhiRequestsStayStock,
        testFailedSwitchOnForPhiRequestRunsTheOriginal, testPowerOnWithHomeSourceOpensTheShell,
        testPowerOnWithInternetSourceOpensTheShell, testPowerOnWithTvSourceStaysOnTv,
        testPowerOnDuringFirstRunDoesNothing, testPageRestartDoesNotCoverAnApp, testPageRestartAfterTheAppOpensTheShell, testPageRestartThenAppLeftAtOnce, testWakeFromStandbyOpensTheShell,
        testWatchdogFallsBackWhenTheShellDies, testWatchdogQuietWhileTheShellRuns,
        testPowerOnWaitsForTheTermsAnswer, testPowerOnWaitsForTheKillSwitchAnswer, testPowerOnKeepsTheSourceType,
        testPowerOnStaysStockWhenTheKillSwitchNeverAnswers, testPowerOnOpensTheShellWhenTheKillSwitchAnswersOffLate,
        testWatchdogLeavesAnAppStartedFromTheShell,
        testBackFromAnAppStartedFromTheShell, testNoReturnWithoutAnAppInFront, testStaleMarkerExpires,
        testNoReturnOverAnotherSource, testDoubleHomeEndsTheAppWatch, testHomeDuringTheAppWins,
        testWatchdogLeavesAMarkedLaunch, testPollingStopsWhenTheShellIsLeft,
        testWatchdogLeavesTheGuide, testWatchdogLeavesANonHomeSource, testWatchdogLeavesSourceToHdmi,
        testWatchdogLeavesAnAppButton, testVolumeDoesNotStandTheWatchdogDown]) {
        try {
            await t();
        } catch (e) {
            failures++;
            console.error('FAIL ' + t.name + ' threw: ' + (e && e.stack || e));
        }
    }
    if (failures) {
        console.error(failures + ' check(s) failed');
        process.exit(1);
    }
    console.log('all PHI hook tests passed');
})();
