#include "my_cmd.h"
#include "my_utils.h"
#include "my_io.h"

// for sleep
#if defined(WIN)
#  include <windows.h>
#else
#  include <unistd.h>
#endif


str read_from_arg(cstr arg) {
    str var = NULL;
    size_t len = 0;
    if (is_space(arg)) {
        var = inps_s(NULL);
        if (!var) return NULL;
        len = strlen(var);
    } else {
        FILE *fp = fopen(arg, "rb"); // b so stupid windows won't complain
        if (!fp) return NULL;
        size_t cap = 0;
        // here we assume that the user does not want to read in a file bigger than their ram
        ptrdiff_t red = fgetbatch(&var, &cap, fp, false);
        fclose(fp);
        if (red == 0) {
            destroy(var);
            return NULL;
        } else if (red < 0) {
            destroy(var);
            return NULL;
        }
        len = (size_t)red;
    }
    // "A beolvasás végén a memóriát pontosan akkora méretűre kell zsugorítani, amilyen hosszú a szöveg lett (a lezáró \0-t is beleértve)."
    str txt = New(char, len + 1);
    if (!txt) {
        destroy(var);
        return NULL;
    }
    memcpy(txt, var, len+1); // including 0 term
    destroy(var);
    return txt;
}

bool print_line(cstr txt, FILE *out) {
    if (!txt) return false;
    size_t len = strlen(txt);
    ptrdiff_t wrote = fputbatch(&txt, &len, out, false);
    if (wrote <= 0 || len != (size_t)wrote) {
        perror("write to fp");
        return false;
    }
    if (txt[len-1] != '\n')
        putc('\n', out); // always add NewLine
    return true;
}
bool write_to_arg(cstr arg, cstr txt) {
    bool ret = false;
    errno = 0;
    if (is_space(arg)) {
        ret = print_line(txt, stdout);
        if (!ret) {
            if (!errno) errno = EINVAL;
            perror("write failed");
        }
        return ret;
    }

    if (file_exist(arg)) {
        fputs("out file already exist, overwrite?\n", stdout);
        if (!confirm("confirm y/n: "))
            return false;
    }
    FILE *fp = fopen(arg, "w");
    if (!fp) {
        perror("output file open");
        return false;
    }
    ret = print_line(txt, fp);
    fclose(fp);
    if (!ret) {
        if (!errno) errno = EINVAL;
        perror("write failed");
    }
    return ret;
}


cstr color_to_bg_str(const color c) {
    switch(c) {
        case COLOR_BLACK:    return BG_COLOR_BLACK;
        case COLOR_BLUE:     return BG_COLOR_BLUE;
        case COLOR_RED:      return BG_COLOR_RED;
        case COLOR_MAGENTA:  return BG_COLOR_MAGENTA;
        case COLOR_GREEN:    return BG_COLOR_GREEN;
        case COLOR_CYAN:     return BG_COLOR_CYAN;
        case COLOR_YELLOW:   return BG_COLOR_YELLOW;
        case COLOR_WHITE:    return BG_COLOR_WHITE;
        default : return BG_COLOR_DEFAULT;
    }
}
cstr color_to_fg_str(const color c) {
    switch (c) {
        case COLOR_BLACK:   return FG_COLOR_BLACK;
        case COLOR_BLUE:    return FG_COLOR_BLUE;
        case COLOR_RED:     return FG_COLOR_RED;
        case COLOR_MAGENTA: return FG_COLOR_MAGENTA;
        case COLOR_GREEN:   return FG_COLOR_GREEN;
        case COLOR_CYAN:    return FG_COLOR_CYAN;
        case COLOR_YELLOW:  return FG_COLOR_YELLOW;
        case COLOR_WHITE:   return FG_COLOR_WHITE;
        default : return FG_COLOR_DEFAULT;
    }
}

void clear(void) {
    #if defined(WIN)
        system("cls");
    #else
        fputs("\033[H\033[J", stdout);
        fflush(stdout);
    #endif
}
