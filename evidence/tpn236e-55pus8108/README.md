# 55PUS8108/12 hardware and offline observations

External hardware observations on `TPN236E_V236.006.169.001`, 16 November to
4 December 2026. The hardware tables summarize selected fields from the
owner's recorded tests.

| Test | Recorded result | Status |
| :--- | :--- | :--- |
| Browser player, first completed playback | H.264, 12 s, 1280 × 720, 360 frames, 0 dropped, no player error | REPORTED |
| Nuvio web player, first completed playback | Same clip, 360 frames, 0 dropped, no player error | REPORTED |
| USB insertion, then separate browser-restart check | 5 TCP timeouts on 7788 after insertion. At the restart check, 1926 accepted TCP while 7001, 7788 and 9222 timed out. | TESTED-NEGATIVE for browser debug in those checks |
| USB cold boot and browser reopening | 48 TCP timeouts on 7788 followed by one successful connection. Version metadata returned HTTP 200, Chrome/92.0.4515.159 and protocol 1.3. | REPORTED |
| USB removed, cold boot, browser reopened | 7001, 7788 and 9222 timed out. JointSpace returned HTTP 200 and API version 6.1.0. | TESTED-NEGATIVE for browser debug in this check |

Timeout describes the result at the observing client. The tests did not
distinguish filtering from an absent listener. The successful response
identified a browser service. The later boot observation below has a separate device record.

## Later hardware observations

| Date (UTC) | Observation | Scope |
| :--- | :--- | :--- |
| 19 Nov | An initial system query timed out. After three wake datagrams, JointSpace returned HTTP 200, matching model and firmware, API 6.1.0. | REPORTED network response. The screen state was unobserved. |
| 20 Nov | The device returned USB mount `/media/sdb1`. Two existence queries returned false for `/media/sda1` and its HAL log. In a separate run, all five expected diagnostic outputs returned read errors. | REPORTED mount snapshot. TESTED-NEGATIVE for readable output in that run. |
| 21 Nov | Two reads of the same post-boot result matched in SHA-256. The retained 957 bytes contain `Name: rcS`, `PPid: 1`, UID and GID tuples each `0 0 0 0`, and `system_u:system_r:initrc_t`. | REPORTED one privileged boot execution. The framework process was not sampled. |
| 21 Nov, 13:00 and 15:18 UTC | Each authenticated fixed command exited 0. Both process records returned four zero UID fields and four zero GID fields. Each links to its own post-boot model/firmware observation. | REPORTED on two separately prepared sessions. Interactive terminal access remains OPEN. |
| 21 Nov, 15:19 UTC | A 2,456-byte owner-built ARM diagnostic in the second session reported UID 0 and kernel 4.19.261. Process exit 0. Follow-up check found the temporary file absent. | REPORTED native execution on the TV. |
| 21–22 Nov | Four user-area segments totalled 3,959,422,976 bytes. Both hardware boot areas were 2,097,152 bytes each. Hashes matched across two saved copies. The kernel returned an RPMB size multiplier of 4 (512 KiB). | REPORTED capture and geometry. RPMB contents, point-in-time consistency and device restoration remain unverified. |

## Offline comparisons on 24–25 November

| Source | Selected result | Scope |
| :--- | :--- | :--- |
| `TPN23.6E LA` manual `3122 785 21878` (2024-06-07) | The cover lists `55PUS8108/12`. Section 9.8 B (p. 100) covers 81x8 with `715GD542M`. | VERIFIED in the manual. Fitted board revision OPEN. |
| Saved eMMC image | An 8,157-byte span containing the model, board ID and board name matched a model template exactly. | VERIFIED offline. The fitted board revision remains OPEN. |
| ARM VM consoles, same display probe | Missing interpreter: exit 127. With musl alone: missing zlib, exit 127. With musl and zlib: completed enumeration, zero display devices, exit 2. | VERIFIED in a generic Linux 6.6 VM. Display on the TV remains OPEN. |

## Passive boot observation on 4 December

| Source | Observation | Scope |
| :--- | :--- | :--- |
| Receive-only SERV.U recording from one restart | One contiguous span of 2,576 nonzero bytes in a 30,418-byte snapshot contained Novatek XBoot output followed by timestamped early Linux messages. | REPORTED on the 55PUS8108/12. The recording establishes that this boot reached early kernel initialisation. |
| Owner observation after the same restart | The normal TV menu responded to the remote. | REPORTED by the owner separately from the serial recording. |

