// input.c
//
// Unified implementation of the polling keyboard input API.
// One file, two backends selected by platform macros:
//
//   INPUT_PLATFORM_WINDOWS  -> ReadConsoleInput (real key events + modifiers)
//   INPUT_PLATFORM_POSIX    -> raw termios + escape-sequence decoder
#include "input.h"

#include <stdio.h>
#include <string.h>

// -----------------------------------------------------------------------------
// Platform selection
// -----------------------------------------------------------------------------
#if defined(_WIN32) || defined(_WIN64)
#  define INPUT_PLATFORM_WINDOWS 1
#elif defined(__unix__) || defined(__APPLE__) || defined(__linux__) || \
      defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || \
      defined(__DragonFly__)
#  define INPUT_PLATFORM_POSIX 1
#else
#  error "input.c: unsupported platform"
#endif

// =============================================================================
// Common: KeyCode names + describe
// =============================================================================

const char *key_code_name(KeyCode code) {
    switch (code) {
        case KEY_NONE:      return "NONE";
        case KEY_CHAR:      return "CHAR";
        case KEY_UP:        return "UP";
        case KEY_DOWN:      return "DOWN";
        case KEY_LEFT:      return "LEFT";
        case KEY_RIGHT:     return "RIGHT";
        case KEY_ENTER:     return "ENTER";
        case KEY_ESCAPE:    return "ESC";
        case KEY_TAB:       return "TAB";
        case KEY_BACKSPACE: return "BACKSPACE";
        case KEY_INSERT:    return "INSERT";
        case KEY_DELETE:    return "DELETE";
        case KEY_HOME:      return "HOME";
        case KEY_END:       return "END";
        case KEY_PAGE_UP:   return "PAGE_UP";
        case KEY_PAGE_DOWN: return "PAGE_DOWN";
        case KEY_F1:  return "F1";   case KEY_F2:  return "F2";
        case KEY_F3:  return "F3";   case KEY_F4:  return "F4";
        case KEY_F5:  return "F5";   case KEY_F6:  return "F6";
        case KEY_F7:  return "F7";   case KEY_F8:  return "F8";
        case KEY_F9:  return "F9";   case KEY_F10: return "F10";
        case KEY_F11: return "F11";  case KEY_F12: return "F12";
    }
    return "UNKNOWN";
}

size_t key_event_describe(const KeyEvent *event, char *buf, size_t buflen) {
    if (!event || !buf || buflen == 0) return 0;

    char prefix[32] = "";
    size_t plen = 0;
    if (event->ctrl)  plen += (size_t)snprintf(prefix + plen, sizeof(prefix) - plen, "Ctrl+");
    if (event->alt)   plen += (size_t)snprintf(prefix + plen, sizeof(prefix) - plen, "Alt+");
    if (event->shift) plen += (size_t)snprintf(prefix + plen, sizeof(prefix) - plen, "Shift+");
    if (plen >= sizeof(prefix)) plen = sizeof(prefix) - 1;
    prefix[plen] = '\0';

    if (event->code == KEY_CHAR) {
        unsigned char ch = (unsigned char)event->character;
        if (ch >= 0x20 && ch < 0x7F) {
            snprintf(buf, buflen, "%s'%c'", prefix, ch);
        } else {
            snprintf(buf, buflen, "%s0x%02X", prefix, ch);
        }
    } else {
        snprintf(buf, buflen, "%s%s", prefix, key_code_name(event->code));
    }
    return strlen(buf);
}

// =============================================================================
// Windows backend
// =============================================================================
#if INPUT_PLATFORM_WINDOWS

#include <windows.h>
#include <stdlib.h>

static HANDLE g_hStdin      = INVALID_HANDLE_VALUE;
static DWORD  g_orig_mode   = 0;
static bool   g_initialized = false;

void input_shutdown(void) {
    if (g_hStdin != INVALID_HANDLE_VALUE) {
        SetConsoleMode(g_hStdin, g_orig_mode);
    }
    g_initialized = false;
}

