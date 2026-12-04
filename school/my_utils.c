#include "my_utils.h" // self
#include <time.h> // time, random seeding

// for sleep & terminal clear
#if defined(WIN)
#  include <windows.h>
#  include <conio.h>
#else
#  include <sys/stat.h>
#  include <unistd.h>
#  include <termios.h>
#  include <sys/ioctl.h>
#endif

int my_main(int argc, cstr *argv) {
    while(1) {
        cstr *arg = shift_args(&argc, &argv);
        if (arg)
            puts(*arg);
        else
            break;
    }
    return 0;
}

#define LENGTH 20
int arr_main(void) {
    int tomb[LENGTH];

    arr_fill(int, tomb, ARR_S(tomb), randi_b(0,100));
    arr_qsort(ARR_L(tomb));
    arr_reverse(int, tomb, ARR_S(tomb));

    arr_print(int, tomb, ARR_S(tomb));

    return 0;
}

int y_or_n(int c) {
    int ch = tolower(c);
    return ch == 'y' || ch == 'n';
}

static bool seeded = false;
void ensure_seed(void) {
    if (!seeded) {
        srand((unsigned)time(NULL));
        seeded = true;
    }
}
int randi_b(int min, int max) {
    ensure_seed();
    if (min == max)
        return min;
    if (min > max)
        mem_swap(int, &min, &max);

    ULL span = (ULL)((ULL)max - (ULL)min) + 1ULL;
    return (int)((LL)min + (LL)((ULL)rand() % span));
}
int randi(void) {
    ensure_seed();
    return (int)rand();
}
double randd(void) {
    ensure_seed();
    return (double)rand() / ((double)RAND_MAX + 1);
}
double randd_b(double min, double max) {
    ensure_seed();
    if (min == max)
        return max;

    if (min > max)
        mem_swap(double, &min, &max);

    double val = (double)rand() / ((double)RAND_MAX + 1);
    return val * (max - min) + min;
}

int cmp(int a, int b) {
    return (a > b) - (a < b);
}