## Live process observations on 23 December 2026

**REPORTED** by the owner on `55PUS8108/12` FZ1A,
`TPN236E_V236.006.169.001`. These are selected fields from a saved
TV capture, checked offline against its capture-journal digest.
The process name and executable path belonged to the same recorded PID.

| Process name (`comm`) | Executable in the record | SELinux context |
| :--- | :--- | :--- |
| `framework-daemo` | `/mtd_apexe/board/mframework/tvfw/core/framework-daemon` | `system_u:system_r:appmgr_t` |
| `cmd_daemon` | `/mtd_apexe/board/cmd_daemon` | `system_u:system_r:appmgr_t` |
| `nbrowser` | `/mtd_apexe/board/com.nvt.opera/bin/nbrowser` | `system_u:system_r:nvtopera_t` |

The framework entry in the shipped INI is named `idtv`; its recorded
runtime domain was `appmgr_t`. Process names, INI entries and domains must
be distinguished when comparing models. These observations apply to the
sampled processes in one session.

Private source capture SHA-256:
`35f4352d576cf2355e589aab6235b2411c4bbe083a36ad378b3bbfdc2b421354`.
The capture and process IDs are not published.

## Live library metadata on 23 December 2026

**REPORTED** on the same model and firmware, in a separate metadata capture.
The kernel returned `4.19.261-g1a4f6b0b3890` and `aarch64`.
Seven fixed library files passed the reader's ELF32 ARM checks and matched
the archived candidate Build-IDs. Three selected identities follow.

| File read on the TV | GNU Build-ID |
| :--- | :--- |
| `/lib/ld-2.30.so` | `5bd671a705b34c19eb41a14a25c6ae40a1f538fe` |
| `/lib/libc-2.30.so` | `6e7c7cc3702995a702fc590b3ca5a234c44c2380` |
| `/mtd_apexe/board/lib/libwayland-client.so.0.3.0` | `e985acc7e3f9dec6f9868cdacbb591e0a39e7507` |

The other four matches were `libffi.so.7`, `libgcc_s.so.1`,
`libpthread.so.0` and `libz.so.1`. These comparisons identify available
files. The loader search path and the libraries selected by a future
application were not measured. These file reads did not test Wayland.
A later connection probe is [recorded below](#wayland-connection-and-output-metadata-on-28-december-2026).
Rendering and display output remain **OPEN**.

Private source capture SHA-256:
`5d026209a434d97d3151bd3ac018234d579168596b891ed388264d4392e55a02`.
Only this summary and selected identifiers are published.

## Wayland connection and output metadata on 28 December 2026

**REPORTED** on `55PUS8108/12` FZ1A, `TPN236E_V236.006.169.001`.
A process metadata reader and a separate prepared UID-0 Wayland probe ran
in the same TV boot. The saved socket-peer PID and UID/GID matched the
stable Weston process record. The final boot identity matched the session.

| Measurement | Recorded result |
| :--- | :--- |
| Compositor process | Weston, UID/GID 121, SELinux domain `appmgr_t` |
| Connection | `/tmp/wayland-0`; peer matched the sampled Weston process |
| Advertised interfaces | `wl_compositor` v4, `wl_shm` v1, `xdg_wm_base` v1, `wl_output` v3 |
| Output count | One `wl_output` |
| CURRENT mode | 1920 × 1080; refresh 60,000 mHz (60 Hz) |
| Scale and transform | Scale 1; transform 0 |
| Probe completion | Exit 0; output metadata only |

The process scan completed, although the separate log scan found no known
mode token. The mode above comes from Wayland protocol events. This
observation establishes a connection and reported output properties for
the prepared probe. Access from an ordinary app, the stock loader search
path, buffer rendering, visible output and mapping to the internal panel
remain **OPEN**. It does not establish the physical panel resolution.

The library Build-IDs recorded on 23 December came from a different boot;
they do not identify the libraries loaded by this probe.

The private source captures were checked against the saved archive manifest.

| Source | Bytes | SHA-256 |
| :--- | ---: | :--- |
| Process/socket metadata | 855 | `303e3b1e6c70b403d09788b0b12a4acbf08c979408e4772416b49e555ef1f353` |
| Wayland probe output | 1,807 | `3fe0c1d7a0a50904c1783cf9fe80ea5ba97ea3768ebebd9e57d8fb0be0c63b25` |

Only selected measurements and hashes are published. Raw captures,
process IDs and boot identifiers remain private.
