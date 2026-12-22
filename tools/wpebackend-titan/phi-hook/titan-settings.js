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
        ambilight: function (v, late) {
            if (v < 0 || v > 6) return Promise.reject(new Error('range'));
            return call('RpcSetupAmbilightGetConfig').then(function (c) {
                if (late()) throw new Error('expired');
                /* one call shows the style, the other saves it: without the second it is lost, and not read back */
                return call('RpcSetupAmbilightStyleSet', { style: v, mode: v === 6 ? Number(c.ambilightStyleFollowAudio) || 0 : v })
                    .then(function (res) { return failed(res) ? res : call('RpcSetupAmbilightFollowStyleSetConfig', { mode: v }); });
            });
        },
        ambilight_brightness: function (v, late) { /* the TV keeps one for each style */
            if (v < 0 || v > 10) return Promise.reject(new Error('range'));
            return call('RpcSetupAmbilightGetConfig').then(function (c) {
                if (late()) throw new Error('expired');
                return call('RpcAmbilightBrightnessSet', { brightness: v })
                    .then(function (res) { return failed(res) ? res : call('RpcSetupAmbilightPersonalBrightnessSet', { index: c.ambilightStyle, bri: v }); });
            });
        }
    };
    /* The settings that are one call with one number. Each row: name, function, parameter, choices
     * ([first, last] or a list), the group it is read from, how. A negative value travels as value + shift. */
    var CON = 'RpcPictureGroupContrastGet', COL = 'RpcPictureGroupColorGet', SHA = 'RpcPictureGroupSharpnessGet',
        MOT = 'RpcPictureGroupMotionGet', CLE = 'RpcPictureGroupPictureCleanGet', ROOT = 'RpcPictureGroupPictureRootGet',
        SND = 'RpcSoundRetrieve', GEN = 'RpcGeneralSrttingConfigRetrieve', EAA = 'RpcGetEAAInfo'; /* the TV's spelling */
    var ON = [0, 1];
    function path(p) { return function (r) { return p.split('.').reduce(function (o, k) { return o[k]; }, r); }; }
    var TABLE = [
        ['contrast', 'RpcPictureConstrastSet', 'constrast', [0, 100], CON, 'groupContrastData.backlightContrast'], /* the TV's spelling */
        ['brightness', 'RpcPictureBrightnessSet', 'brightness', [0, 100], CON, 'groupContrastData.blackLevel'],
        ['video_contrast', 'RpcPictureVideoContrastSet', 'value', [0, 100], CON, 'groupContrastData.videoLevel'],
        ['gamma', 'RpcPictureGammaSet', 'value', [-4, 4], CON, 'groupContrastData.gamma', 4],
        ['light_sensor', 'RpcPictureLightSensorSet', 'sensor', ON, CON, 'groupContrastData.lightSensor'],
        ['colour', 'RpcPictureColourSet', 'colour', [0, 100], COL, 'groupColorData.saturation'],
        ['colour_enhancement', 'RpcPictureColourEnhancementSet', 'level', [0, 3], COL, 'groupColorData.colorEnhancement'],
        ['colour_temperature', 'RpcPictureColourTemperatureSet', 'temperature', [0, 3], COL, 'groupColorData.colorTemperature'],
        ['sharpness', 'RpcPictureSharpnessSet', 'sharpness', [0, 10], SHA, 'groupSharpnessData.sharpness'],
        ['texture', 'RpcPictureUltraResolutionSet', 'switch', ON, SHA, 'groupSharpnessData.ultraResolution'],
        ['noise_reduction', 'RpcPictureNoiseResolutionSet', 'level', [0, 3], CLE, 'groupPictureCleanData.noiseReduction'],
        ['artefact_reduction', 'RpcPictureMpegReductionSet', 'level', [0, 3], CLE, 'groupPictureCleanData.mpegReduction'],
        ['motion_style', 'RpcPictureMotionStyleSet', 'level', [0, 5], MOT, 'groupMotionData.motionStyle'],
        ['dolby_vision_note', 'RpcPictureDolbyVisionNotificationSet', 'switch', ON, ROOT, 'groupPictureRootData.DVNotify'],
        ['picture_format', 'RpcPictureFormatSet', 'mode', [7, 10], 'RpcPictureFormatGet', 'format.currentAspectRatio.id'],
        ['motion_clarity', 'RpcPictureDLGControlSet', 'switch', ON, 'RpcPictureDLGControlGet', 'DLGControl'],
        ['sound_style', 'RpcSoundStyleSet', 'style', [0, 6], SND, 'style'],
        ['clear_dialogue', 'RpcSoundClearDialogueSet', 'switch', ON, SND, 'clearDialogue'],
        ['dolby_atmos', 'RpcSoundDolbyAtmosSet', 'mode', [0, 2], SND, 'dolbyAtmos'],
        ['ai_equalizer', 'RpcSoundAiequalzerSet', 'switch', ON, SND, 'AIEQSwitch'],
        ['auto_volume', 'RpcSoundAutoVolumeSet', 'mode', [0, 2], SND, 'advanced.autoVolume'],
        ['delta_volume', 'RpcSoundDeltaVolumeSet', 'volume', [-12, 12], SND, 'advanced.deltaVolume', 12],
        ['tv_placement', 'RpcSoundPlacementSet', 'mode', ON, SND, 'placement'],
        ['earc', 'RpcSoundEArcSet', 'mode', ON, SND, 'advanced.eArc'],
        ['digital_format', 'RpcSoundDigitalOutformatSet', 'format', [1, 3, 4], SND, 'advanced.digitalOutFormat'],
        ['digital_levelling', 'RpcSoundDigitalOutlevelSet', 'level', [0, 2], SND, 'advanced.digitalOutLevelling'],
        ['digital_delay', 'RpcSoundOutdigitalDelaySet', 'switch', ON, SND, 'advanced.digitalOutDelay'],
        ['digital_offset', 'RpcSoundDigitalOutoffSet', 'offset', [0, 60], SND, 'advanced.digitalOutOffset'],
        ['subwoofer_out', 'RpcSoundSubwooferOutSet', 'switch', ON, SND, 'advanced.subwooferOut'],
        ['sleep_timer', 'RpcTimeSleepTimeSet', 'sleepTime', [0, 10, 20, 30, 40, 50, 60, 90, 120, 150, 180], GEN, 'sleepTimer'],
        ['switch_off_timer', 'RpcGeneralSwitchOffTimerSet', 'index', [0, 8], GEN, 'switchOffTimer'],
        ['no_signal_timer', 'RpcGeneralNoSignalTimerSet', 'index', [0, 2], GEN, 'nosignalTimer'],
        ['power_on', 'RpcPowerOnBehaviorSet', 'mode', ON, GEN, 'powerOnBehavior'],
        ['screensaver', 'RpcScreenSaverTimerSet', 'savertimer', [0, 2, 4, 6], 'RpcScreenSaverTimerGet', 'savertimer'],
        ['easylink', 'RpcGeneralEasyLinkSet', 'switch', ON, GEN, 'easyLink'],
        ['easylink_remote', 'RpcGeneralEasyLinkRemoteControlSet', 'switch', ON, 'RpcGeneralEasyLinkRemoteControlGet', 'easyLinkRC'],
        ['auto_movie', 'RpcGeneralAutoMovieModeSet', 'switch', ON, 'RpcGeneralAutoMovieModeGet', 'AutoMovieMode'],
        ['daylight_saving', 'RpcTimeDaylightSavingSet', 'mode', [0, 2], 'RpcTimeDaylightSavingGet', 'mode'],
        ['wake_lan', 'RpcNetworkWoWLANSet', 'switch', ON, 'RpcNetworkWoWLANGet', 'switch'],
        ['wake_home', 'RpcNetworkHPMSet', 'switch', ON, 'RpcNetworkHPMGet', 'switch'],
        ['media_renderer', 'RpcDigitalMediaRendererSet', 'switch', ON, 'RpcDigitalMediaRendererGet', 'switch'],
        ['universal_access', 'RpcUniversalAccessSet', 'switch', ON, 'RpcUniversalAccessGet', 'switch'],
        ['hearing_impaired', 'RpcHearingImpairedSet', 'switch', ON, 'RpcHearingImpairedGet', 'switch'],
        ['audio_description', 'RpcAudioDescriptionSet', 'switch', ON, 'RpcAudioDescriptionGet', 'switch'],
        ['mixed_volume', 'RpcMixedVolumeSet', 'value', [-32, 32], 'RpcMixedVolumeGet', 'value', 32],
        ['audio_effects', 'RpcAudioEffectsSet', 'switch', ON, 'RpcAudioEffectsGet', 'switch'],
        ['speech_type', 'RpcAudioSpeechSet', 'speech', ON, 'RpcAudioSpeechGet', 'speech'],
        ['dialogue_enhancement', 'RpcSystemDialogueEnhancementSet', 'value', [0, 9], 'RpcSystemDialogueEnhancementGet', 'value'],
        ['voice_guidance', 'RpcEAASet', 'VoiceGuidance', ON, EAA, 'voiceGuidance'],
        ['speech_rate', 'RpcEAASet', 'SpeechRate', [0, 2], EAA, 'speechRate'],
        ['speech_volume', 'RpcEAASet', 'SpeechVol', [0, 2], EAA, 'speechVolume'],
        ['text_magnification', 'RpcTextMagnificationSet', 'switch', ON, 'RpcTextMagnificationGet', 'switch']
    ];
    TABLE.forEach(function (t) {
        SET[t[0]] = function (sent) {
            var v = sent - (t[6] || 0), c = t[3], p = {};
            if (c.length === 2 ? v < c[0] || v > c[1] : c.indexOf(v) < 0) return Promise.reject(new Error('range'));
            if (t[1] === 'RpcEAASet') { p.key = t[2]; p.value = v; } else p[t[2]] = v;
            return call(t[1], p);
        };
    });
    [1, 2, 3].forEach(function (port) { /* this TV has three HDMI inputs */
        SET['hdmi_' + 'abc'[port - 1]] = function (v) {
            return v > 2 ? Promise.reject(new Error('range')) : call('RpcGeneralHDMIUltraHDSet', { index: port - 1, mode: v });
        };
    });
    function hasAmbilight() {
        try { return w.OptionCode.plf_opt_get_ambilight_type() !== 0; } catch (e) { return true; }
    }

    /* Everything as "name=value;...". A group that does not answer is left out. */
    function read() {
        var out = [];
        function put(name, value) { if (typeof value === 'number' && isFinite(value)) out.push(name + '=' + value); }
        function words(s) { return String(s).replace(/[^A-Za-z0-9_ +-]/g, ''); }
        function group(p, fn) { return p.then(fn).then(null, function () {}); }
        var groups = {};
        TABLE.forEach(function (t) { (groups[t[4]] = groups[t[4]] || []).push(t); });
        var jobs = Object.keys(groups).map(function (rpc) {
            return group(call(rpc, rpc === EAA ? { key: 'getTTSinfo' } : undefined), function (r) {
                groups[rpc].forEach(function (t) { try { put(t[0], path(t[5])(r) + (t[6] || 0)); } catch (e) { /* not on this TV */ } });
                if (rpc === ROOT) {
                    put('picture_style', r.groupPictureRootData.currentMode.id);
                    out.push('picture_styles=' + r.groupPictureRootData.modeScheme.map(function (m) { return Number(m.id) + ':' + words(m.name); }).join('|'));
                } else if (rpc === SND) out.push('sound_styles=' + r.modeScheme.map(function (m) { return Number(m.id) + ':' + words(m.mode); }).join('|'));
                else if (rpc === GEN) (r.HDMIUltraHD || []).forEach(function (h) { if (h.index >= 0 && h.index < 3) put('hdmi_' + 'abc'[h.index], h.mode); });
            });
        });
        if (hasAmbilight()) jobs.push(group(call('RpcSetupAmbilightGetConfig'), function (r) {
            put('ambilight', r.ambilightStyle);
            put('ambilight_brightness', r.Advanced.ambilightBrightness);
        }));
        return Promise.all(jobs).then(function () { return out.join(';'); });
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