bool input_init(void) {
    if (g_initialized) return true;

    g_hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (g_hStdin == INVALID_HANDLE_VALUE) return false;
    if (!GetConsoleMode(g_hStdin, &g_orig_mode)) return false;

    DWORD mode = g_orig_mode;
    mode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
    mode |=  ENABLE_EXTENDED_FLAGS;
    if (!SetConsoleMode(g_hStdin, mode)) return false;

    g_initialized = true;
    atexit(input_shutdown);
    return true;
}

bool input_poll(KeyEvent *event, int timeout_ms) {
    if (!event) return false;
    memset(event, 0, sizeof(*event));
    if (!g_initialized) {
        if (!input_init()) return false;
    }

    ULONGLONG start = GetTickCount64();

    for (;;) {
        DWORD wait_time;
        if (timeout_ms < 0) {
            wait_time = INFINITE;
        } else {
            ULONGLONG elapsed = GetTickCount64() - start;
            if (elapsed >= (ULONGLONG)timeout_ms) return false;
            wait_time = (DWORD)((ULONGLONG)timeout_ms - elapsed);
        }

        DWORD wr = WaitForSingleObject(g_hStdin, wait_time);
        if (wr == WAIT_TIMEOUT) return false;
        if (wr != WAIT_OBJECT_0) return false;

        INPUT_RECORD rec;
        DWORD got = 0;
        if (!ReadConsoleInputA(g_hStdin, &rec, 1, &got)) return false;
        if (got == 0) continue;

        if (rec.EventType != KEY_EVENT) continue;
        if (!rec.Event.KeyEvent.bKeyDown) continue;

        WORD  vk    = rec.Event.KeyEvent.wVirtualKeyCode;
        DWORD state = rec.Event.KeyEvent.dwControlKeyState;
        char  ch    = rec.Event.KeyEvent.uChar.AsciiChar;

        // Skip modifier-only events.
        switch (vk) {
            case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
            case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
            case VK_MENU: case VK_LMENU: case VK_RMENU:
            case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
            case VK_LWIN: case VK_RWIN:
                continue;
        }

        event->ctrl  = (state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
        event->alt   = (state & (LEFT_ALT_PRESSED  | RIGHT_ALT_PRESSED))  != 0;
        event->shift = (state & SHIFT_PRESSED) != 0;

        switch (vk) {
            case VK_UP:      event->code = KEY_UP;        return true;
            case VK_DOWN:    event->code = KEY_DOWN;      return true;
            case VK_LEFT:    event->code = KEY_LEFT;      return true;
            case VK_RIGHT:   event->code = KEY_RIGHT;     return true;
            case VK_RETURN:  event->code = KEY_ENTER;     return true;
            case VK_ESCAPE:  event->code = KEY_ESCAPE;    return true;
            case VK_TAB:     event->code = KEY_TAB;       return true;
            case VK_BACK:    event->code = KEY_BACKSPACE; return true;
            case VK_HOME:    event->code = KEY_HOME;      return true;
            case VK_END:     event->code = KEY_END;       return true;
            case VK_INSERT:  event->code = KEY_INSERT;    return true;
            case VK_DELETE:  event->code = KEY_DELETE;    return true;
            case VK_PRIOR:   event->code = KEY_PAGE_UP;   return true;
            case VK_NEXT:    event->code = KEY_PAGE_DOWN; return true;
            case VK_F1:      event->code = KEY_F1;        return true;
            case VK_F2:      event->code = KEY_F2;        return true;
            case VK_F3:      event->code = KEY_F3;        return true;
            case VK_F4:      event->code = KEY_F4;        return true;
            case VK_F5:      event->code = KEY_F5;        return true;
            case VK_F6:      event->code = KEY_F6;        return true;
            case VK_F7:      event->code = KEY_F7;        return true;
            case VK_F8:      event->code = KEY_F8;        return true;
            case VK_F9:      event->code = KEY_F9;        return true;
            case VK_F10:     event->code = KEY_F10;       return true;
            case VK_F11:     event->code = KEY_F11;       return true;
            case VK_F12:     event->code = KEY_F12;       return true;
        }

        unsigned char uc = (unsigned char)ch;

        // Printable ASCII.
        if (uc >= 0x20 && uc <= 0x7E) {
            event->code = KEY_CHAR;
            event->character = (char)uc;
            return true;
        }

        // Ctrl+<letter> (0x01..0x1A). Enter/Tab/Backspace already handled above.
        if (uc >= 0x01 && uc <= 0x1A) {
            event->code = KEY_CHAR;
            event->character = (char)('a' + (uc - 1));
            event->ctrl = true;
            return true;
        }

        // Ctrl+Space (0x00 with Ctrl).
        if (uc == 0x00 && event->ctrl && vk == VK_SPACE) {
            event->code = KEY_CHAR;
            event->character = ' ';
            event->ctrl = true;
            return true;
        }

        // Alt+<key>: Windows may report 0 in uChar; fall back to vk.
        if (uc == 0 && event->alt) {
            if (vk >= 'A' && vk <= 'Z') {
                event->code = KEY_CHAR;
                event->character = event->shift ? (char)vk
                                                : (char)(vk - 'A' + 'a');
                return true;
            }
            if (vk >= '0' && vk <= '9') {
                event->code = KEY_CHAR;
                event->character = (char)vk;
                return true;
            }
            if (vk == VK_SPACE) {
                event->code = KEY_CHAR;
                event->character = ' ';
                return true;
            }
        }

        // Unrecognized - keep waiting for the next record.
    }
}

#endif // INPUT_PLATFORM_WINDOWS

// =============================================================================
// POSIX backend (Linux, macOS, *BSD, …)
// =============================================================================
#if INPUT_PLATFORM_POSIX

#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>

#define ESC_WAIT_MS 30   // how long to wait for more bytes after an ESC

static struct termios g_orig_termios;
static bool           g_raw_enabled = false;
static bool           g_initialized = false;

// Small input buffer that survives between input_poll() calls.
static unsigned char g_buf[128];
static size_t        g_buf_len = 0;

// -----------------------------------------------------------------------------
// Low-level helpers
// -----------------------------------------------------------------------------

static bool wait_readable(int timeout_ms) {
    struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 };
    int rc;
    do {
        rc = poll(&pfd, 1, timeout_ms);
    } while (rc < 0 && errno == EINTR);
    if (rc <= 0) return false;
    if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) return false;
    return true;
}

