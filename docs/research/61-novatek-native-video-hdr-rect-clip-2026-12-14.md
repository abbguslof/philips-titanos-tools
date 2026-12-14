# 61 — Novatek native video: HDR0, rect-clip, decoder ownership

Date: 2026-12-14

Status: **REPORTED** (external hardware, `55PUS9050/12`, chassis `TPN258E`,
Novatek `NT72676`, firmware `058.010.032.001`); **VERIFIED** (static in the
extracted lab `ap0`, `TPA256E_V056.002.236.191`, and runtime on the replacement
lab board 2026-12-14 for VP9/HEVC/AV1/4K VP9/AV1/HEVC decode including
4K60/4K120 HEVC, `HDR0` PQ/HLG metadata, `rect-clip` geometry readback, Opus
hardware audio, concurrent decoder-slot fallback, and browser-plus-native
playback); **OPEN** (AAC sustained output, physical 4K60/4K120 cadence, HLG
panel badge, Ambilight following, and foreground/media-lock policy).

## 1. Verdict

The firmware exposes a native Novatek video path through GStreamer OMX
(`omx_nvt_video_dec`), the video sink (`nvtvideosink`), and the audio sink
(`nvtcompresssink`). The reporting unit demonstrates hardware VP9/Opus, HEVC,
and AV1 Main 8-bit decoding, HDR10 signalling through a 48-byte `HDR0` buffer
on the decoder caps, and window/crop control through `rect-clip`. The findings
are reported on `058.010.032.001`; matching strings and caps are present in the
lab `056.002.236.191` artifacts, but runtime qualification on the lab is open.

## 2. Observed pipeline facts

- **No NPC reservation for the native plane.** The reporting unit played VP9
  and HEVC without reserving NPC resources `1/2/4/8`; reserving first blocked
  playback when a browser window was already open. The existing video plane is
  unmasked after roughly one second of decoded media and re-masked before stop.
- **Codec coverage.** Decoder caps in `gstomx.conf` include VP9 and AV1 up to
  4096×2176, H.264 up to 4096×2304, and HEVC; AV1 Main 8-bit test patterns
  decoded at 1080p30, 4K60, and 4K120. Physical panel cadence was not measured.
- **HDR0 is required for HDR mode.** Passing the WebM colour description alone
  is insufficient. Opera's MSE path builds a 48-byte `hdr_data` buffer for VP9
  and AV1; the decoder reads `hdr_data` and `webm_hdr_data`; `nvtvideosink`
  forwards the colour description and mastering volume to `nvt_set_HDR_Info`.
  PQ showed the HDR badge; HLG was passed but the TV labelled it HDR rather
  than HLG.
- **HDR0 layout (48 bytes).** Bytes 0–3: payload size `0x28` (little-endian
  u32); byte 4: colour description present; bytes 5/6/7: H.273 colour
  primaries/transfer/matrix; byte 8: light level present; bytes 10/12: MaxCLL
  and MaxFALL (u16); byte 16: mastering volume present; bytes 18–28: primary
  and white-point coordinates; bytes 36/40: mastering max/min luminance (u32);
  bytes 44–47: tag `HDR0` (`0x30524448`). Chromaticity/luminance scaling is an
  inference from the code path and still needs confirmation.
- **Window and crop.** `rect-clip` accepts eight `int32` values:
  `video_x`, `video_y`, `video_w`, `video_h` in panel pixels, then
  `clip_x`, `clip_y`, `clip_w`, `clip_h` in source pixels. Apply with
  `rect-clip-trigger=TRUE`. The sink also exposes `immediate-rect-clip`,
  `display-dual`, and `will-set-pic-mode`. Picture-in-picture and window
  positioning worked on the reporting unit; Ambilight followed the native plane.
- **Audio.** Opus decode worked. The hardware AAC decoder accepted frames but
  produced no output in the tested HLS path, so AAC was transcoded to Opus.
  Seeking resets the pipeline and starts video at the preceding keyframe; audio
  needs about 106 ms of Opus preroll to stay aligned.
