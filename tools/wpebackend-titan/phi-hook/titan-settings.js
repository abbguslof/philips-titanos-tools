/* TV settings for the titan shell's home page. Runs in the TV's own UI page, next to titan-home.js.
 *
 * titan-render listens on 127.0.0.1 while the shell is in front. This script keeps one request open
 * there, gets a command ("<id> <expires, ms> <name> <value>"), calls the function the TV's own settings
 * page uses for it, reads the values back and sends them with the next request. Only the settings below
 * can be read or set. The token in titan-token.js (made on the TV, next to this file) must match. */
(function () {
    'use strict';
    var w = window;
    if (w.__titanSettings) return;
    w.__titanSettings = true;

    var URL = 'http://127.0.0.1:28471/next';
    var IDLE_MS = 3000;   /* nobody listening: the shell is not in front */
    var RPC_MS = 2500;    /* the TV's own calls answer in some 10 ms, or never */
    var HOLD_MS = 25000;  /* the shell answers within 20 s */
    var token = '', next = '', recent = [];

    function call(name, params) {
        return new Promise(function (resolve, reject) {
            setTimeout(function () { reject(new Error('timeout')); }, RPC_MS);
            if (typeof w[name] !== 'function') { reject(new Error('missing')); return; }
            Promise.resolve(params ? w[name]({ params: params }) : w[name]()).then(resolve, reject);
        });
    }
    function range(rpc, key, max) {
        return function (v) {
            var p = {};
            if (v < 0 || v > max) return Promise.reject(new Error('range'));
            p[key] = v;
            return call(rpc, p);
        };
    }
    function pictureRoot() {
        return call('RpcPictureGroupPictureRootGet').then(function (r) { return r.groupPictureRootData; });
    }
    var SET = {
        picture_style: function (v, late) { /* the list depends on what is playing (SDR, HDR...) */
            return pictureRoot().then(function (root) {
                if (!root.modeScheme.some(function (m) { return m.id === v; })) throw new Error('range');
                if (late()) throw new Error('expired');
                return call('RpcPictureStyleSet', { mode: v });
            });
        },
        contrast: range('RpcPictureConstrastSet', 'constrast', 100), /* the TV's spelling */
        brightness: range('RpcPictureBrightnessSet', 'brightness', 100),
        colour: range('RpcPictureColourSet', 'colour', 100),
        sharpness: range('RpcPictureSharpnessSet', 'sharpness', 10),
        light_sensor: range('RpcPictureLightSensorSet', 'sensor', 1),
        sound_style: range('RpcSoundStyleSet', 'style', 6),
        clear_dialogue: range('RpcSoundClearDialogueSet', 'switch', 1),
        dolby_atmos: range('RpcSoundDolbyAtmosSet', 'mode', 1),
        ai_equalizer: range('RpcSoundAiequalzerSet', 'switch', 1),
        ambilight: function (v, late) {
            if (v < 0 || v > 6) return Promise.reject(new Error('range'));
            return call('RpcSetupAmbilightGetConfig').then(function (c) {
                if (late()) throw new Error('expired');
                return call('RpcSetupAmbilightStyleSet', { style: v, mode: v === 6 ? Number(c.ambilightStyleFollowAudio) || 0 : v });
            });
        },
        ambilight_brightness: range('RpcAmbilightBrightnessSet', 'brightness', 10),
        sleep_timer: function (v) { /* minutes; the choices in the TV's own menu */
            if ([0, 10, 20, 30, 40, 50, 60, 90, 120, 150, 180].indexOf(v) < 0) return Promise.reject(new Error('range'));
            return call('RpcTimeSleepTimeSet', { sleepTime: v });
        }
    };

    /* Everything as "name=value;...". A group that does not answer is left out. */
    function read() {
        var out = [];
        function put(name, value) { if (typeof value === 'number' && isFinite(value)) out.push(name + '=' + value); }
        function words(s) { return String(s).replace(/[^A-Za-z0-9_ +-]/g, ''); }
        function group(p, fn) { return p.then(fn).then(null, function () {}); }
        return Promise.all([
            group(pictureRoot(), function (r) {
                put('picture_style', r.currentMode.id);
                out.push('picture_styles=' + r.modeScheme.map(function (m) { return Number(m.id) + ':' + words(m.name); }).join('|'));
            }),
            group(call('RpcPictureGroupContrastGet'), function (r) {
                put('contrast', r.groupContrastData.backlightContrast);
                put('brightness', r.groupContrastData.blackLevel);
                put('light_sensor', r.groupContrastData.lightSensor);
            }),
            group(call('RpcPictureGroupColorGet'), function (r) { put('colour', r.groupColorData.saturation); }),
            group(call('RpcPictureGroupSharpnessGet'), function (r) { put('sharpness', r.groupSharpnessData.sharpness); }),
            group(call('RpcSoundRetrieve'), function (r) {
                put('sound_style', r.style);
                put('clear_dialogue', r.clearDialogue);
                put('dolby_atmos', r.dolbyAtmos);
                put('ai_equalizer', r.AIEQSwitch);
                out.push('sound_styles=' + r.modeScheme.map(function (m) { return Number(m.id) + ':' + words(m.mode); }).join('|'));
            }),
            group(call('RpcSetupAmbilightGetConfig'), function (r) {
                put('ambilight', r.ambilightStyle);
                put('ambilight_brightness', r.Advanced.ambilightBrightness);
            }),
            group(call('RpcGeneralSrttingConfigRetrieve'), function (r) { put('sleep_timer', r.sleepTimer); }) /* the TV's spelling */
        ]).then(function () { return out.join(';'); });
    }

    function failed(res) {
        var code = typeof res === 'number' ? res : res && typeof res.result === 'number' ? res.result : 0;
        return code !== 0;
    }

    /* Resolves the answer line. "unknown": the TV did not say whether the change was made. */
    function run(text) {
        var m = /^(\d+) (\d+) ([a-z_]+) (\d+)$/.exec(text);
        if (!m) return Promise.resolve('');
        var id = m[1], name = m[3], value = Number(m[4]);
        if (recent.indexOf(id + ' ' + m[2]) >= 0) return Promise.resolve('');
        recent = recent.concat(id + ' ' + m[2]).slice(-20);
        function late() { return Date.now() > Number(m[2]); }
        if (late()) return Promise.resolve(id + ' expired ');
        var done = name === 'get' ? Promise.resolve('ok')
            : !Object.prototype.hasOwnProperty.call(SET, name) ? Promise.resolve('refused')
            : SET[name](value, late).then(function (res) { return failed(res) ? 'failed' : 'ok'; }, function (e) {
                return e && e.message === 'timeout' ? 'unknown' : e && e.message === 'expired' ? 'expired' : e && (e.message === 'range' || e.message === 'missing') ? 'refused' : 'failed';
            });
        return done.then(function (status) {
            return read().then(function (values) { return id + ' ' + (name === 'get' && !values ? 'failed' : status) + ' ' + values; });
        });
    }

    function poll() {
        var x = new XMLHttpRequest(), over = false;
        function again(ms) { if (!over) { over = true; setTimeout(poll, ms); } }
        x.open('POST', URL);
        x.timeout = HOLD_MS;
        x.setRequestHeader('X-Titan-Token', token);
        x.onload = function () {
            if (x.status !== 200) { again(IDLE_MS); return; }
            next = '';
            run(x.responseText).then(function (answer) { next = answer; over = true; poll(); }, function () { again(IDLE_MS); }); /* no timer here: a hidden page's timers may run late */
        };
        x.onerror = x.ontimeout = x.onabort = function () { next = ''; again(IDLE_MS); };
        x.send(next);
    }

    var s = document.createElement('script');
    s.src = 'titan-token.js';
    s.onload = function () {
        token = String(w.__titanToken || '');
        delete w.__titanToken;
        if (/^[0-9a-f]{64}$/.test(token)) poll();
    };
    document.head.appendChild(s);
}());
