# Example launcher (proof of concept)

A home screen for the TV that is only a web page: plain HTML and JavaScript
with no framework, no build step, no animation, and no network fetch. Its look
is inspired by [CleanYourTV](https://github.com/Gathin23/cleanyourtv); the code
is written from scratch. It shows what a page can do on top of `titan-render`;
take it apart for your own.

![Home](home.png)

- **Home:** your apps, seven in a row; channel up/down moves the selected one.
  Netflix, YouTube, Prime Video, and Disney+ are the TV's own apps; the rest
  are web apps that open in the WPE engine.
- **Add apps:** the Titan OS app catalogue. OK adds an app to Home or removes
  it. Channel up/down jumps to the next letter. Nothing is installed: the
  choice is kept in the page's localStorage.
- **TV settings:** up to 58, in sections, changed with left and right and read
  back from the TV. Settings the TV does not report are hidden; a set without
  Ambilight has no Ambilight section.

Status: **REPORTED** (used with the remote as the home screen on one
`50PUS7810/12`, `TPN256E`, firmware `V056.010.035.001`, with WPE WebKit 2.52.6
on 2026-12-22; not independently reproduced by this repo's maintainer).
**OPEN** on every other model.

It needs `titan-render`, the Home hook, and the settings script.
[`docs/guides/custom-launcher.md`](https://github.com/abbguslof/philips-titanos-tools/blob/main/docs/guides/custom-launcher.md)
explains how to install them and which messages the page uses. Copy this folder
to the TV and name its `index.html` in `demo1.conf`. It also opens in a desktop
browser, where keys work but nothing starts.

For a ready-made local home, phone remote, and Apple Home from the same
maintainer, see [FreeTitan](https://github.com/abbguslof/freetitan). This folder
stays a reference page for your own launcher or a different design.

**Logos:** tiles show names on coloured backgrounds. To show logos, put one
picture per app code in a folder and run `make-icons.py LOGO_FOLDER .` (needs
Pillow). It creates `icons/` and `icons.js`. Logos belong to their owners and
are not included, so the page logs one missing file (`icons.js`) without them.

**Speed** on the TV, measured hidden at 1280x720: first picture after 0.3 s, a
key press handled in 3-6 ms, about 60 frames/s moving sideways, and 46-50 while
holding Down in the list, with logos. Sliding tiles dropped frames in every
tested version, so nothing slides.

Files: `index.html` (styles), `launcher.js` (behaviour), `apps.js` (catalogue:
names and public addresses only), and `make-apps.py`, which builds `apps.js`
from a catalogue saved by [Cactarium](https://github.com/pedramteymoori/cactarium):
`make-apps.py titan-catalog.json > apps.js`. The font is
[Outfit](https://github.com/Outfitio/Outfit-Fonts), under the SIL Open Font
License (`outfit-OFL.txt`; see also `THIRD_PARTY_NOTICES.md`).

Known limits: about 20 of the 282 tested web apps did not finish loading or
drew almost nothing. Most were only loaded, not used. Apps that need PlayReady
cannot play protected video.
