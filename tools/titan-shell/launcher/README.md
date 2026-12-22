# Example launcher (proof of concept)

A home screen for the TV that is only a web page: plain HTML and JavaScript,
no framework, no build step, no animation, nothing loaded from the network.
It shows what a page can do on top of `titan-render`; take it apart for your
own.

![Home](home.png)

- **Home:** a row of your apps. Netflix, YouTube, Prime Video and Disney+ are
  the TV's own apps; the rest are web apps that open in the WPE engine.
- **Add apps:** the Titan OS app catalogue. OK adds an app to Home or removes
  it. Channel up/down jumps to the next letter. Nothing is installed: the
  choice is kept in the page's localStorage.
- **TV settings:** picture, sound, Ambilight and the sleep timer, 13 in all,
  changed with left and right and read back from the TV.

Status: **VERIFIED** on a `50PUS7810/12` (`TPN256E`, firmware
`V056.010.035.001`) with WPE WebKit 2.52.6: used with the remote as the TV's
home screen on 2026-12-22. **OPEN** on every other model.

It needs `titan-render`, the Home hook and the settings script; how to install
them and the messages the page uses are in `docs/guides/custom-launcher.md`.
Copy this folder to the TV and name its `index.html` in `demo1.conf`. It also
opens in a desktop browser, where keys work but nothing starts.

Files: `index.html` (styles), `launcher.js` (everything it does), `apps.js`
(the catalogue: names and public addresses only), and `make-apps.py`, which
makes `apps.js` from a catalogue saved by
[Cactarium](https://github.com/pedramteymoori/cactarium):
`make-apps.py titan-catalog.json > apps.js`.

Known limits: about 20 of the 282 web apps tried did not finish loading or
drew almost nothing; most were only loaded, not used. Apps that need PlayReady
cannot play protected video.
