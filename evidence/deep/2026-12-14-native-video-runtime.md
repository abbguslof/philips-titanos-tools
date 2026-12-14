# 2026-12-14 replacement mainboard: native video runtime

Status: **VERIFIED on hardware** for the VP9 native pipeline, `HDR0` caps
metadata, and `rect-clip` geometry on the replacement board. **OPEN** for
HEVC, AV1, 4K, Opus/AAC, HLG, Ambilight following, and decoder-ownership
contention.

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

## Limits

- VP9 640×360 and the `HDR0`/`rect-clip` properties are verified. HEVC, AV1,
  4K, HLG, Opus/AAC, and Ambilight following are untested.
- Decoder ownership contention with the stock home/`omi_worker` was not
  tested; `omi_worker` held `/dev/video11` during the smoke test.
- The harness uses the stock GStreamer 1.18 ABI through `dlsym`; it is a lab
  tool, not an installer or a replacement media stack.
- No boot-chain, boot-area, partition, or SELinux policy change was made.
