// test.c
//
// Small demo driver: prints each key event until 'q' / Ctrl+C.
//
//   cc -o test test.c input.c          (POSIX)
//   cl test.c input.c                  (Windows, MSVC)
#include "input.h"

#include <stdio.h>
#include <signal.h>

static volatile sig_atomic_t g_quit = 0;
static void on_signal(int sig) { (void)sig; g_quit = 1; }

int main(void) {
    signal(SIGINT,  on_signal);
    signal(SIGTERM, on_signal);

    if (!input_init()) {
        fprintf(stderr, "error: failed to initialize keyboard input\n");
        return 1;
    }

    printf("=== Keyboard Input Demo ===\n");
    printf("Press any key to see the event. Quit with 'q' or Ctrl+C.\n\n");
    fflush(stdout);

    KeyEvent ev;
    while (!g_quit) {
        if (input_poll(&ev, 100)) {
            // Quit conditions
            if (ev.code == KEY_CHAR && !ev.ctrl && !ev.alt && ev.character == 'q') break;
            if (ev.code == KEY_CHAR &&  ev.ctrl && ev.character == 'c')            break;

            char desc[64];
            key_event_describe(&ev, desc, sizeof(desc));
            printf("  %s\n", desc);
            fflush(stdout);
        }
        // ...do other work here (animate, update a game state, etc.)...
    }

    printf("\nGoodbye.\n");
    input_shutdown();
    return 0;
}