static bool fill_buffer(void) {
    if (g_buf_len >= sizeof(g_buf)) return false;   // shouldn't happen
    ssize_t n = read(STDIN_FILENO, g_buf + g_buf_len, sizeof(g_buf) - g_buf_len);
    if (n <= 0) return false;
    g_buf_len += (size_t)n;
    return true;
}

static void buffer_consume(size_t n) {
    if (n >= g_buf_len) { g_buf_len = 0; return; }
    memmove(g_buf, g_buf + n, g_buf_len - n);
    g_buf_len -= n;
}

// -----------------------------------------------------------------------------
// Parsing
// -----------------------------------------------------------------------------

typedef enum { PARSE_OK, PARSE_NEED_MORE } ParseResult;

static bool parse_simple_char(KeyEvent *ev, unsigned char c) {
    memset(ev, 0, sizeof(*ev));

    // Named keys first - terminals reuse these control bytes for Enter/Tab/BS.
    if (c == '\r' || c == '\n') { ev->code = KEY_ENTER;     return true; }
    if (c == '\t')              { ev->code = KEY_TAB;       return true; }
    if (c == 0x7F || c == 0x08) { ev->code = KEY_BACKSPACE; return true; }
    if (c == 0x1B)              { ev->code = KEY_ESCAPE;    return true; }

    // Ctrl+<letter> (0x01..0x1A)
    if (c >= 0x01 && c <= 0x1A) {
        ev->code = KEY_CHAR;
        ev->character = (char)('a' + (c - 1));
        ev->ctrl = true;
        return true;
    }
    // Ctrl+Space and Ctrl+<punct>
    if (c == 0x00) { ev->code = KEY_CHAR; ev->character = ' ';  ev->ctrl = true; return true; }
    if (c == 0x1C) { ev->code = KEY_CHAR; ev->character = '\\'; ev->ctrl = true; return true; }
    if (c == 0x1D) { ev->code = KEY_CHAR; ev->character = ']';  ev->ctrl = true; return true; }
    if (c == 0x1E) { ev->code = KEY_CHAR; ev->character = '^';  ev->ctrl = true; return true; }
    if (c == 0x1F) { ev->code = KEY_CHAR; ev->character = '_';  ev->ctrl = true; return true; }

    // Printable ASCII
    if (c >= 0x20 && c <= 0x7E) {
        ev->code = KEY_CHAR;
        ev->character = (char)c;
        return true;
    }
    return false;
}

