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
    const calls = { on: [], off: [], exit: [], stock: [], fileCheck: [] };
    let clock = 1000;
    const listeners = {};
    const shim = { checkAndStartLauncher: (e) => calls.stock.push(e) };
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
    if (!opts.noSwitchOn) {
        win.RpcSystemSwitchOnProcess = (a) => {
            calls.on.push(a);
            if (opts.holdSwitchOn)
                return new Promise((resolve) => pendingOn.push(resolve));
            return opts.switchOnFails ? Promise.reject(new Error('no')) : Promise.resolve(opts.switchOnResult || 0);
        };
    }
    win.RpcSystemSwitchOffProcess = (a) => {
        calls.off.push(a);
        return Promise.resolve(0);
    };
    win.RpcSystemCheckFileExist = (a) => {
        calls.fileCheck.push(a);
        return Promise.resolve({ isFileExist: opts.killSwitch ? 1 : 0 });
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
        calls, listeners, fire, pendingOn,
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

(async () => {
    for (const t of [testListensInCapturePhase, testHomeSwitchesTheShellOn, testOtherKeysPassThrough,
        testHeldHomeIsOnePress, testDoubleHomeGivesTheStockLauncher,
        testDoubleTapWithoutKeyupGivesTheStockLauncher, testSlowSecondPressIsANewPress,
        testLateSwitchOnReplyDoesNotCloseTheStockLauncher, testKillSwitchLeavesHomeStock,
        testFailedSwitchOnFallsBackToStock, testWithoutTheRpcHomeIsStock]) {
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
