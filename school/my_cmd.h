
#if !defined(my_cmd_H)
#define my_cmd_H

#include "my_utils.h"


#define COLOR_ESCAPE "\33["

/* ---- background (SGR 40-47) ---- */
#define BG_COLOR_BLACK   COLOR_ESCAPE "40m"
#define BG_COLOR_RED     COLOR_ESCAPE "41m"
#define BG_COLOR_GREEN   COLOR_ESCAPE "42m"
#define BG_COLOR_YELLOW  COLOR_ESCAPE "43m"
#define BG_COLOR_BLUE    COLOR_ESCAPE "44m"
#define BG_COLOR_MAGENTA COLOR_ESCAPE "45m"
#define BG_COLOR_CYAN    COLOR_ESCAPE "46m"
#define BG_COLOR_WHITE   COLOR_ESCAPE "47m"

/* ---- foreground (SGR 30-37) ---- */
#define FG_COLOR_BLACK   COLOR_ESCAPE "30m"
#define FG_COLOR_RED     COLOR_ESCAPE "31m"
#define FG_COLOR_GREEN   COLOR_ESCAPE "32m"
#define FG_COLOR_YELLOW  COLOR_ESCAPE "33m"
#define FG_COLOR_BLUE    COLOR_ESCAPE "34m"
#define FG_COLOR_MAGENTA COLOR_ESCAPE "35m"
#define FG_COLOR_CYAN    COLOR_ESCAPE "36m"
#define FG_COLOR_WHITE   COLOR_ESCAPE "37m"

#define FG_COLOR_DEFAULT COLOR_ESCAPE "39m"
#define BG_COLOR_DEFAULT COLOR_ESCAPE "49m"

#define COLOR_RESET  COLOR_ESCAPE "0m"


// basic IO for simple Commandline apps
// if arg is NULL or empty, io from STD, else read from file
str read_from_arg(cstr arg);
bool write_to_arg(cstr arg, cstr txt);
bool print_line(cstr txt, FILE *out);


typedef enum {
    COLOR_BLACK,
    COLOR_BLUE,
    COLOR_RED,
    COLOR_MAGENTA,
    COLOR_GREEN,
    COLOR_CYAN,
    COLOR_YELLOW,
    COLOR_WHITE
} color;

/* convert color to bd escape string */
cstr color_to_bg_str(const color c);
/* convert color to fg escape string */
cstr color_to_fg_str(const color c);

#endif /* my_cmd_H */
