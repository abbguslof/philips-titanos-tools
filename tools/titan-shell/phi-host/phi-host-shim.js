/* phi-host-shim.js — WPE host prelude for the TV's PHI UI page.
 * Inject at document start, top frame, main world, for the PHI page URL only.
 * Native bridge: window.webkit.messageHandlers.phiHost.postMessage(<JSON string>)
 * Native -> page: window.__phiHostDeliver(<JSON string>) and window.__phiHostSetState({...})
 */
(function () {
  'use strict';
  if (window.__phiHostShimInstalled) return;
  window.__phiHostShimInstalled = true;

  /* Numeric key codes PHI reads. The four media keys use the codes WPE's
   * PlatformKeyboardEventLibWPE produces for AudioPlay/AudioStop/AudioRewind/
   * AudioForward, so no WebKit keycode patch is needed when constants are read
   * by PHI's own key handlers. If WebKit is patched to the stock OIPF numbers,
   * change these four to 415, 413, 412, 417 (or set window.__PHI_STOCK_MEDIA_KEYS
   * before this script runs). */
  var media = window.__PHI_STOCK_MEDIA_KEYS ? {
    VK_PLAY: 415, VK_STOP: 413, VK_REWIND: 412, VK_FAST_FWD: 417
  } : {
    VK_PLAY: 250, VK_STOP: 178, VK_REWIND: 227, VK_FAST_FWD: 228
  };
  var VK = {
    VK_0: 48, VK_1: 49, VK_2: 50, VK_3: 51, VK_4: 52,
    VK_5: 53, VK_6: 54, VK_7: 55, VK_8: 56, VK_9: 57,
    VK_BACK: 8, VK_ENTER: 13, VK_SPACE: 32,
    VK_LEFT: 37, VK_UP: 38, VK_RIGHT: 39, VK_DOWN: 40,
    VK_RED: 403, VK_GREEN: 404, VK_YELLOW: 405, VK_BLUE: 406,
    VK_PAUSE: 19, VK_RECORD: 416
  };
  Object.keys(media).forEach(function (k) { VK[k] = media[k]; });
  Object.keys(VK).forEach(function (k) {
    try { if (window[k] === undefined) window[k] = VK[k]; } catch (e) {}
  });

  /* PHI's core builds a TextToSpeak object at start-up, which constructs
   * SpeechSynthesisUtterance unguarded. WPE here is built without
   * ENABLE_SPEECH_SYNTHESIS, so provide a silent stub. */
  if (typeof window.SpeechSynthesisUtterance === 'undefined') {
    window.SpeechSynthesisUtterance = function (text) {
      this.text = text || '';
      this.lang = '';
      this.voice = null;
      this.volume = 1;
      this.rate = 1;
      this.pitch = 1;
      this.onstart = null;
      this.onend = null;
      this.onerror = null;
      this.onpause = null;
      this.onresume = null;
      this.onboundary = null;
    };
  }
  if (!window.speechSynthesis) {
    var speaking = false;
    window.speechSynthesis = {
      speak: function (u) {
        if (!u) return;
        speaking = true;
        var text = String(u.text || '');
        var delay = Math.max(20, Math.min(400, text.length * 8));
        setTimeout(function () {
          speaking = false;
          try { if (typeof u.onstart === 'function') u.onstart({ type: 'start', utterance: u }); } catch (e) {}
          try { if (typeof u.onend === 'function') u.onend({ type: 'end', utterance: u }); } catch (e) {}
        }, delay);
      },
      cancel: function () { speaking = false; },
      pause: function () {},
      resume: function () {},
      getVoices: function () { return []; },
      addEventListener: function () {},
      removeEventListener: function () {}
    };
    Object.defineProperty(window.speechSynthesis, 'speaking', { get: function () { return speaking; } });
    Object.defineProperty(window.speechSynthesis, 'pending', { get: function () { return false; } });
    Object.defineProperty(window.speechSynthesis, 'paused', { get: function () { return false; } });
  }

  /* Native bridge. Queue everything until the page/manager is ready; the
   * host only needs to read JSON strings. */
  var ready = false;
  var outQueue = [];
  var listeners = new Set();
  var hostState = {
    webuiShowHide: true,
    mainWindowUrl: 'onlinelauncher',
    currentUrl: 'onlinelauncher'
  };
  function nativePost(payload) {
    var text = JSON.stringify(payload);
    try {
      if (window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.phiHost) {
        window.webkit.messageHandlers.phiHost.postMessage(text);
        return;
      }
    } catch (e) {}
    outQueue.push(text);
  }
  window.__phiHostReady = function () {
    ready = true;
    var q = outQueue; outQueue = [];
    q.forEach(function (t) {
      try { window.webkit.messageHandlers.phiHost.postMessage(t); } catch (e) {}
    });
  };
  window.__phiHostSetState = function (s) {
    if (!s) return;
    if ('webuiShowHide' in s) hostState.webuiShowHide = !!s.webuiShowHide;
    if ('mainWindowUrl' in s) hostState.mainWindowUrl = String(s.mainWindowUrl || '');
    if ('currentUrl' in s) hostState.currentUrl = String(s.currentUrl || '');
  };
  window.__phiHostDeliver = function (msg) {
    var text = (typeof msg === 'string') ? msg : JSON.stringify(msg);
    listeners.forEach(function (cb) {
      try { cb(text); } catch (e) { setTimeout(function () { throw e; }, 0); }
    });
  };

  window.omi_platform = {
    sendPlatformMessage: function (msg) {
      var text = (typeof msg === 'string') ? msg : JSON.stringify(msg);
      nativePost({ kind: 'platformMessage', message: text });
    },
    addPlatformEventListener: function (cb) {
      if (typeof cb === 'function') listeners.add(cb);
    }
  };

  window.getWebuiShowHide = function () { return hostState.webuiShowHide; };
  window.getMainWindowUrl = function () { return hostState.mainWindowUrl; };
  window.getCurrentUrl = function () { return hostState.currentUrl; };
  window.Jsplugin_set_mouse_show_hide = function (n) {
    nativePost({ kind: 'Jsplugin_set_mouse_show_hide', value: Number(n) ? 1 : 0 });
  };
  if (typeof window.Sunrise === 'undefined') {
    window.Sunrise = {
      onAction: function (action, value) {
        nativePost({ kind: 'Sunrise.onAction', action: action, value: (value === undefined ? null : value) });
      }
    };
  }
})();
