// input.h
//
// Platform-neutral polling keyboard input.
//
//   if (!input_init()) { /* failed */ }
//   KeyEvent ev;
//   while (input_poll(&ev, 100)) { /* handle ev */ }
//   input_shutdown();
//
// input_poll() semantics:
//   timeout_ms <  0 : block until an event arrives
//   timeout_ms == 0 : non-blocking
//   timeout_ms >  0 : wait up to timeout_ms for an event
//
// Returns true only when *event has been filled with a real event.
#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    KEY_NONE = 0,
    KEY_CHAR,          // A printable character (see KeyEvent.character)
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_ENTER, KEY_ESCAPE, KEY_TAB, KEY_BACKSPACE,
    KEY_INSERT, KEY_DELETE, KEY_HOME, KEY_END,
    KEY_PAGE_UP, KEY_PAGE_DOWN,
    KEY_F1,  KEY_F2,  KEY_F3,  KEY_F4,  KEY_F5,  KEY_F6,
    KEY_F7,  KEY_F8,  KEY_F9,  KEY_F10, KEY_F11, KEY_F12,
} KeyCode;

typedef struct {
    KeyCode code;
    char    character;  // Valid only when code == KEY_CHAR
    bool    ctrl;
    bool    alt;
    bool    shift;
} KeyEvent;

// Human-readable name for a KeyCode (e.g. "UP", "F5"). Never NULL.
const char *key_code_name(KeyCode code);

// Format a KeyEvent like "Ctrl+Shift+'A'" into buf.
// Returns the number of characters written (excluding NUL).
size_t key_event_describe(const KeyEvent *event, char *buf, size_t buflen);

// Lifecycle
bool input_init(void);      // enable raw/no-echo mode, installs atexit cleanup
void input_shutdown(void);  // restore terminal/console; safe to call multiple times

// Poll for one event (see semantics above).
bool input_poll(KeyEvent *event, int timeout_ms);

// Convert a KeyEvent to a single printable ASCII character.
// Returns '\0' if the event is not a printable character
// (arrows, F-keys, Enter/Tab/Backspace, non-ASCII, etc.).
// Modifier flags (ctrl/alt/shift) are left on the event for the caller.
static inline char key_event_char(const KeyEvent *event) {
    if (!event || event->code != KEY_CHAR) return '\0';
    unsigned char c = (unsigned char)event->character;
    return (c >= 0x20 && c <= 0x7E) ? (char)c : '\0';
}

#endif // INPUT_H
