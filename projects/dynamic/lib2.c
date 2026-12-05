/* lib.c -- intended to be built as an executable.
 *         -rdynamic is required so say_hello is exported for dlsym. */

#ifdef _WIN32
#  define EXPORT __declspec(dllexport)
#else
#  define EXPORT __attribute__((visibility("default")))
#endif

#include <stdio.h>

EXPORT void say_hello(void)
{
    printf("Hello from an executable222!\n");
    fflush(stdout);
}

/* A real main() so this file is a legitimate executable. */
int main(void)
{
    say_hello();
    return 0;
}
