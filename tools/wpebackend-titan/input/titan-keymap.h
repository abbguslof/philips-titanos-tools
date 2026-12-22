/* The TV remote's keys, as the platform delivers them (DirectFB key symbols
 * from libdev.so's gstaDEV_TPVPhilipsRC6_Key_To_custom_map), mapped to libwpe
 * keysyms for wpe_view_backend_dispatch_keyboard_event. */
#ifndef TITAN_KEYMAP_H
#define TITAN_KEYMAP_H

#include <stdbool.h>
#include <stdint.h>

struct titan_key {
    uint32_t keysym;            /* WPE_KEY_*, 0 if the button has no WPE equivalent */
    uint32_t hardware_key_code; /* XKB code (evdev + 8) so WebKit can fill event.code; 0 if none */
    const char *name;           /* the remote's label from the vendor table */
};

/* Returns false for a symbol the remote does not send. */
bool titan_keymap_lookup(uint32_t dfb_key_symbol, struct titan_key *out);

#endif /* TITAN_KEYMAP_H */