cstr color_to_bg_str(const color color) {
    switch(color) {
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
cstr color_to_fg_str(const color color) {
    switch (color) {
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

void slep(double millis) {
#if defined(WIN)
    Sleep((DWORD)millis);
#else
    struct timespec ts;
    ts.tv_sec  = (time_t)(millis / 1000.0);
    ts.tv_nsec = (long)((millis - (double)ts.tv_sec * 1000.0) * 1e6);
    (void)nanosleep(&ts, &ts);
#endif
}

cstr *shift_args(int *argc, cstr **argv) {
    if (!argc || !argv || *argc <= 0)
        return NULL;
    cstr *arg = *argv;

    // Move argv pointer forward by one element (one char*)
    argv[0]++;
    argc[0]--;
    return arg;
}

// ptr to first in alphab. ord.
cstr alphabetic(cstr a, cstr b) {
    int r = 0;
    if (!a || !b || a == b || (r = strcmp(a, b)) == 0)
        return NULL;
    // ++ b first, -- a first, 0 = eq
    return (r > 0) ? b : a;
}

int count_words(cstr txt, cstr sep) {
    if (!txt || !*txt || !sep || !*sep ) return 0;
    size_t initial = strspn(txt, sep);
    if (initial > 0)
        txt += initial; // if first char is a separator skip them
    int cnt = 0;
    while(txt && *txt) {
        txt = strpbrk(txt, sep); // find separator
          // string-span would only skip one char
          // we also skip multiple of the separators if present
          // like "apple    tree" is still 2 words
        if(txt) txt += strspn(txt, sep); // skip separator
        ++cnt; // increment word count
    }
    return cnt;
}

void strrep(str txt, int len, char old, char upd) {
    for (--len; len >= 0; len--)
        if (txt[len] == old)
            txt[len] = upd;
}

bool is_space(cstr s) {
    if (!s || *s == '\0')
        return true;
    for (cstr p = (cstr)s; *p != '\0'; ++p)
        if (!isspace((uchar)*p)) return false;
    return true;
}

// Array_Operations :

int arr_max(const int *arr, size_t len) {
    if (!arr || len == 0)
        return 0;

    int num = arr[0];
    arr_foreach(int, var, arr, len)
        if (var > num) num = var;
    return num;
}
int arr_min(const int *arr, size_t len) {
    if (!arr || len == 0)
        return 0;

    int num = arr[0];
    arr_foreach(int, var, arr, len)
        if (var < num) num = var;
    return num;
}
int arr_sum(const int *arr, size_t len) {
    int sum = 0;
    arr_foreach(int, var, arr, len)
        sum += var;
    return sum;
}


void arr_set(int *arr, size_t len, int num) {
    arr_foreach_p(int, var, arr, len)
        *var = num;
}

int cmp_int_ptr(const void *a, const void *b) {
    int x = *(const int*)a, y = *(const int*)b;
    return cmp(x, y);
}
void arr_qsort(int *arr, size_t len) {
    if (!arr || len == 0)
        return;

    qsort(arr, len, sizeof(int), cmp_int_ptr);
}


/* cpu time, in sec */
double bench_cpu_now(void) {
    // some systems define clock_t as 32bit and CLOCKS_PER_SEC as 1mill
    // so we can only reliably measure "half an hour" or so, but that should be fine
    clock_t c = clock();
    if (c == (clock_t)-1)
        return -1.0;      /* clock() failure (rare) */
    /* Cast BEFORE division so 32-bit clock_t can't overflow during
       intermediate math, and "CLOCKS_PER_SEC" of "1K" or "1M" both work. */
    return (double)c / (double)CLOCKS_PER_SEC;
}

// File stuff


bool is_sep(char c) {
    return c == '/' || c == '\\';
}

cstr temp_dir(void) {
#if defined(WIN)
    /* Not thread-safe; returned pointer is overwritten on the next call. */
    static char buf[MAX_PATH];
    DWORD len = GetTempPathA(MAX_PATH, buf);
    if (len == 0 || len >= MAX_PATH) {
        return ".";
    }
    return buf;
#else
    cstr dir = getenv("TMPDIR");
    if (!dir || *dir == '\0') dir = getenv("TMP");
    if (!dir || *dir == '\0') dir = getenv("TEMP");
#if defined(P_tmpdir)
    if (!dir || *dir == '\0') dir = P_tmpdir;
#endif
    if (!dir || *dir == '\0') dir = "/tmp";
    return dir;
#endif
}

bool file_exist(cstr name) {
    if (!name || *name == '\0') {
        return false;
    }
    FILE *file = fopen(name, "r"); // read does not create
    if (!file) {
        // could check for errno, or other thing but for now, just return
        return false;
    }
    if(!fclose(file))
        return true;
    else
        // EOF returned, errno set, for now ignore
        return true;
}


size_t file_length(cstr name) {
    if (!name || *name == '\0') {
        return 0;
    }
    FILE *f = fopen(name, "rb");
    if (!f) {
        perror(name);
        return 0;
    }

    size_t len = 0;
    if (fseek(f, 0, SEEK_END) != 0) goto cleanup;
    long sz = ftell(f); /* limited to LONG_MAX and seekable streams */
    if (sz < 0) goto cleanup;
    if (fseek(f, 0, SEEK_SET) != 0) goto cleanup;
    len = (size_t)sz;

cleanup:
    if (ferror(f)) {
        perror(name);
        len = 0;
    }
    fclose(f);
    return len;
}
str change_ext(cstr path, cstr ext) {
    if (!path || !ext || *path == '\0') {
        return NULL;
    }
    if (*ext == '.') {
        ext++;
    }

    cstr sep = NULL;
    for (cstr p = path; *p != '\0'; p++) {
        if (is_sep(*p)) {
            sep = p;
        }
    }

    cstr base = sep ? sep + 1 : path;
    if (*base == '\0') {
        return NULL; /* trailing separator / no file name */
    }

    cstr dot = strrchr(base, '.');
    /* Ignore leading dot in filenames like ".gitignore" */
    size_t stem_len = (dot && dot > base)
        ? (size_t)(dot - path)
        : strlen(path);

    size_t ext_len = strlen(ext);
    /* Layout: <stem> + '.' + <ext> + '\0' */
    size_t total_len = stem_len + 1 + ext_len + 1;

    str new_file = New(char, total_len);
    if (!new_file) {
        return NULL;
    }

    memcpy(new_file, path, stem_len);
    new_file[stem_len] = '.';
    memcpy(new_file + stem_len + 1, ext, ext_len + 1);
    return new_file;
}

cstr file_name(cstr path) {
    if (!path) return NULL;
    cstr last = path;
    for (cstr p = path; *p != '\0'; p++)
        if (*p == '/' || *p == '\\')
            last = p + 1;
    return last;
}

void parent_dir(cstr path, str out, size_t outsz) {
    if (!out || outsz == 0) return;
    if (!path || *path == '\0') {
        snprintf(out, outsz, ".");
        return;
    }
    size_t n = strlen(path);
    /* drop trailing separators, but keep a lone root "/" or "C:\" */
    while (n > 1 && is_sep(path[n-1])) n--;

#if defined(WIN)
    /* drive root: "C:" or "C:\" — nothing above it */
    if (n == 2 && path[1] == ':') {
        snprintf(out, outsz, "%c:\\", path[0]);
        return;
    }
    /* back up to the last separator */
    while (n > 0 && !is_sep(path[n - 1])) n--;
    /* drop the separator itself, but keep drive root "C:\" */
    while (n > 1 && is_sep(path[n - 1])) n--;
    if (n == 2 && path[1] == ':')
        n = 3; /* keep "C:\" */
#else /* POSIX */
    if (n == 1 && path[0] == '/') {
        snprintf(out, outsz, "/");
        return;
    }
    /* back up to the last separator */
    while (n > 0 && !is_sep(path[n - 1])) n--;
    /* drop the separator itself, but keep root "/" */
    while (n > 1 && is_sep(path[n - 1])) n--;
#endif
    if (n == 0) {
        snprintf(out, outsz, ".");
        return;
    }

    snprintf(out, outsz, "%.*s", (int)n, path);
}