- **Decoder ownership.** `omi_worker` from the stock home can hold
  `/dev/video10` with home ads when the TV is idle. `generic=1` does not prove
  the TV is at Home and can coexist with Netflix; a single media lock and
  foreground check are needed before taking the decoder.

## 3. Static match on the lab firmware

In the extracted `ap0` for `TPA256E_V056.002.236.191`:

- `lib/gstreamer/gstreamer-1.0/libgstnvtomx.so` contains `hdr_data`,
  `webm_hdr_data`, `video/x-vp9`, and `video/av1`.
- `lib/gstreamer/gstreamer-1.0/libgstnvtsink.so` contains `rect-clip`,
  `rect-clip-trigger`, `display-dual`, `immediate-rect-clip`, and
  `nvt_set_HDR_Info`.
- `gstomx.conf` declares `[omx_nvt_video_dec]` with AV1 and VP9 up to
  4096×2176 and H.264 up to 4096×2304.

**Runtime on the replacement board (2026-12-14).** The stock image has
GStreamer 1.18.3.0 plugins and libraries but no `gst-launch-1.0` or
`gst-inspect-1.0`; `tools/gst_harness.c` resolves the GStreamer/GObject ABI
with `dlsym`. A local 3 s 640×360 VP9 WebM decoded through
`avdemux_matroska_webm ! omx_nvt_video_dec ! nvtvideosink`: the decoder opened
`/dev/video10`, selected `OMX_VIDEO_CodingVP9`, reached state `4` (PLAYING),
and rendered frames.

- **HDR0**: a 48-byte `HDR0` buffer in the input caps `hdr_data` field was read
  by the decoder and forwarded as SDP colour events; the sink logged
  `get sdp color(9, 16, 9)` and `v4l2_mastering_display_colour_volume
  (7080) (7970) (10000000) (50) (3127) (3290)`, and `nvt_set_pq` reported
  `colour_primaries:9, transfer_characteristics:16, matrix_coeffs:9`. A
  `colorimetry=(string)bt2020-10` caps run without `hdr_data` produced no SDP
  colour events and kept the PQ colour fields at 0.
- **rect-clip**: setting `nvtvideosink` `rect-clip` to
  `100,80,440,260,0,0,640,360` and raising `rect-clip-trigger` returned the
  same eight values from `rect-geometry`. It also worked together with the
  HDR0 caps in one pipeline.

Extended runtime checks on the same board:

- **Codecs**: HEVC 640×360 (`OMX_VIDEO_CodingHEVC`), AV1 320×240
  (`OMX_VIDEO_CodingAV1`), and 4K VP9/AV1/HEVC 3840×2160 (`HSize:2160,
  VSize:3840`) all opened `/dev/video10`, rendered (`VOMX VIDEODISPLAY`), and
  reached state `4`. The 4K60 and 4K120 HEVC samples decoded 30/30 frames with
  `dropped=0`; physical panel cadence was not measured.
- **HLG**: an HDR0 payload with transfer 18 produced `get sdp color(9, 18, 9)`
  and `nvt_set_pq` reported transfer `18`. **AV1** with the PQ HDR0 payload
  produced `get sdp color(9, 16, 9)`.
- **Opus**: selected `OMX_AUDIO_CodingOPUS`, configured 48 kHz / 2 channels, and
  reached `READY_TO_RUNNING` with `compresssink eos !time:846 ms, state:2`.
- **AAC-LC**: selected `OMX_AUDIO_CodingHEAAC`, produced an initial frame, then
  `still 48 frames left after draining` and `compresssink eos !time:0 ms,
  state:1`. Raw AAC, ADTS, and `framed=true` all behaved the same (47/48 frames
  left), so the gap is in the OMX AAC path rather than the container/framing.
  Opus works.
