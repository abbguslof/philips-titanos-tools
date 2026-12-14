# 61 — Novatek native video: HDR0, rect-clip, decoder ownership

Date: 2026-12-14

Status: **REPORTED** (external hardware, `55PUS9050/12`, chassis `TPN258E`,
Novatek `NT72676`, firmware `058.010.032.001`); **VERIFIED** (static in the
extracted lab `ap0`, `TPA256E_V056.002.236.191`, and partial runtime browser
VP9 playback on the replacement lab board 2026-12-14); **OPEN** (native `HDR0`,
`rect-clip`, audio, and decoder-ownership runtime).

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

A partial runtime smoke test on the replacement lab board (2026-12-14) played a
local 3 s 640×360 VP9 WebM in the resident browser: `canPlayType` returned
`probably`, `readyState` reached `4`, `videoWidth`/`videoHeight` were
`640`/`360`, and `currentTime` advanced and looped. The TV has no
`gst-launch-1.0` or `gst-inspect-1.0` binary, so the native `HDR0` metadata
path, `rect-clip`, Opus/AAC, and decoder ownership were not exercised. See
[baseline evidence](../../evidence/deep/2026-12-14-replacement-baseline.md).

## 4. Limits

- The external observations come from one `TPN258E`/`NT72676` unit; the lab
  checks are static matches plus browser VP9 playback. Other models and
  firmware may change plugin paths, caps, or SELinux rules. Qualify before
  relying on them.
- The 48-byte HDR0 structure and decoder events are described from offline
  disassembly and runtime tests; field scaling and HLG rendering still need
  confirmation.
- The lab has no standalone GStreamer CLI; a native pipeline harness is still
  needed for HDR0, rect-clip, audio, and decoder-ownership checks. Browser VP9
  playback does not prove the OMX path.
- This is not a DRM path and should not replace the stock DRM/media pipeline for
  protected content.

## References

- [Novatek NAM generic shortcut launch](60-nam-generic-shortcut-local-launch-2026-12-14.md)
- [2026-12-14 replacement board baseline](../../evidence/deep/2026-12-14-replacement-baseline.md)
- [Kernel, module, and hardware control surfaces](16-kernel-and-hardware-control.md)
- [Control surfaces](19-phase-b-control-surfaces-2026-11-09.md)
- [NDAL V4L2 reset path](32-ndal-v4l2-reset-2026-11-14.md)
