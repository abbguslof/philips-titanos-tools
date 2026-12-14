# 2026-12-14 replacement mainboard: native video runtime

Status: **VERIFIED on hardware** for the VP9, HEVC, AV1, and 4K VP9/AV1/HEVC
native video pipelines, including 4K60/4K120 HEVC decode, `HDR0` caps metadata
(PQ and HLG), `rect-clip` geometry, Opus hardware audio, concurrent
decoder-slot fallback, and browser-plus-native concurrent playback.
**OBSERVED** for the AAC output gap across raw/ADTS/framed inputs. **OPEN** for
Ambilight following, physical 4K60/4K120 panel cadence, the panel HLG badge,
and a foreground/media-lock policy.

Target: Philips `55PUS8000/12`, chassis `TPA256E` / `TPN256E`, Novatek NT72690,
firmware `TPN256E_V056.002.236.191`, kernel `6.1.124-gd063554eebf5-ab6`.

The stock image has GStreamer 1.18.3.0 plugins and libraries but no
`gst-launch-1.0` or `gst-inspect-1.0`. `tools/gst_harness.c` resolves the small
GStreamer/GObject ABI with `dlsym` and was built for armhf with Zig 0.17.1.

## Pipeline

Environment from the running `omi_worker` / `nbrowser`:

```text
LD_LIBRARY_PATH=/mtd_apexe/board/lib/libs:/mtd_apexe/board/lib:
  /mtd_apexe/board/lib/gstreamer:/mtd_apexe/board/lib/gstreamer/gstreamer-1.0:
  /mtd_apexe/board/lib/gstreamer/gstreamer-1.0_ext:...
GST_PLUGIN_PATH_1_0=/mtd_apexe/board/lib/gstreamer/gstreamer-1.0:/mtd_apexe/board/lib/gstreamer/gstreamer-1.0_ext
GST_OMX_CONFIG_DIR=/mtd_apexe/board
GST_PLUGIN_SCANNER=/mtd_apexe/board/lib/gstreamer/libexec/gstreamer-1.0/gst-plugin-scanner
GST_REGISTRY_1_0=/tmp/gst-registry-harness.bin
OMX_DISABLE_MMAP=1; OMX_AUD_OUPUT_BUFFER_SIZE=81760
GST_TIZEN3_MM=yes; GST_ONLY_DISABLE_DOLBYVISION=yes
```

Registry elements found: `omx_nvt_video_dec`, `omx_nvt_audio_dec`,
`omx_nvt_image_dec`, `omx_nvt_heif_dec`, `nvtvideosink`, `nvtcompresssink`,
`nvtsubtitledec`, and `avdemux_matroska_webm`. The decoder and sink property
lists include `rect-clip` (gpointer), `rect-clip-trigger` (gboolean),
`rect-geometry` (gpointer), `immediate-rect-clip`, `display-dual`,
`will-set-pic-mode`, and `decoder-handle`.

A local 3 s 640×360 VP9 WebM decoded and rendered through:

```text
filesrc location=/tmp/vp9.webm ! avdemux_matroska_webm !
  omx_nvt_video_dec ! nvtvideosink name=sink
```

The decoder opened `/dev/video10` (non-blocking V4L2), selected
`OMX_VIDEO_CodingVP9`, and the sink rendered the frames. `set_state PLAYING`
returned 2 (ASYNC), `get_state` returned 1 (SUCCESS) with state 4 (PLAYING).
The `Empty caps` warning at negotiate is printed before caps are logged and did
not stop decode. `set_dolby_info` logged that no Dolby module exists.

## HDR0 metadata

The decoder reads `hdr_data` and `webm_hdr_data` from the input caps as boxed
`GstBuffer` values. A 48-byte `HDR0` payload was injected through a
`capsfilter`:

```text
video/x-vp9, hdr_data=(buffer)28000000010910090100e803900100000100a81b680ba406221f1e05cc01370cda0c0000809698003200000048445230
```

The caps string reached `omx_nvt_video_dec` with the buffer intact. Runtime log
lines:

