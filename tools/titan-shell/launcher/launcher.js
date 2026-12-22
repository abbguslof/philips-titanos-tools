// The TV's home page: my apps, the app catalogue and the TV's settings.
// Speed rules, each measured on the TV: tiles are recycled, never created on a key press; a value is written to the
// page only when it changed; rows that fly past show names, their logos come when the list rests; nothing slides, because every moving layer cost frames; the glow is painted only after
// the highlight has come to rest.
(function () {
  "use strict";
  const COLS = 7, X0 = 136, PITCH_X = 240, PITCH_Y = 190, POOL = 6, CLIP = 220, ROW_Y = 712, LIST_Y = 415;
  const $ = (id) => document.getElementById(id);
  const shell = window.webkit && webkit.messageHandlers && webkit.messageHandlers.titan;
  const catalogue = window.CATALOGUE || [], byCode = new Map(catalogue.map((a) => [a.code, a])), icons = window.ICONS || {};
  const load = (k, d) => { try { return JSON.parse(localStorage.getItem(k)) || d; } catch (e) { return d; } };
  const save = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { hint("Could not save: " + e.name); } };
  let mine = load("mine", ["netflix", "youtube", "prime_video", "disney"]).filter((c) => byCode.has(c));
  let view = "home", apps = [], pos = 0, homePos = 0, pill = -1, setPos = 0, states = {};
  const el = { name: $("name"), rows: $("rows"), lens: $("lens"), face: $("lens").firstChild, under: $("under"), glow: $("glow"), hint: $("hint"),
    dock: $("dock"), panel: $("panel"), list: $("list"), pills: [$("p0"), $("p1")] };

  // Writes to the page only when the value differs from the last one written there.
  const text = (n, s) => { if (n._t !== s) n.textContent = n._t = s; };
  const move = (n, x, y) => { if (n._x !== x) n.style.left = (n._x = x) + "px"; if (n._y !== y) n.style.top = (n._y = y) + "px"; };
  const cls = (n, c) => { if (n._c !== c) n.className = n._c = c; };
  const show = (n, on) => { if (n.hidden === on) n.hidden = !on; };
  const hint = (s) => text(el.hint, s);

  // ---- tiles ----
  const BRAND = { netflix: "#b1060f", youtube: "#c4302b", prime_video: "#0f79af", disney: "#11318f" };
  function colour(a) {
    if (a._col) return a._col;
    let h = 0;
    for (let i = 0; i < a.code.length; i++) h = (h * 31 + a.code.charCodeAt(i)) % 360;
    return a._col = (icons[a.code] || [])[0] || BRAND[a.code] || "hsl(" + h + ",45%,30%)";
  }
  const waiting = new Map(); // tile -> app whose logo it still has to show
  let logoTimer = 0, flying = false, rowNow = -1, rowTime = -1e4;
  function logo(n, a) { n.style.backgroundImage = "url(icons/" + a.code + ".webp)"; text(n, ""); }
  function logos() { waiting.forEach((a, n) => { if (n._a === a) logo(n, a); }); waiting.clear(); }
  function ink(a) { // black text on a light tile
    if (a._ink) return a._ink;
    const c = colour(a), v = (i) => parseInt(c.slice(i, i + 2), 16);
    return a._ink = c[0] === "#" && v(1) * 3 + v(3) * 6 + v(5) > 1600 ? "#000" : "#fff";
  }
  function paint(n, a, marked) {
    const icon = a.code in icons;
    if (n._a !== a) {
      n._a = a;
      n.style.backgroundColor = colour(a); n.style.color = ink(a);
      if (icon && !flying) logo(n, a);
      else { n.style.backgroundImage = "none"; text(n, a.name); if (icon) waiting.set(n, a); }
    }
    cls(n, marked ? "tile had" : "tile");
  }
  const pool = [], strips = [];
  for (let i = 0; i < POOL; i++) { const n = document.createElement("div"); n.className = "row"; el.rows.append(n); strips.push(n); }
  strips[0].append(el.dock);
  for (let i = 0; i < POOL * COLS; i++) {
    const n = document.createElement("div");
    n.className = n._c = "tile"; n.hidden = true; n._i = -1;
    n.onclick = () => { pill = -1; pos = n._i; draw(); ok(); };
    strips[Math.floor(i / COLS)].append(n); pool.push(n);
  }
  const marked = (a) => view === "apps" && mine.includes(a.code);
  // The row with the highlight is always at the same height, so the highlight itself only moves sideways.
  const focusY = () => view === "apps" ? LIST_Y : ROW_Y;

  // Row r always lives in the same pool row (r mod POOL), so a step down rewrites one row at most.
  function drawRows(row) {
    const first = Math.max(0, row - 2);
    for (let r = first; r < first + POOL; r++) {
      move(strips[r % POOL], 0, focusY() - CLIP + (r - row) * PITCH_Y);
      for (let c = 0; c < COLS; c++) {
        const i = r * COLS + c, n = pool[(r % POOL) * COLS + c], a = apps[i];
        if (!a) { show(n, false); n._i = -1; continue; }
        if (n._i !== i) { n._i = i; n.style.left = X0 + c * PITCH_X + "px"; }
        paint(n, a, marked(a)); show(n, true);
      }
    }
  }
  let glowTimer = 0, glowNow = "";
  function glow(a) {
    clearTimeout(glowTimer);
    glowTimer = setTimeout(() => {
      const c = a && view === "home" && pill < 0 && pos < COLS ? (icons[a.code] || [])[1] || colour(a) : "";
      if (c === glowNow) return;
      glowNow = c;
      el.glow.style.background = c ? "radial-gradient(circle at 610px 450px, color-mix(in srgb, " + c + " 45%, #000), #000 640px)" : "none";
    }, 180);
  }
  const STATE = { 1: "ready", 2: "running", 3: "in front" };
  function draw() {
    pos = Math.max(0, Math.min(apps.length - 1, pos));
    const row = Math.floor(pos / COLS), a = apps[pos], dock = view === "home" && row === 0, on = pill < 0 && view !== "settings" && !!a;
    if (row !== rowNow) { const t = performance.now(); flying = t - rowTime < 200; rowNow = row; rowTime = t; }
    else flying = false;
    drawRows(row);
    show(el.lens, on);
    if (on) {
      paint(el.face, a, marked(a));
      move(el.lens, X0 + (pos % COLS) * PITCH_X, focusY());
      text(el.under, dock ? "" : a.name);
    }
    text(el.name, view === "apps" ? (row ? "" : "Add apps") : dock && a ? a.name + (STATE[states[a.app]] ? "  \u00b7  " + STATE[states[a.app]] : "") : "");
    cls(el.name, view === "apps" ? "high" : "");
    el.pills.forEach((p, i) => cls(p, pill === i || (view === "settings" && i === 1) ? "pill on" : "pill"));
    if (waiting.size) { clearTimeout(logoTimer); logoTimer = setTimeout(logos, 130); }
    glow(a);
  }
  function setView(v) {
    if (view === "home") homePos = pos;
    if (v === "settings") { view = v; pill = -1; }
    else {
      const from = view;
      view = v; pill = -1;
      apps = v === "home" ? mine.map((c) => byCode.get(c)) : catalogue;
      pos = v === "home" ? homePos : 0;
      if (from === "settings") pill = 1;
    }
    show(el.dock, v !== "apps"); show(el.panel, v === "settings");
    hint(v === "home" ? "OK opens. Channel up/down moves an app. Home twice: the TV's own home."
      : v === "apps" ? "OK adds or removes. Channel up/down: next letter. Back: done." : "Asking the TV\u2026");
    draw();
    if (v === "settings") { retries = 0; setPos = groupPos = 0; group = null; drawSettings(); readSettings(); }
  }

  // ---- apps ----
  function open(a) {
    if (!shell) return hint("Not running on the TV: cannot open " + a.name);
    hint("Opening " + a.name + "\u2026");
    shell.postMessage(a.app ? "launch:" + a.app : "open:" + a.res + ":" + a.url);
    save("last", a.code);
  }
  function toggle(a) {
    const i = mine.indexOf(a.code);
    if (i < 0) mine.push(a.code); else mine.splice(i, 1);
    save("mine", mine);
    hint(i < 0 ? a.name + " added to Home" : a.name + " removed from Home");
    draw();
  }
  function reorder(d) {
    const to = pos + d;
    if (pill >= 0 || to < 0 || to >= mine.length) return;
    [mine[pos], mine[to]] = [mine[to], mine[pos]];
    apps = mine.map((c) => byCode.get(c)); pos = to; save("mine", mine); draw();
  }
  function ok() {
    if (pill >= 0) return setView(pill ? "settings" : "apps");
    if (apps[pos]) view === "home" ? open(apps[pos]) : toggle(apps[pos]);
  }
  const letterOf = (a) => { const c = a.name.normalize("NFD")[0].toUpperCase(); return c >= "A" && c <= "Z" ? c : "#"; };
  let letters = null; // first position of each letter, made at the first jump
  function jump(d) {
    if (!letters) { const m = new Map(); catalogue.forEach((a, i) => { const l = letterOf(a); if (!m.has(l)) m.set(l, i); }); letters = [...m].sort((a, b) => a[0] < b[0] ? -1 : 1); }
    const now = letters.findIndex((l) => l[0] === letterOf(apps[pos]));
    pos = letters[(now + d + letters.length) % letters.length][1]; draw();
  }

  // ---- TV settings ----
  // The shell passes "set:<name>:<value>" on to the TV's own settings page and answers onSettings with all
  // values as read back from the TV. One change at a time; while one is out, only the newest wish is kept.
  const STYLE = { MAIN_PIC_PERSONAL: "Personal", MAIN_CRYSTAL_CLEAR: "Crystal clear", MAIN_HOME_CINEMA: "Home cinema", MISC_ECO: "Eco",
    MAIN_PIC_MOVIE: "Movie", MAIN_PIC_GAME: "Game", MAIN_PIC_NATURAL: "Natural", MAIN_PIC_STANDARD: "Standard", MISC_FILMMAKER: "Filmmaker mode" };
  // One line per setting: name, text, choices ("a|b|c" = 0, 1, 2; or pairs; or [first, last, step]), shift for negatives.
  // A setting the TV does not report is not shown.
  const ON = "Off|On", LEVEL = "Off|Minimum|Medium|Maximum", HDMI = "Standard|Optimal|Optimal, auto game";
  const GROUPS = [
    ["Picture", [
      ["picture_style", "Picture style", "picture_styles"], ["contrast", "Backlight contrast", [0, 100, 5]], ["brightness", "Black level", [0, 100, 5]],
      ["video_contrast", "Video contrast", [0, 100, 5]], ["gamma", "Gamma", [-4, 4, 1], 4], ["light_sensor", "Light sensor", ON],
      ["colour", "Colour", [0, 100, 5]], ["colour_enhancement", "Colour enhancement", LEVEL], ["colour_temperature", "Colour temperature", "Normal|Warm|Cool|Custom"],
      ["sharpness", "Sharpness", [0, 10, 1]], ["texture", "Texture enhancement", ON], ["noise_reduction", "Noise reduction", LEVEL],
      ["artefact_reduction", "Artefact reduction", LEVEL], ["motion_style", "Motion style", "Off|Pure cinema|Movie|Standard|Smooth|Personal"],
      ["dolby_vision_note", "Dolby Vision message", ON]]],
    ["Screen", [["picture_format", "Picture format", [[7, "Wide screen"], [8, "Fill screen"], [9, "Fit to screen"], [10, "Original"]]], ["motion_clarity", "Ultra motion clarity", ON]]],
    ["Sound", [
      ["sound_style", "Sound style", "sound_styles"], ["clear_dialogue", "Clear dialogue", ON], ["dolby_atmos", "Dolby Atmos", "Off|On|Auto"],
      ["ai_equalizer", "AI equalizer", ON], ["auto_volume", "Auto volume", "Off|On|Night"], ["delta_volume", "Delta volume", [-12, 12, 1], 12],
      ["tv_placement", "TV placement", "On the wall|On a stand"], ["earc", "eARC", "Off|Automatic"],
      ["digital_format", "Digital out format", [[1, "Stereo"], [3, "Multichannel"], [4, "Multichannel, bypass"]]],
      ["digital_levelling", "Digital out levelling", "More|Medium|Less"], ["digital_delay", "Digital out delay", ON],
      ["digital_offset", "Digital out offset", [0, 60, 5]], ["subwoofer_out", "Subwoofer output", ON]]],
    ["Ambilight", [["ambilight", "Style", "Off|AI|Standard|Sports|Cinema|Game|Music"], ["ambilight_brightness", "Brightness", [0, 10, 1]]]],
    ["Power and timers", [
      ["sleep_timer", "Sleep timer", [0, 10, 20, 30, 40, 50, 60, 90, 120, 150, 180].map((m) => [m, m ? m + " min" : "Off"])],
      ["switch_off_timer", "Switch-off timer", [0, 1, 2, 3, 4, 5, 6, 7, 8].map((i) => [i, i ? i * 30 + " min" : "Off"])],
      ["no_signal_timer", "No-signal timer", "10 min|15 min|20 min"], ["power_on", "Starts with", "Home|Last source"],
      ["screensaver", "Screen saver", [[0, "Off"], [2, "After 5 min"], [4, "After 15 min"], [6, "After 30 min"]]]]],
    ["HDMI and devices", [
      ["hdmi_a", "HDMI 1 Ultra HD", HDMI], ["hdmi_b", "HDMI 2 Ultra HD", HDMI], ["hdmi_c", "HDMI 3 Ultra HD", HDMI],
      ["easylink", "EasyLink", ON], ["easylink_remote", "EasyLink remote control", ON], ["auto_movie", "Auto movie mode", ON],
      ["wake_lan", "Switch on over the network", ON], ["wake_home", "Switch on with home devices", ON], ["media_renderer", "Digital media renderer", ON]]],
    ["Accessibility", [
      ["universal_access", "Universal access", ON], ["hearing_impaired", "Hearing impaired", ON], ["audio_description", "Audio description", ON],
      ["mixed_volume", "Description volume", [-32, 32, 4], 32], ["audio_effects", "Description effects", ON], ["speech_type", "Description speech", "Descriptive|Subtitles"],
      ["dialogue_enhancement", "Dialogue enhancement", [0, 9, 1]], ["voice_guidance", "Voice guidance", ON], ["speech_rate", "Speech rate", "Slow|Normal|Fast"],
      ["speech_volume", "Speech volume", "Low|Medium|High"], ["text_magnification", "Text magnification", ON]]],
    ["Clock", [["daylight_saving", "Daylight saving", [[2, "Automatic"], [0, "Standard time"], [1, "Daylight saving time"]]]]]
  ].map(([text, list]) => ({ text, list: list.map(([name, text, c, shift = 0]) => {
    const s = { name, text, shift };
    if (Array.isArray(c) && !Array.isArray(c[0])) { s.min = c[0] + shift; s.max = c[1] + shift; s.step = c[2]; }
    else if (Array.isArray(c)) s.options = c;
    else if (c.includes("|")) s.options = c.split("|").map((x, i) => [i, x]);
    else s.from = c;
    return s;
  }) }));
  const SET_ROWS = 10;
  let tv = null, wish = null, out = null, timer = 0, sendTimer = 0, retries = 0, group = null, groupPos = 0;
  const options = (s) => s.options || (tv && tv[s.from]) || [];
  const current = (s) => { const w = wish && wish.s === s ? wish : out && out.s === s ? out : null; return w ? w.value : tv ? tv[s.name] : undefined; };
  function settingText(s) {
    const v = current(s);
    if (v === undefined) return "";
    if (s.step) return (s.min < s.shift && v > s.shift ? "+" : "") + (v - s.shift);
    const o = options(s).find((x) => x[0] === v);
    return o ? o[1] : "other (" + v + ")";
  }
  const known = (g) => g.list.filter((s) => current(s) !== undefined);
  const shown = () => !tv ? [] : group ? known(group) : GROUPS.filter((g) => known(g).length);
  const lines = []; // the panel's lines, used again for every list
  function drawSettings() {
    const items = shown();
    setPos = Math.max(0, Math.min(items.length - 1, setPos));
    const top = Math.max(0, Math.min(items.length - SET_ROWS, setPos - SET_ROWS + 2));
    for (let i = 0; i < SET_ROWS; i++) {
      let l = lines[i];
      if (!l) {
        const n = document.createElement("div"), b = document.createElement("div"), v = document.createElement("span");
        n.append(b, v); el.list.append(n); l = lines[i] = { n, b, v };
      }
      const s = items[top + i], on = top + i === setPos;
      show(l.n, !!s);
      if (!s) continue;
      cls(l.n, on ? "set on" : "set"); text(l.b, s.text);
      const t = group ? settingText(s) : "";
      text(l.v, !group ? "\u203a" : on ? "\u2039 " + t + " \u203a" : t);
    }
  }
  function enter(g) {
    if (g) groupPos = setPos;
    group = g; setPos = g ? 0 : groupPos;
    drawSettings();
    hint(g ? "Left and right change a setting. Back: all settings." : "OK opens. Back: done.");
  }
  function change(s, d) {
    const v = s && current(s);
    if (v === undefined) return;
    let to;
    if (s.step) { const r = (v - s.shift) / s.step; to = Math.max(s.min, Math.min(s.max, (d > 0 ? Math.floor(r) + 1 : Math.ceil(r) - 1) * s.step + s.shift)); }
    else {
      const o = options(s), i = o.findIndex((x) => x[0] === v);
      if (!o.length) return;
      to = o[i < 0 ? 0 : (i + d + o.length) % o.length][0];
    }
    if (to === v) return;
    wish = { s, value: to };
    clearTimeout(sendTimer); sendTimer = setTimeout(flush, 250); // a held key sends its last value, not every step
    drawSettings();
  }
  function flush() {
    if (out || !wish) return;
    out = wish; wish = null;
    send("set:" + out.s.name + ":" + out.value);
  }
  function readSettings() {
    if (out) return;
    out = { s: null };
    send("set:get:0");
  }
  function send(message) {
    clearTimeout(timer);
    if (!shell) { out = null; return hint("Not running on the TV: no settings"); }
    timer = setTimeout(() => { out = null; wish = null; lost(); }, 6500);
    shell.postMessage(message);
  }
  function lost() { // no answer in time: the TV's page is restarting or not connected yet
    tv = null;
    if (view !== "settings") return;
    drawSettings();
    if (++retries <= 5) { hint("Waiting for the TV\u2026"); readSettings(); }
    else hint("The TV does not answer. Its own settings key still works.");
  }
  function onSettings(id, status, values) {
    if (!out || out.id !== id) return;
    clearTimeout(timer);
    const was = out;
    out = null;
    if (status === "expired" || !values) { wish = null; return lost(); }
    retries = 0;
    tv = {};
    values.split(";").forEach((p) => {
      const i = p.indexOf("="), k = p.slice(0, i), v = p.slice(i + 1);
      if (i > 0) tv[k] = /_styles$/.test(k) ? v.split("|").filter(Boolean).map((x) => { const j = x.indexOf(":"), n = x.slice(j + 1); return [Number(x.slice(0, j)), STYLE[n] || n]; }) : Number(v);
    });
    if (was.s) hint(status === "ok" && tv[was.s.name] === was.value ? was.s.text + ": " + settingText(was.s)
      : was.s.text + (status === "ok" || status === "unknown" ? ": the TV did not confirm the change" : " was not changed (" + status + ")"));
    else if (view === "settings") hint(group ? "Left and right change a setting. Back: all settings." : "OK opens. Back: done.");
    if (view === "settings") drawSettings();
    if (wish) flush();
  }
  function onSent(id) {
    if (!out) return;
    if (id > 0) { out.id = id; return; }
    clearTimeout(timer); out = null; wish = null;
    if (id < 0) return void setTimeout(() => { if (view === "settings") readSettings(); }, 1500);
    if (view === "settings") hint("Settings are not available. The remote's settings key opens the TV's own.");
  }

  // ---- keys ----
  const step = { ArrowRight: 1, ArrowLeft: -1, ArrowDown: COLS, ArrowUp: -COLS };
  addEventListener("keydown", (e) => {
    const k = e.key, d = step[k], chan = k === "ChannelUp" || k === "PageUp" || e.keyCode === 427 ? 1 : k === "ChannelDown" || k === "PageDown" || e.keyCode === 428 ? -1 : 0;
    if (k === "GoBack" || k === "BrowserBack" || e.keyCode === 166) { if (view === "settings" && group) enter(null); else if (view !== "home") setView("home"); }
    else if (view === "settings") {
      if (k === "ArrowUp" || k === "ArrowDown") { setPos += k === "ArrowUp" ? -1 : 1; drawSettings(); }
      else if (group && (d || (k === "Enter" && !e.repeat))) change(shown()[setPos], d || 1);
      else if (!group && !e.repeat && (d === 1 || k === "Enter")) { const g = shown()[setPos]; if (g) enter(g); }
      else if (!d && k !== "Enter") return;
    }
    else if (k === "Enter") { if (!e.repeat) ok(); }
    else if (chan) view === "apps" ? jump(chan) : reorder(chan);
    else if (!d) return;
    else if (pill >= 0) {
      if (d === COLS) { if (apps.length) pill = -1; } else if (d === 1 || d === -1) pill = Math.max(0, Math.min(1, pill + d));
      draw();
    }
    else if (d === -COLS && pos < COLS) { if (view === "home" && !e.repeat) { pill = 0; draw(); } }
    else if (d === COLS && Math.floor(pos / COLS) === Math.floor((apps.length - 1) / COLS)) { /* last row */ }
    else { pos += d; draw(); }
    e.preventDefault();
  });
  window.titanShell = {
    onSettings, onSent,
    onApps(s) { const t = JSON.stringify(s); if (t !== states._t) { states = s; Object.defineProperty(states, "_t", { value: t }); if (view === "home") draw(); } },
    onHome() { if (view !== "home") setView("home"); if (pill >= 0) { pill = -1; draw(); } },
    onLaunch(app, r) { if (r !== 0) hint("Could not start " + app + " (" + r + ")"); }
  };

  // ---- clock: wakes once a minute ----
  const DAY = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
  const MONTH = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
  function tick() {
    const t = new Date(), h = t.getHours();
    text($("clock"), t.toTimeString().slice(0, 5));
    text($("greet"), h < 5 ? "GOOD NIGHT" : h < 12 ? "GOOD MORNING" : h < 18 ? "GOOD AFTERNOON" : "GOOD EVENING");
    text($("date"), (DAY[t.getDay()] + " " + t.getDate() + " " + MONTH[t.getMonth()]).toUpperCase());
    setTimeout(tick, 60050 - (t.getSeconds() * 1000 + t.getMilliseconds()));
  }
  tick();
  homePos = Math.max(0, mine.indexOf(load("last", ""))); view = ""; setView("home");
  if (!apps.length) { pill = 0; draw(); }
  if (shell) { shell.postMessage("ready"); shell.postMessage("apps?"); setInterval(() => shell.postMessage("apps?"), 5000); }
  console.log("[HOME] ready, " + apps.length + " apps, " + catalogue.length + " in the catalogue, shell " + (shell ? "present" : "absent"));
})();