static void apply_modifier(KeyEvent *ev, int mod) {
    if (mod <= 0) return;
    mod -= 1;                          // xterm: 2 = Shift, 3 = Alt, 5 = Ctrl, ...
    ev->shift = (mod & 1) != 0;
    ev->alt   = (mod & 2) != 0;
    ev->ctrl  = (mod & 4) != 0;
}

// Parse a CSI sequence "ESC [ params final" where `params` is the raw slice.
// Returns true if a known key was decoded.
static bool parse_csi(KeyEvent *ev, const unsigned char *params,
                      size_t plen, unsigned char final) {
    int nums[8] = {0};
    int count = 0;
    int cur = 0;
    bool has_digit = false;

    for (size_t i = 0; i < plen; i++) {
        unsigned char c = params[i];
        if (c >= '0' && c <= '9') {
            cur = cur * 10 + (c - '0');
            has_digit = true;
        } else if (c == ';') {
            if (count < 8) nums[count++] = has_digit ? cur : 0;
            cur = 0;
            has_digit = false;
        } else {
            return false;              // unexpected byte (e.g. terminal-query)
        }
    }
    if (has_digit || plen > 0) {
        if (count < 8) nums[count++] = has_digit ? cur : 0;
    }

    int p1 = (count > 0) ? nums[0] : 0;
    int p2 = (count > 1) ? nums[1] : 0;

    if (final == '~') {
        switch (p1) {
            case 1:  case 7: ev->code = KEY_HOME;      break;
            case 2:          ev->code = KEY_INSERT;    break;
            case 3:          ev->code = KEY_DELETE;    break;
            case 4:  case 8: ev->code = KEY_END;       break;
            case 5:          ev->code = KEY_PAGE_UP;   break;
            case 6:          ev->code = KEY_PAGE_DOWN; break;
            case 11:         ev->code = KEY_F1;        break;
            case 12:         ev->code = KEY_F2;        break;
            case 13:         ev->code = KEY_F3;        break;
            case 14:         ev->code = KEY_F4;        break;
            case 15:         ev->code = KEY_F5;        break;
            case 17:         ev->code = KEY_F6;        break;
            case 18:         ev->code = KEY_F7;        break;
            case 19:         ev->code = KEY_F8;        break;
            case 20:         ev->code = KEY_F9;        break;
            case 21:         ev->code = KEY_F10;       break;
            case 23:         ev->code = KEY_F11;       break;
            case 24:         ev->code = KEY_F12;       break;
            default: return false;
        }
        apply_modifier(ev, p2);
        return true;
    }

    switch (final) {
        case 'A': ev->code = KEY_UP;    break;
        case 'B': ev->code = KEY_DOWN;  break;
        case 'C': ev->code = KEY_RIGHT; break;
        case 'D': ev->code = KEY_LEFT;  break;
        case 'H': ev->code = KEY_HOME;  break;
        case 'F': ev->code = KEY_END;   break;
        case 'Z':
            ev->code = KEY_TAB;
            if (p2 != 0) apply_modifier(ev, p2);
            else         ev->shift = true;   // "\e[Z" == Shift+Tab
            return true;
        default:
            return false;
    }
    apply_modifier(ev, p2);
    return true;
}

static bool parse_ss3(KeyEvent *ev, unsigned char final) {
    switch (final) {
        case 'A': ev->code = KEY_UP;    return true;
        case 'B': ev->code = KEY_DOWN;  return true;
        case 'C': ev->code = KEY_RIGHT; return true;
        case 'D': ev->code = KEY_LEFT;  return true;
        case 'H': ev->code = KEY_HOME;  return true;
        case 'F': ev->code = KEY_END;   return true;
        case 'P': ev->code = KEY_F1;    return true;
        case 'Q': ev->code = KEY_F2;    return true;
        case 'R': ev->code = KEY_F3;    return true;
        case 'S': ev->code = KEY_F4;    return true;
    }
    return false;
}