```text
get sdp color(9, 16, 9).
v4l2_mastering_display_colour_volume (7080) (7970) (10000000) (50) (3127) (3290)
HSize:360, VSize:640, decType:0, colour_primaries:9, transfer_characteristics:16, matrix_coeffs:9
```

A control run with `colorimetry=(string)bt2020-10` and no `hdr_data` produced no
`sdp colour_desc`/`sdp colour_volume` events and `nvt_set_pq` reported
`colour_primaries:0, transfer_characteristics:0, matrix_coeffs:0`. This matches
the external finding that the WebM colour description alone is insufficient.

The mastering volume print shows `(7080) (7970) (10000000) (50) (3127) (3290)`
for the payload above; the exact chroma word packing needs a dedicated layout
test before treating those numbers as a field mapping.

## Rect-clip

`tools/gst_harness.c` sets the sink `rect-clip` pointer property to eight
`int32` values and raises `rect-clip-trigger`. With
`HARNESS_RECT_CLIP=100,80,440,260,0,0,640,360`, the sink `rect-geometry`
readback returned:

```text
geom ints: 100 80 440 260 0 0 640 360
```

The same values were accepted together with the HDR0 caps in one pipeline.
No visual geometry measurement or Ambilight-follow check was made.

## Codec matrix

Each input used `avdemux_matroska_webm ! omx_nvt_video_dec ! nvtvideosink`;
all reached `state=4` and `rc=0`.

| Input | Caps / OMX | Decoder open | Output log |
| :--- | :--- | :--- | :--- |
| VP9 640×360 30 fps | `video/x-vp9` / `OMX_VIDEO_CodingVP9` | `/dev/video10` | `HSize:360, VSize:640`, `VOMX VIDEODISPLAY` |
| HEVC 640×360 15 fps | `video/x-h265` / `OMX_VIDEO_CodingHEVC` | `/dev/video10` | `HSize:360, VSize:640`, `VOMX VIDEODISPLAY` |
| AV1 320×240 15 fps | `video/av1` / `OMX_VIDEO_CodingAV1` | `/dev/video10` | `HSize:240, VSize:320`, `VOMX VIDEODISPLAY` |
| HEVC 3840×2160 10 fps | `video/x-h265` / `OMX_VIDEO_CodingHEVC` | `/dev/video10` | `HSize:2160, VSize:3840`, `VOMX VIDEODISPLAY` |
| VP9 3840×2160 10 fps | `video/x-vp9` / `OMX_VIDEO_CodingVP9` | `/dev/video10` | `HSize:2160, VSize:3840`, `VOMX VIDEODISPLAY` |
| AV1 3840×2160 10 fps | `video/av1` / `OMX_VIDEO_CodingAV1` | `/dev/video10` | `HSize:2160, VSize:3840`, `VOMX VIDEODISPLAY` |
| HEVC 3840×2160 60 fps | `video/x-h265` / `OMX_VIDEO_CodingHEVC` | `/dev/video10` | `HSize:2160, VSize:3840`, `decoded=30 dropped=0` |
| HEVC 3840×2160 120 fps | `video/x-h265` / `OMX_VIDEO_CodingHEVC` | `/dev/video10` | `HSize:2160, VSize:3840`, `decoded=30 dropped=0` |

AV1 decoded with the stock `codec_data` from the WebM sample; `nvt_set_pq`
reported `colour_primaries:2, transfer_characteristics:2, matrix_coeffs:2` for
those samples. All four 4K caps opened and rendered; the 60/120 fps HEVC samples
decoded 30/30 frames with zero dropped at the decoder stats (physical panel
cadence was not measured).

## HLG and AV1 HDR0

- HLG HDR0 (bytes 5/6/7 = 9/18/9) produced `get sdp color(9, 18, 9)` and
  `nvt_set_pq` reported `colour_primaries:9, transfer_characteristics:18,
  matrix_coeffs:9`, with the same mastering-volume event. The panel badge
  (HDR vs HLG) was not visually checked.
