// The TV's home page: my apps, the app catalogue, and the way to the TV's settings.
(function () {
  "use strict";
  const COLS = 5, ROWS_SHOWN = 5;
  const $ = (id) => document.getElementById(id);
  const shell = window.webkit && webkit.messageHandlers && webkit.messageHandlers.titan;
  const catalogue = window.CATALOGUE || [], byCode = new Map(catalogue.map((a) => [a.code, a]));
  const load = (k, d) => { try { return JSON.parse(localStorage.getItem(k)) || d; } catch (e) { return d; } };
  const save = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { hint("Could not save: " + e.name); } };
  let mine = load("mine", ["netflix", "youtube", "prime_video", "disney"]).filter((c) => byCode.has(c));
  let view = "home", items = [], pos = 0, top = 0, homePos = 0, letter = 0, states = {};
  const STATE = { 1: "ready", 2: "running", 3: "in front" };

  function hint(text) { $("hint").textContent = text; }

  function open(a) {
    if (!shell) return hint("Not running on the TV: cannot open " + a.name);
    hint("Opening " + a.name + "\u2026");
    save("last", a.code);
    shell.postMessage(a.app ? "launch:" + a.app : "open:" + a.res + ":" + a.url);
  }
  function toggle(a) {
    const i = mine.indexOf(a.code);
    if (i < 0) mine.push(a.code); else mine.splice(i, 1);
    save("mine", mine);
    hint(i < 0 ? a.name + " added to Home" : a.name + " removed from Home");
  }
  const letterOf = (a) => { const c = a.name.normalize("NFD")[0].toUpperCase(); return c >= "A" && c <= "Z" ? c : "#"; };
  const letters = [...new Set(catalogue.map(letterOf))].sort();

  function build() {
    if (view === "home") {
      $("title").textContent = "Home";
      items = mine.map((c) => byCode.get(c)).map((a) => ({ a, text: a.name, sub: a.app ? STATE[states[a.app]] || "" : "", ok: () => open(a) }));
      items.push({ text: "Add apps", sub: catalogue.length + " in the catalogue", ok: () => go("apps") });
      items.push({ text: "TV settings", sub: "", ok: () => go("settings") });
      hint("OK opens. Home twice: the TV's own home.");
    } else if (view === "apps") {
      $("title").textContent = "Add apps";
      items = catalogue.map((a) => ({ a, text: a.name, sub: mine.includes(a.code) ? "on Home" : "", ok: () => { toggle(a); refresh(); } }));
      hint("OK adds or removes. Channel up/down: next letter. Back: done.");
    } else {
      $("title").textContent = "TV settings";
      items = SETTINGS.map((s) => ({ s, text: s.text, sub: settingText(s) }));
    }
  }

  // ---- TV settings ----
  // The shell passes "set:<name>:<value>" on to the TV's own settings page and answers onSettings with all
  // values as read back from the TV. One change at a time; while one is out, only the newest wish is kept.
  const STYLE = { MAIN_PIC_PERSONAL: "Personal", MAIN_CRYSTAL_CLEAR: "Crystal clear", MAIN_HOME_CINEMA: "Home cinema", MISC_ECO: "Eco",
    MAIN_PIC_MOVIE: "Movie", MAIN_PIC_GAME: "Game", MAIN_PIC_NATURAL: "Natural", MAIN_PIC_STANDARD: "Standard", MISC_FILMMAKER: "Filmmaker mode" };
  const onOff = [[0, "Off"], [1, "On"]];
  const SETTINGS = [
    { name: "picture_style", text: "Picture style", list: "picture_styles" },
    { name: "contrast", text: "Contrast", max: 100, step: 5 }, { name: "brightness", text: "Brightness", max: 100, step: 5 },
    { name: "colour", text: "Colour", max: 100, step: 5 }, { name: "sharpness", text: "Sharpness", max: 10, step: 1 },
    { name: "light_sensor", text: "Light sensor", options: onOff },
    { name: "sound_style", text: "Sound style", list: "sound_styles" }, { name: "clear_dialogue", text: "Clear dialogue", options: onOff },
    { name: "dolby_atmos", text: "Dolby Atmos", options: onOff }, { name: "ai_equalizer", text: "AI equalizer", options: onOff },
    { name: "ambilight", text: "Ambilight", options: [[0, "Off"], [1, "AI"], [2, "Standard"], [3, "Sports"], [4, "Cinema"], [5, "Game"], [6, "Music"]] },
    { name: "ambilight_brightness", text: "Ambilight brightness", max: 10, step: 1 },
    { name: "sleep_timer", text: "Sleep timer", options: [0, 10, 20, 30, 40, 50, 60, 90, 120, 150, 180].map((m) => [m, m ? m + " min" : "Off"]) }];
  let tv = null, wish = null, out = null, timer = 0, sendTimer = 0, retries = 0;

  const options = (s) => s.options || (tv && tv[s.list]) || [];
  const current = (s) => { const w = wish && wish.s === s ? wish : out && out.s === s ? out : null; return w ? w.value : tv ? tv[s.name] : undefined; };
  function settingText(s) {
    const v = current(s);
    if (v === undefined) return tv ? "not available now" : "";
    const o = s.max ? null : options(s).find((x) => x[0] === v);
    return s.max ? String(v) : o ? o[1] : "other (" + v + ")";
  }
  function change(s, d) {
    const v = current(s);
    if (v === undefined) return;
    let to;
    if (s.max) to = Math.max(0, Math.min(s.max, d > 0 ? (Math.floor(v / s.step) + 1) * s.step : (Math.ceil(v / s.step) - 1) * s.step));
    else {
      const o = options(s), i = o.findIndex((x) => x[0] === v);
      if (!o.length) return;
      to = o[i < 0 ? 0 : (i + d + o.length) % o.length][0];
    }
    if (to === v) return;
    wish = { s, value: to };
    clearTimeout(sendTimer); sendTimer = setTimeout(flush, 250); // a held key sends its last value, not every step
    refresh();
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
    if (++retries <= 5) { hint("Waiting for the TV\u2026"); refresh(); readSettings(); }
    else { hint("The TV does not answer. Its own settings key still works."); refresh(); }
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
    else if (view === "settings") hint("Left and right change a setting. Back: done.");
    if (view === "settings") refresh();
    if (wish) flush();
  }
  function onSent(id) {
    if (!out) return;
    if (id > 0) { out.id = id; return; }
    clearTimeout(timer); out = null; wish = null;
    if (id < 0) return void setTimeout(() => { if (view === "settings") readSettings(); }, 1500);
    if (view === "settings") hint("Settings are not available. The remote's settings key opens the TV's own.");
  }

  // Only the rows on screen are in the page, so the long list costs nothing.
  function draw() {
    pos = Math.max(0, Math.min(items.length - 1, pos));
    if (view === "settings") return drawSettings();
    const row = Math.floor(pos / COLS);
    if (row < top) top = row; else if (row >= top + ROWS_SHOWN) top = row - ROWS_SHOWN + 1;
    const grid = document.createElement("div"); grid.className = "grid";
    items.slice(top * COLS, (top + ROWS_SHOWN) * COLS).forEach((it, i) => {
      const t = document.createElement("div"), b = document.createElement("b"), s = document.createElement("small");
      const n = top * COLS + i;
      t.className = n === pos ? "tile on" : "tile"; b.textContent = it.text; s.textContent = it.sub;
      t.append(b, s); t.onclick = () => { pos = n; draw(); it.ok(); }; grid.append(t);
    });
    $("view").replaceChildren(grid);
  }
  function drawSettings() {
    const list = document.createElement("div"); list.className = "list";
    items.forEach((it, n) => {
      const t = document.createElement("div"), b = document.createElement("b"), s = document.createElement("span");
      t.className = n === pos ? "tile on" : "tile"; b.textContent = it.text; s.textContent = n === pos && it.sub && current(it.s) !== undefined ? "\u2039 " + it.sub + " \u203a" : it.sub;
      t.append(b, s); list.append(t);
    });
    $("view").replaceChildren(list);
  }
  function refresh() { const h = $("hint").textContent; build(); if (view !== "home") hint(h); draw(); }
  function go(v) {
    if (view === "home") homePos = pos;
    view = v; pos = v === "home" ? homePos : 0; top = 0; build(); draw();
    if (v === "settings") { retries = 0; hint("Asking the TV\u2026"); readSettings(); }
  }
  function jump(d) {
    const now = letters.indexOf(letterOf(items[pos].a)), want = letters[(now + d + letters.length) % letters.length];
    pos = items.findIndex((it) => letterOf(it.a) === want); top = Math.floor(pos / COLS); draw();
  }
  addEventListener("keydown", (e) => {
    const k = e.key;
    if (view === "settings" && /^(Arrow|Enter)/.test(k)) {
      e.preventDefault();
      if (k === "ArrowUp") { pos--; draw(); } else if (k === "ArrowDown") { pos++; draw(); }
      else if (k !== "Enter" || !e.repeat) change(items[pos].s, k === "ArrowLeft" ? -1 : 1);
      return;
    }
    if (k === "ArrowRight") pos++; else if (k === "ArrowLeft") pos--;
    else if (k === "ArrowDown") pos = Math.min(items.length - 1, pos + COLS); else if (k === "ArrowUp") { if (pos >= COLS) pos -= COLS; }
    else if (k === "Enter") { e.preventDefault(); if (!e.repeat) items[pos].ok(); return; }
    else if (k === "GoBack" || k === "BrowserBack" || e.keyCode === 166) { e.preventDefault(); if (view !== "home") go("home"); return; }
    else if (view === "apps" && (k === "ChannelUp" || k === "PageUp" || e.keyCode === 427)) jump(1);
    else if (view === "apps" && (k === "ChannelDown" || k === "PageDown" || e.keyCode === 428)) jump(-1);
    else return;
    e.preventDefault(); draw();
  });
  window.titanShell = {
    onSettings, onSent,
    onApps(s) { const t = JSON.stringify(s); if (t !== JSON.stringify(states)) { states = s; if (view === "home") { const h = $("hint").textContent; build(); hint(h); draw(); } } },
    onHome() { if (view !== "home") go("home"); },
    onLaunch(app, r) { if (r !== 0) hint("Could not start " + app + " (" + r + ")"); }
  };
  const tick = () => { const t = new Date().toTimeString().slice(0, 5); if ($("clock").textContent !== t) $("clock").textContent = t; };
  tick(); setInterval(tick, 5000);
  build(); pos = Math.max(0, mine.indexOf(load("last", ""))); draw();
  if (shell) { shell.postMessage("ready"); shell.postMessage("apps?"); setInterval(() => shell.postMessage("apps?"), 5000); }
  console.log("[HOME] ready, " + items.length + " tiles, " + catalogue.length + " in the catalogue, shell " + (shell ? "present" : "absent"));
})();