// Try to decode one event from g_buf. On success, *consumed tells how many
// bytes were used (caller must buffer_consume()).
static ParseResult parse_event(KeyEvent *ev, size_t *consumed) {
    *consumed = 0;
    if (g_buf_len == 0) return PARSE_NEED_MORE;

    unsigned char c0 = g_buf[0];

    if (c0 == 0x1B) {
        if (g_buf_len < 2) return PARSE_NEED_MORE;

        unsigned char c1 = g_buf[1];
        if (c1 == '[') {
            // CSI: ESC [ <params> <final 0x40..0x7E>
            size_t i = 2;
            while (i < g_buf_len && (g_buf[i] < 0x40 || g_buf[i] > 0x7E)) i++;
            if (i >= g_buf_len) return PARSE_NEED_MORE;

            memset(ev, 0, sizeof(*ev));
            if (parse_csi(ev, g_buf + 2, i - 2, g_buf[i])) {
                *consumed = i + 1;
                return PARSE_OK;
            }
            // Unknown but complete CSI: swallow it.
            *consumed = i + 1;
            return PARSE_OK;
        }
        if (c1 == 'O') {
            if (g_buf_len < 3) return PARSE_NEED_MORE;
            memset(ev, 0, sizeof(*ev));
            if (parse_ss3(ev, g_buf[2])) {
                *consumed = 3;
                return PARSE_OK;
            }
            *consumed = 3;
            return PARSE_OK;
        }
        if (c1 == 0x1B) {
            // Two ESCs - treat first as a lone Escape.
            memset(ev, 0, sizeof(*ev));
            ev->code = KEY_ESCAPE;
            *consumed = 1;
            return PARSE_OK;
        }

        // ESC + char  -> Alt+char
        KeyEvent tmp;
        if (parse_simple_char(&tmp, c1)) {
            tmp.alt = true;
            *ev = tmp;
            *consumed = 2;
            return PARSE_OK;
        }
        *consumed = 2;   // unknown, swallow
        return PARSE_OK;
    }

    memset(ev, 0, sizeof(*ev));
    if (parse_simple_char(ev, c0)) {
        *consumed = 1;
        return PARSE_OK;
    }
    *consumed = 1;
    return PARSE_OK;
}

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

void input_shutdown(void) {
    if (g_raw_enabled) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
        g_raw_enabled = false;
    }
    g_buf_len = 0;
    g_initialized = false;
}

bool input_init(void) {
    if (g_initialized) return true;

    if (tcgetattr(STDIN_FILENO, &g_orig_termios) == -1) return false;

    struct termios raw = g_orig_termios;
    // No canonical mode, no echo, no signal generation, no extended processing.
    raw.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    // No software flow control; don't translate CR -> NL on input.
    raw.c_iflag &= ~(IXON | ICRNL | INLCR);
    raw.c_cc[VMIN]  = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) return false;

    g_raw_enabled = true;
    g_initialized = true;
    g_buf_len = 0;

    atexit(input_shutdown);
    return true;
}

bool input_poll(KeyEvent *event, int timeout_ms) {
    if (!event) return false;
    memset(event, 0, sizeof(*event));

    if (!g_initialized) {
        if (!input_init()) return false;
    }

    // Get at least one byte into the buffer.
    if (g_buf_len == 0) {
        if (!wait_readable(timeout_ms)) return false;
        if (!fill_buffer())             return false;
    }

    // Decode events until one succeeds, or we run out of bytes.
    for (;;) {
        size_t consumed = 0;
        ParseResult r = parse_event(event, &consumed);

        if (r == PARSE_OK) {
            buffer_consume(consumed);
            return true;
        }

        // PARSE_NEED_MORE - wait briefly for the rest of the sequence.
        if (!wait_readable(ESC_WAIT_MS)) {
            // Sequence (or lone ESC) never completed.
            if (g_buf_len == 1 && g_buf[0] == 0x1B) {
                event->code = KEY_ESCAPE;
                buffer_consume(1);
                return true;
            }
            // Partial garbage - drop it.
            g_buf_len = 0;
            return false;
        }
        if (!fill_buffer()) {
            g_buf_len = 0;
            return false;
        }
    }
}

#endif // INPUT_PLATFORM_POSIX