- AV1 with the PQ HDR0 payload produced `OMX_VIDEO_CodingAV1`, `get sdp
  color(9, 16, 9)`, and `colour_primaries:9, transfer_characteristics:16,
  matrix_coeffs:9`.

## Audio

- **Opus**: `audio/x-opus, rate=48000, channels=1` selected
  `OMX_AUDIO_CodingOPUS`; `nvtcompresssink` configured `SampleRate=48000
  Channel=2 bpf=4`, received frames, reached `READY_TO_RUNNING`, and logged
  `compresssink eos !time:846 ms, state:2`. `volume=0.0` was set on the sink.
- **AAC-LC**: `audio/mpeg, mpegversion=4, profile=lc` selected
  `OMX_AUDIO_CodingHEAAC`; the decoder produced an initial frame, then
  `gst_audio_decoder_drain: still 48 frames left after draining` and
  `compresssink eos !time:0 ms, state:1`. This reproduces the external finding
  that the hardware AAC path does not deliver sustained output in this
  pipeline; Opus works.
- AAC variants tested to rule out framing/container: Matroska raw AAC, ADTS via
  `avdemux_aac`, and Matroska with `capsfilter caps="audio/mpeg,framed=true"`
  all selected `OMX_AUDIO_CodingHEAAC`, emitted one initial frame, and drained
  with 48 frames left (47 for ADTS) and `compresssink eos !time:0 ms, state:1`.
  The gap is in the OMX AAC path, not the input container or framing field.
- Both audio runs logged repeated `Can't copy metadata because input buffers
  disappeared` warnings from the GStreamer audio decoder base class; these were
  non-fatal for Opus.

## Decoder contention

Before the test, `framework-daemon` held `/dev/video10` (and `/dev/video24`),
while no `omi_worker` held the decoder at that moment. Two concurrent
`omx_nvt_video_dec` pipelines were started (VP9 long sample first, HEVC second).
Both returned `rc=0` and reached `state=4`. The second pipeline logged:

```text
[vdec_open]open [/dev/video10] ... libret(-1)
[vdec_open] open device(0)mfcCnt(0) fail, errno(9)(Bad file descriptor)
[vdec_open]open [/dev/video11] ... libret(0)
```

Both logged `VOMX VIDEODISPLAY`. No hard failure or media lock was observed in
this two-pipeline test; `omi_worker` home-ad ownership, foreground state, and
a single media-lock policy still need a dedicated test.

A browser-plus-native concurrency check then played the VP9 WebM in the
resident browser and ran the 4K60 HEVC native pipeline at the same time.
`framework-daemon` held `/dev/video10` and `omi_worker` held `/dev/video11`
while both played. The native pipeline still decoded 30/30 frames (`dropped=0`)
and the browser `currentTime` advanced from 1.27 s to 2.38 s. No hard failure
was observed; deciding on a single media-lock/foreground policy remains a
product decision.

The HLG panel badge was not read: the OSD framebuffer devices read as zero in
this environment, so the HLG event fields are verified while the on-screen
label remains unmeasured.

## Ambilight following

Not measured. `/6/ambilight/topology`, `/6/ambilight/processed`, and
`/6/ambilight/mode` on `https://<TV_IP>:1926` returned `401 Unauthorized` with
a Digest challenge, and no pairing credentials are present on the workstation.
The `http://<TV_IP>:1925/6/ambilight/currentconfiguration` probe returned `403`.
A paired/telemetry session or a visual measurement is needed.

## Limits

- VP9, HEVC, AV1, 4K VP9/AV1/HEVC (including 4K60/4K120 HEVC decode), HDR0
  (PQ/HLG), rect-clip, and Opus are verified. Physical 4K60/4K120 cadence, HLG
  panel badge, AAC sustained output, and Ambilight following remain open.
- The two-pipeline and browser-plus-native tests showed `/dev/video10` →
  `/dev/video11` fallback and no hard failure. A foreground/media-lock policy
  remains a product decision.
- The harness uses the stock GStreamer 1.18 ABI through `dlsym`; it is a lab
  tool, not an installer or a replacement media stack.
- No boot-chain, boot-area, partition, or SELinux policy change was made.
