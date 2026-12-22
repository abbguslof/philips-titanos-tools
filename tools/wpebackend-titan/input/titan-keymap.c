/* The TV remote's DirectFB key symbols mapped to libwpe keysyms.
 *
 * Symbols and labels: libdev.so gstaDEV_TPVPhilipsRC6_Key_To_custom_map
 * (live firmware, extracted_010026). Hardware codes are evdev codes + 8 (XKB),
 * which WebKit uses for event.code. Buttons with no WPE keysym keep keysym 0;
 * the shell decides what they do (NETFLIX, SOURCE, ...). */
#include "titan-keymap.h"
#include <wpe/wpe.h>
#include <stddef.h>

#define XKB(evdev) ((evdev) + 8u)

static const struct {
    uint32_t symbol;
    uint32_t keysym;
    uint32_t evdev;
    const char *name;
} map[] = {
    { 0xF00F, WPE_KEY_PowerOff, 116 /* KEY_POWER */, "POWER" },
    { 0x0030, WPE_KEY_0, 11 /* KEY_0 */, "Num 0" },
    { 0x0031, WPE_KEY_0 + 1, 2 /* KEY_1 */, "Num 1" },
    { 0x0032, WPE_KEY_0 + 2, 3, "Num 2" },
    { 0x0033, WPE_KEY_0 + 3, 4, "Num 3" },
    { 0x0034, WPE_KEY_0 + 4, 5, "Num 4" },
    { 0x0035, WPE_KEY_0 + 5, 6, "Num 5" },
    { 0x0036, WPE_KEY_0 + 6, 7, "Num 6" },
    { 0x0037, WPE_KEY_0 + 7, 8, "Num 7" },
    { 0x0038, WPE_KEY_0 + 8, 9, "Num 8" },
    { 0x0039, WPE_KEY_9, 10 /* KEY_9 */, "Num 9" },
    { 0xF048, WPE_KEY_Back, 158 /* KEY_BACK */, "RETURN" },
    { 0xF032, 0, 388 /* KEY_TEXT */, "TTX" },
    { 0xF020, WPE_KEY_Subtitle, 370 /* KEY_SUBTITLE */, "Subtitle" },
    { 0xF011, WPE_KEY_Option, 357 /* KEY_OPTION */, "Options" },
    { 0xF02A, 0, 372 /* KEY_ZOOM */, "Adjust" }, /* the table also names it ZOOM/FORMAT */
    { 0x1000CC, WPE_KEY_Search, 217 /* KEY_SEARCH */, "Find" },
    { 0xF002, WPE_KEY_Up, 103 /* KEY_UP */, "UP" },
    { 0xF003, WPE_KEY_Down, 108 /* KEY_DOWN */, "DOWN" },
    { 0xF001, WPE_KEY_Right, 106 /* KEY_RIGHT */, "RIGHT" },
    { 0xF000, WPE_KEY_Left, 105 /* KEY_LEFT */, "LEFT" },
    { 0xF00B, WPE_KEY_Return, 28 /* KEY_ENTER */, "OK" },
    { 0xF068, 0, 0, "SOURCE" },
    { 0xF546, WPE_KEY_Menu, 139 /* KEY_MENU */, "MENU" },
    { 0xF04E, WPE_KEY_AudioMute, 113 /* KEY_MUTE */, "MUTE" },
    { 0xF046, WPE_KEY_Page_Up, 402 /* KEY_CHANNELUP */, "CH +" },
    { 0xF047, WPE_KEY_Page_Down, 403 /* KEY_CHANNELDOWN */, "CH -" },
    { 0xF04C, WPE_KEY_AudioRaiseVolume, 115 /* KEY_VOLUMEUP */, "VOL +" },
    { 0xF04D, WPE_KEY_AudioLowerVolume, 114 /* KEY_VOLUMEDOWN */, "VOL -" },
    { 0xF056, WPE_KEY_AudioRecord, 167 /* KEY_RECORD */, "Record" },
    { 0xF051, WPE_KEY_AudioPlay, 207 /* KEY_PLAY */, "Play" },
    { 0xF00A, WPE_KEY_AudioPause, 201 /* KEY_PAUSECD */, "Pause" },
    { 0xF052, WPE_KEY_AudioStop, 166 /* KEY_STOPCD */, "Stop" },
    { 0xF05A, WPE_KEY_AudioForward, 208 /* KEY_FASTFORWARD */, "FF" }, /* also FWD_SCAN */
    { 0xF059, WPE_KEY_AudioRewind, 168 /* KEY_REWIND */, "BW" },       /* also REV_SCAN */
    { 0xF042, WPE_KEY_Red, 398 /* KEY_RED */, "RED" },
    { 0xF043, WPE_KEY_Green, 399 /* KEY_GREEN */, "GREEN" },
    { 0xF044, WPE_KEY_Yellow, 400 /* KEY_YELLOW */, "YELLOW" },
    { 0xF045, WPE_KEY_Blue, 401 /* KEY_BLUE */, "BLUE" },
    { 0xF014, 0, 358 /* KEY_INFO */, "INFO" },
    { 0x10009F, 0, 377 /* KEY_TV */, "TV" },
    { 0xF03D, 0, 395 /* KEY_LIST */, "LIST" },
    { 0xF01B, 0, 365 /* KEY_EPG */, "EPG/GUIDE" },
    { 0xF062, WPE_KEY_Escape, 1 /* KEY_ESC */, "EXIT" },
    { 0xF5CA, 0, 0, "WINDOW" },
    { 0xF5C9, 0, 0, "NETFLIX" },
    { 0xF5CB, 0, 0, "YOUTUBE" },
    { 0xF063, 0, 141 /* KEY_SETUP */, "SETTING" },
    { 0xF012, WPE_KEY_HomePage, 172 /* KEY_HOMEPAGE */, "HOME" }, /* DIKS_MENU on the wire */
    { 0xF5DC, 0, 0, "USB" },
    { 0xF580, WPE_KEY_period, 52 /* KEY_DOT */, "NUM_DOT" },
    { 0xF015, 0, 142 /* KEY_SLEEP */, "SLEEP_TIMER" },
    { 0xF038, 0, 0, "PICTURE" },
    { 0xF01A, WPE_KEY_Favorites, 364 /* KEY_FAVORITES */, "FAV" },
    { 0xF037, 0, 0, "SOUND" },
    { 0xF5FA, 0, 0, "MTS" },
    { 0xF05B, WPE_KEY_AudioPrev, 165 /* KEY_PREVIOUSSONG */, "Prev" },
    { 0xF05C, WPE_KEY_AudioNext, 163 /* KEY_NEXTSONG */, "Next" },
};

bool titan_keymap_lookup(uint32_t dfb_key_symbol, struct titan_key *out)
{
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (map[i].symbol != dfb_key_symbol)
            continue;
        out->keysym = map[i].keysym;
        out->hardware_key_code = map[i].evdev ? XKB(map[i].evdev) : 0;
        out->name = map[i].name;
        return true;
    }
    return false;
}
