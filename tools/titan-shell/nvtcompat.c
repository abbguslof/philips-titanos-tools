/* Compatibility shim for loading the TV's vendor GStreamer plugins (built against a
 * patched GStreamer 1.18.3) into a stock GStreamer 1.22 runtime.
 * gst_video_decoder_new_frame() is a vendor addition used only by the image decoder. */
#include <stdio.h>
void *gst_video_decoder_new_frame(void *decoder) {
    (void)decoder;
    fprintf(stderr, "[nvtcompat] gst_video_decoder_new_frame is not available in this runtime\n");
    return NULL;
}
