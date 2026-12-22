// Tests titan-settings.js against the real listener: node test-titan-settings.js <settings-test program>
// The TV's functions are stand-ins that record what is set.
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm'), http = require('http'), net = require('net'), os = require('os');
const { spawn } = require('child_process');
const PORT = 28471, TOKEN = 'ab'.repeat(32);
const dir = fs.mkdtempSync(path.join(process.env.TEST_DIR || os.tmpdir(), 'settings-'));
const file = path.join(dir, 'titan-token.js');
fs.writeFileSync(file, 'window.__titanToken="' + TOKEN + '";\n');
let failures = 0;
const check = (ok, msg) => { if (!ok) { failures++; console.error('FAIL ' + msg); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const srv = spawn(process.argv[2], [file, String(PORT)]);
let out = '';
srv.stdout.on('data', (d) => { out += d; }); srv.stderr.on('data', (d) => { out += d; });
const send = async (line, wait) => { const from = out.length; srv.stdin.write(line + '\n'); await sleep(wait || 250); return out.slice(from); };

const tv = { hang: null, calls: [], v: { constrast: 65, brightness: 50, colour: 78, sharpness: 5, sensor: 0, pmode: 24, style: 0, dlg: 1, atmos: 1, eq: 1, amb: 2, ambB: 10, sleep: 0, mixed: -2, amb1: 0, hdmi: 0, rate: 1, light: 1 } };
const v = tv.v;
const rpc = (name, fn) => (a) => { tv.calls.push(name + ' ' + JSON.stringify(a && a.params || {})); return tv.hang === name ? new Promise(() => {}) : Promise.resolve(fn(a && a.params)); };
const w = {
  RpcPictureGroupPictureRootGet: () => Promise.resolve({ groupPictureRootData: { currentMode: { id: v.pmode }, modeScheme: [{ id: 9, name: 'MAIN_PIC_PERSONAL' }, { id: 24, name: 'MISC_ECO"<x>' }] } }),
  RpcPictureGroupContrastGet: () => Promise.resolve({ groupContrastData: { backlightContrast: v.constrast, blackLevel: v.brightness, lightSensor: v.sensor } }),
  RpcPictureGroupColorGet: () => Promise.resolve({ groupColorData: { saturation: v.colour } }),
  RpcPictureGroupSharpnessGet: () => Promise.resolve({ groupSharpnessData: { sharpness: v.sharpness } }),
  RpcSoundRetrieve: () => Promise.resolve({ style: v.style, clearDialogue: v.dlg, dolbyAtmos: v.atmos, AIEQSwitch: v.eq, modeScheme: [{ id: 0, mode: 'Personal' }, { id: 4, mode: 'Spatial Music' }] }),
  RpcSetupAmbilightGetConfig: () => Promise.resolve({ ambilightStyle: v.amb, ambilightStyleFollowAudio: 3, Advanced: { ambilightBrightness: v.ambB } }),
  RpcPictureConstrastSet: rpc('contrast', (p) => { v.constrast = p.constrast; return 0; }),
  RpcPictureStyleSet: rpc('pstyle', (p) => { v.pmode = p.mode; return { result: 0 }; }),
  RpcPictureSharpnessSet: rpc('sharp', () => ({ result: 5 })),
  RpcGeneralSrttingConfigRetrieve: () => Promise.resolve({ sleepTimer: v.sleep, HDMIUltraHD: [{ index: 0, mode: 0 }, { index: 1, mode: v.hdmi }, { index: 4, mode: 9 }] }),
  RpcTimeSleepTimeSet: rpc('sleep', (p) => { v.sleep = p.sleepTime; return 0; }),
  RpcSetupAmbilightStyleSet: rpc('amb', () => 0), // shows the style; only the next one changes what is read back
  RpcSetupAmbilightFollowStyleSetConfig: rpc('ambcfg', (p) => { v.amb = p.mode; return 0; }),
  RpcAmbilightBrightnessSet: rpc('ambbri', (p) => { v.ambB = p.brightness; return 0; }),
  RpcSetupAmbilightPersonalBrightnessSet: rpc('ambpbri', () => 0),
  OptionCode: { plf_opt_get_ambilight_type: () => v.light },
  RpcMixedVolumeGet: () => Promise.resolve({ value: v.mixed }), RpcMixedVolumeSet: rpc('mixed', (p) => { v.mixed = p.value; return 0; }),
  RpcGetEAAInfo: (a) => Promise.resolve(a.params.key === 'getTTSinfo' ? { speechRate: v.rate, speechVolume: 1, voiceGuidance: 0 } : {}),
  RpcEAASet: rpc('eaa', (p) => { if (p.key === 'SpeechRate') v.rate = p.value; return 0; }),
  RpcGeneralHDMIUltraHDSet: rpc('hdmi', (p) => { v.hdmi = p.mode; return 0; }),
};
class XHR {
  open(m, u) { this.m = m; this.u = u; this.h = { Origin: 'null' }; }
  setRequestHeader(k, val) { this.h[k] = val; }
  send(body) {
    const r = http.request(this.u, { method: this.m, headers: Object.assign({ 'Content-Length': Buffer.byteLength(body) }, this.h) }, (res) => {
      let t = ''; res.on('data', (d) => { t += d; }); res.on('end', () => { this.status = res.statusCode; this.responseText = t; this.onload(); });
    });
    r.on('error', () => this.onerror()); r.end(body);
  }
}
const raw = (text) => new Promise((resolve) => {
  const s = net.connect(PORT, '127.0.0.1', () => s.write(text)); let t = '';
  s.on('data', (d) => { t += d; }); s.on('close', () => resolve(t)); s.on('error', () => resolve(t));
});
const req = (over) => {
  const o = Object.assign({ line: 'POST /next HTTP/1.1', Host: '127.0.0.1:' + PORT, Origin: 'null', 'X-Titan-Token': TOKEN, 'Content-Length': '0' }, over);
  const line = o.line; delete o.line;
  return line + '\r\n' + Object.keys(o).filter((k) => o[k] !== null).map((k) => k + ': ' + o[k]).join('\r\n') + '\r\n\r\n';
};
(async () => {
  await sleep(300);
  check(/listening/.test(out), 'listener did not start: ' + out);
  // what must be refused, before the real page connects
  for (const [what, over] of Object.entries({
    'no token': { 'X-Titan-Token': null }, 'wrong token': { 'X-Titan-Token': 'cd'.repeat(32) }, 'short token': { 'X-Titan-Token': TOKEN.slice(0, 63) },
    'long token': { 'X-Titan-Token': TOKEN + 'a' }, 'other host': { Host: 'evil.example:' + PORT }, 'no host': { Host: null },
    'web origin': { Origin: 'https://evil.example' }, 'no origin': { Origin: null }, 'GET': { line: 'GET /next HTTP/1.1' }, 'other path': { line: 'POST /other HTTP/1.1' },
  })) { const t = await raw(req(over)); check(/^HTTP\/1.1 403/.test(t) && !/Allow-Origin/.test(t), what + ' was not refused: ' + t.slice(0, 60)); }
  const pre = await raw(req({ line: 'OPTIONS /next HTTP/1.1', 'X-Titan-Token': null }));
  check(/^HTTP\/1.1 204/.test(pre) && /Allow-Headers: x-titan-token/.test(pre), 'preflight: ' + pre);
  const t0 = Date.now(); await raw(''.padEnd(9000, 'A')); await Promise.race([raw('POST'), sleep(1500)]);
  check(Date.now() - t0 < 1400, 'a stalled client held the listener for ' + (Date.now() - t0) + ' ms');
  check(!/connected/.test(out), 'a refused request counted as the page');

  // headers and body in two parts, as a browser may send them: the answer must arrive (with a second command's id)
  const two = (body, gap) => new Promise((resolve) => {
    const s = net.connect(PORT, '127.0.0.1', () => { s.write(req({ 'Content-Length': String(body.length) })); setTimeout(() => s.write(body), gap); });
    let t = ''; s.on('data', (d) => { t += d; }); s.on('close', () => resolve(t));
  });
  const first = raw(req({})); await sleep(100); await send('get 0', 50);
  const id = /\r\n\r\n(\d+) /.exec(await first)[1], hold = two(id + ' ok contrast=65', 30); await sleep(200);
  check(new RegExp('answer ' + id + ' ok \\[contrast=65\\]').test(out), 'an answer sent in two parts was lost: ' + out);
  await send('get 0', 50); const id2 = /\r\n\r\n(\d+) /.exec(await hold); check(id2, 'no command after it');
  if (id2) { const s = net.connect(PORT, '127.0.0.1', () => s.end(req({ 'Content-Length': String(id2[1].length + 7) }) + id2[1] + ' ok x=1')); await sleep(200); s.destroy(); }

  // the real script
  const sandbox = { window: w, XMLHttpRequest: XHR, Promise, Date, Number, String, Object, setTimeout, document: { createElement: () => ({}), head: { appendChild: (s) => { check(s.src === 'titan-token.js', 'token file name'); w.__titanToken = TOKEN; s.onload(); } } } };
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, 'titan-settings.js'), 'utf8'), sandbox);
  await sleep(300);
  check(!('__titanToken' in w), 'the token stayed in the page');
  let r = await send('get 0');
  check(/answer \d+ ok \[picture_style=24;picture_styles=9:MAIN_PIC_PERSONAL\|24:MISC_ECOx;contrast=65|answer \d+ ok \[/.test(r) && /contrast=65/.test(r) && /brightness=50/.test(r) && /mixed_volume=30/.test(r) && !/hdmi_e|gamma/.test(r) && /sound_styles=0:Personal\|4:Spatial Music/.test(r) && /ambilight=2;ambilight_brightness=10/.test(r), 'get: ' + r);
  r = await send('contrast 70'); check(/ok/.test(r) && /contrast=70/.test(r) && v.constrast === 70, 'set contrast: ' + r);
  r = await send('contrast 101'); check(/-> 0/.test(r) && v.constrast === 70, 'out of range was sent: ' + r);
  r = await send('factory_reset 1'); check(/-> 0/.test(r), 'an unknown name was sent: ' + r);
  r = await send('picture_style 26'); check(/refused/.test(r) && v.pmode === 24, 'a style that is not offered: ' + r);
  r = await send('picture_style 9'); check(/ ok /.test(r) && v.pmode === 9, 'picture style: ' + r);
  r = await send('sharpness 6'); check(/failed/.test(r) && /sharpness=5/.test(r), 'an error answer must read as failed: ' + r);
  r = await send('ambilight 6'); check(/ ok /.test(r) && /ambilight=6/.test(r) && tv.calls.slice(-2).join() === 'amb {"style":6,"mode":3},ambcfg {"mode":6}', 'ambilight music mode: ' + r + tv.calls.slice(-2));
  r = await send('ambilight_brightness 4'); check(/ ok .*ambilight_brightness=4/.test(r) && tv.calls.slice(-2).join() === 'ambbri {"brightness":4},ambpbri {"index":6,"bri":4}', 'ambilight brightness: ' + r);
  v.light = 0; r = await send('get 0'); check(!/ambilight/.test(r), 'ambilight on a TV without it: ' + r); v.light = 1;
  r = await send('mixed_volume 2'); check(/ ok .*mixed_volume=2/.test(r) && v.mixed === -30, 'a negative value: ' + r);
  r = await send('mixed_volume 65'); check(/-> 0/.test(r), 'mixed volume out of range: ' + r);
  r = await send('speech_rate 2'); check(/ ok .*speech_rate=2/.test(r) && tv.calls.pop() === 'eaa {"key":"SpeechRate","value":2}', 'speech rate: ' + r);
  r = await send('hdmi_b 1'); check(/ ok .*hdmi_b=1/.test(r) && !/hdmi_c/.test(r) && tv.calls.pop() === 'hdmi {"index":1,"mode":1}', 'hdmi 2: ' + r);
  r = await send('digital_format 2'); check(/refused/.test(r), 'a format the TV does not have: ' + r);
  r = await send('sound_style 1'); check(/refused/.test(r), 'a function the TV lacks: ' + r);
  r = await send('sleep_timer 30'); check(/ ok /.test(r) && /sleep_timer=30/.test(r), 'sleep timer: ' + r);
  r = await send('sleep_timer 25'); check(/refused/.test(r) && v.sleep === 30, 'a sleep time the TV does not offer: ' + r);
  // two at once: the second must not be queued
  const p = send('contrast 10\ncontrast 20', 400); r = await p; check(/contrast 20 -> -1/.test(r) && v.constrast === 10, 'one command at a time: ' + r);
  // the TV never answers a change
  tv.hang = 'contrast'; r = await send('contrast 30', 3200); tv.hang = null;
  check(/unknown/.test(r) && /contrast=10/.test(r), 'no answer from the TV: ' + r);
  r = await send('contrast 40'); check(/ ok /.test(r) && v.constrast === 40, 'works again after that: ' + r);
  srv.stdin.end(); await sleep(200);
  check(!/ERROR|runtime error/.test(out), 'sanitizer: ' + out);
  console.log(failures ? failures + ' check(s) failed' : 'all settings tests passed'); srv.kill(); fs.unlinkSync(file); fs.rmdirSync(dir); process.exit(failures ? 1 : 0);
})();
