/* Keyboard keys by DirectInput code (DIK_*), with the English names used in config files.
 * Shared by the input proxy (names for non-English Windows) and the launcher (bindings).
 * The first name for a code is the one shown to players; the rest are other spellings that
 * Windows versions and the game's own files use for the same key. */
#ifndef KPC_KEYNAMES_H
#define KPC_KEYNAMES_H

typedef struct { unsigned char dik; const char *name; } key_name;

static const key_name k_key_names[] = {
    { 0x01, "Esc" }, { 0x01, "Escape" },
    { 0x02, "1" }, { 0x03, "2" }, { 0x04, "3" }, { 0x05, "4" }, { 0x06, "5" },
    { 0x07, "6" }, { 0x08, "7" }, { 0x09, "8" }, { 0x0A, "9" }, { 0x0B, "0" },
    { 0x0C, "-" }, { 0x0D, "=" }, { 0x0E, "Backspace" }, { 0x0F, "Tab" },
    { 0x10, "Q" }, { 0x11, "W" }, { 0x12, "E" }, { 0x13, "R" }, { 0x14, "T" },
    { 0x15, "Y" }, { 0x16, "U" }, { 0x17, "I" }, { 0x18, "O" }, { 0x19, "P" },
    { 0x1A, "[" }, { 0x1B, "]" }, { 0x1C, "Enter" }, { 0x1C, "Return" },
    { 0x1D, "Left Ctrl" }, { 0x1D, "Ctrl" }, { 0x1D, "Left Control" }, { 0x1D, "Control" },
    { 0x1E, "A" }, { 0x1F, "S" }, { 0x20, "D" }, { 0x21, "F" }, { 0x22, "G" },
    { 0x23, "H" }, { 0x24, "J" }, { 0x25, "K" }, { 0x26, "L" },
    { 0x27, ";" }, { 0x28, "'" }, { 0x29, "`" },
    { 0x2A, "Left Shift" }, { 0x2A, "Shift" },
    { 0x2B, "\\" },
    { 0x2C, "Z" }, { 0x2D, "X" }, { 0x2E, "C" }, { 0x2F, "V" }, { 0x30, "B" },
    { 0x31, "N" }, { 0x32, "M" }, { 0x33, "," }, { 0x34, "." }, { 0x35, "/" },
    { 0x36, "Right Shift" },
    { 0x37, "Numpad *" }, { 0x37, "Num *" },
    { 0x38, "Left Alt" }, { 0x38, "Alt" }, { 0x38, "Left Menu" },
    { 0x39, "Space" }, { 0x3A, "Caps Lock" }, { 0x3A, "CapsLock" },
    { 0x3B, "F1" }, { 0x3C, "F2" }, { 0x3D, "F3" }, { 0x3E, "F4" }, { 0x3F, "F5" },
    { 0x40, "F6" }, { 0x41, "F7" }, { 0x42, "F8" }, { 0x43, "F9" }, { 0x44, "F10" },
    { 0x57, "F11" }, { 0x58, "F12" },
    { 0x45, "Num Lock" }, { 0x45, "NumLock" }, { 0x45, "Pause Break" },
    { 0x46, "Scroll Lock" }, { 0x46, "ScrollLock" },
    { 0x47, "Numpad 7" }, { 0x47, "Num 7" }, { 0x48, "Numpad 8" }, { 0x48, "Num 8" },
    { 0x49, "Numpad 9" }, { 0x49, "Num 9" }, { 0x4A, "Numpad -" }, { 0x4A, "Num -" },
    { 0x4B, "Numpad 4" }, { 0x4B, "Num 4" }, { 0x4C, "Numpad 5" }, { 0x4C, "Num 5" },
    { 0x4D, "Numpad 6" }, { 0x4D, "Num 6" }, { 0x4E, "Numpad +" }, { 0x4E, "Num +" },
    { 0x4F, "Numpad 1" }, { 0x4F, "Num 1" }, { 0x50, "Numpad 2" }, { 0x50, "Num 2" },
    { 0x51, "Numpad 3" }, { 0x51, "Num 3" }, { 0x52, "Numpad 0" }, { 0x52, "Num 0" },
    { 0x53, "Numpad ." }, { 0x53, "Num ." }, { 0x53, "Num Del" },
    { 0x56, "Extra \\ key" }, { 0x56, "OEM_102" },
    { 0x9C, "Numpad Enter" }, { 0x9C, "Num Enter" },
    { 0x9D, "Right Ctrl" }, { 0x9D, "Right Control" },
    { 0xB5, "Numpad /" }, { 0xB5, "Num /" },
    { 0xB7, "Print Screen" }, { 0xB7, "Prnt Scrn" }, { 0xB7, "Sys Req" },
    { 0xB8, "Right Alt" }, { 0xB8, "Right Menu" },
    { 0xC5, "Pause" },
    { 0xC7, "Home" }, { 0xC8, "Up Arrow" }, { 0xC8, "Up" }, { 0xC9, "Page Up" }, { 0xC9, "PageUp" },
    { 0xCB, "Left Arrow" }, { 0xCB, "Left" }, { 0xCD, "Right Arrow" }, { 0xCD, "Right" },
    { 0xCF, "End" }, { 0xD0, "Down Arrow" }, { 0xD0, "Down" }, { 0xD1, "Page Down" }, { 0xD1, "PageDown" },
    { 0xD2, "Insert" }, { 0xD3, "Delete" },
    { 0xDB, "Left Windows" }, { 0xDC, "Right Windows" }, { 0xDD, "Menu key" }, { 0xDD, "Application" },
};
#define N_KEY_NAMES ((int)(sizeof k_key_names / sizeof k_key_names[0]))
#endif
