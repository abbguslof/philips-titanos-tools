/* Stand-in for libsoup-2.4.so.1, only so that the TV's libgstnvtsink.so can be loaded next to WPE
 * builds that use libsoup 3 (the real 2.4 and 3 refuse to share a process).
 *
 * The sink imports eleven libsoup functions for web requests of its own, which are not needed to
 * show frames that WebKit hands over.  Each stand-in logs its name and returns NULL/0, so any such
 * request fails visibly. */
#include <stdio.h>

#define STUB(name) \
    void *name(void); \
    void *name(void) { fprintf(stderr, "[soup2-stub] " #name " called; web requests are not available here\n"); return NULL; }

STUB(soup_message_get_https_status)
STUB(soup_message_get_uri)
STUB(soup_message_headers_get_one)
STUB(soup_message_new)
STUB(soup_message_set_flags)
STUB(soup_session_new)
STUB(soup_session_queue_message)
STUB(soup_session_send_message)
STUB(soup_uri_free)
STUB(soup_uri_new_with_base)
STUB(soup_uri_to_string)
