/* open_cdm_adapter.h — GStreamer-aware OpenCDM extensions expected by
 * WPE WebKit 2.42.5's CDMProxyThunder / WebKitThunderDecryptorGStreamer.
 */

#ifndef OPEN_CDM_ADAPTER_H
#define OPEN_CDM_ADAPTER_H

#include "open_cdm.h"
#include <gst/gst.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Decrypt in place.
 *
 * dataBuffer        — GStreamer buffer holding the CENC-encrypted sample;
 *                     mapped READ_WRITE by the shim and decrypted in place.
 * subsamplesBuffer  — numSubsamples × 6 bytes, big-endian
 *                     uint16 clear + uint32 protected per subsample
 *                     (qtdemux CENC protection-meta convention).
 * numSubsamples     — number of subsamples.
 * ivBuffer          — CENC IV. Widevine requires 16 bytes; 8-byte CENC IVs
 *                     are zero-padded by the shim.
 * keyIDBuffer       — CENC key id to look up in the session.
 * initWithLast15    — 1 if the CBC pattern starts with 15 clear bytes (cbcs
 *                     subsample encryption mode); 0 for plain CTR. WPE's
 *                     parameter is named differently; this follows the
 *                     Thunder original.
 */
OpenCDMError opencdm_gstreamer_session_decrypt(OpenCDMSession* session,
                                               GstBuffer* dataBuffer,
                                               GstBuffer* subsamplesBuffer,
                                               const uint32_t numSubsamples,
                                               GstBuffer* ivBuffer,
                                               GstBuffer* keyIDBuffer,
                                               uint32_t initWithLast15);

#ifdef __cplusplus
}
#endif

#endif /* OPEN_CDM_ADAPTER_H */