- **Concurrent pipelines**: two `omx_nvt_video_dec` pipelines both reached
  state `4`; the second fell back from `/dev/video10` (errno 9) to
  `/dev/video11`. With browser playback active (`omi_worker` on `/dev/video11`,
  `framework-daemon` on `/dev/video10`), the native 4K60 pipeline still decoded
  30/30 frames (`dropped=0`) and browser playback continued. A foreground/media
  lock policy remains a product decision.
- **HLG badge**: the HLG event fields reach `nvt_set_pq`, but the on-screen
  HDR/HLG label could not be read; the OSD framebuffer devices read as zero.
- **Ambilight following** was not measured; `/6/ambilight/topology`,
  `/6/ambilight/processed`, and `/6/ambilight/mode` on `1926` returned `401`
  Digest challenges and no pairing credentials are present, so it needs a
  paired telemetry session or visual measurement.

Full logs, environment, and limits: [native video runtime evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-native-video-runtime.md).
A browser VP9 WebM smoke test (`canPlayType` `probably`, `readyState` `4`,
`640`×`360`, looping time) also passed; see
[baseline evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-replacement-baseline.md).

## 4. Limits

- The external observations come from one `TPN258E`/`NT72676` unit; the lab
  runtime checks cover VP9, HEVC, AV1, 4K VP9/AV1/HEVC, 4K60/4K120 HEVC decode,
  HDR0 PQ/HLG, rect-clip, Opus, and browser-plus-native concurrency. AAC
  sustained output, physical 4K60/4K120 cadence, the HLG panel badge, Ambilight
  following, and a foreground/media-lock policy remain open. Other models and
  firmware may change plugin paths, caps, or SELinux rules.
- The 48-byte HDR0 structure and decoder events are described from offline
  disassembly and runtime tests; the mastering-volume field packing and the HLG
  badge rendering still need confirmation.
- The harness uses the stock GStreamer 1.18 ABI through `dlsym`; it is a lab
  tool, not a replacement media stack.
- This is not a DRM path and should not replace the stock DRM/media pipeline for
  protected content.

## 5. Harness

[`tools/gst_harness.c`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/gst_harness.c) is a small armhf lab tool
that resolves GStreamer/GObject symbols with `dlsym`; it needs no GStreamer
headers or target sysroot. Build it with `zig cc -target arm-linux-gnueabihf`
or `arm-linux-gnueabihf-gcc`:

```sh
zig cc -target arm-linux-gnueabihf -O2 -Wall -Wextra -Werror \
  -o gst_harness tools/gst_harness.c -ldl
./gst_harness list nvt
./gst_harness props nvtvideosink
HARNESS_RECT_CLIP=100,80,440,260,0,0,640,360 \
  ./gst_harness run \
  'filesrc location=/tmp/vp9.webm ! avdemux_matroska_webm ! capsfilter caps="video/x-vp9,hdr_data=(buffer)28000000010910090100e803900100000100a81b680ba406221f1e05cc01370cda0c0000809698003200000048445230" ! omx_nvt_video_dec ! nvtvideosink name=sink' 3
```

Name the decoder `name=dec` to print `decoded-frames` and `dropped-frames` at
the end of a run.

Set the stock environment from the running `omi_worker` / `nbrowser` (see the
runtime evidence for the exact paths). The HDR0 hex above encodes payload size
`0x28`, colour primaries 9, transfer 16, matrix 9, MaxCLL 1000, MaxFALL 400,
and the `HDR0` tag.

## References

- [Novatek NAM generic shortcut launch](60-nam-generic-shortcut-local-launch-2026-12-14.md)
- [2026-12-14 native video runtime](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-native-video-runtime.md)
- [2026-12-14 replacement board baseline](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-replacement-baseline.md)
- [Kernel, module, and hardware control surfaces](16-kernel-and-hardware-control.md)
- [Control surfaces](19-phase-b-control-surfaces-2026-11-09.md)
- [NDAL V4L2 reset path](32-ndal-v4l2-reset-2026-11-14.md)
