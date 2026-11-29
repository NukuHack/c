#include "my_io.h" // self
#include <math.h> // double check

int input_main(void) {
    int size = inpi_s("inp number [0,100]: ", 0, 100);
    printf("got: %d\n", size);

    str txt = inps();
    if (txt)
        puts(txt);
    destroy(txt);

    char c = inpc();
    printf("got char : %c\n", c);

    double d = inpd();
    printf("double: %.3lf\n", d);

    return 0;
}


/* helpers */

void consume_crlf_tail(FILE *in) {
    int c = fgetc(in);
    if (c == EOF) return;
    if (c != '\n') ungetc(c, in);
}
void handle_eof(FILE *in, FILE *out) {
    clearerr(in);
    if (!out) return;
    fputc('\n', out);
    fflush(out);
}
void drain_line(FILE *in, FILE *out) {
    int c;
    while ((c = fgetc(in)) != '\n' && c != '\r' && c != EOF);

    if (c == '\r' && (c = fgetc(in)) != '\n' && c != EOF)
        ungetc(c, in);

    /* we ran out of input before any line terminator -> the user's
       cursor is still sitting at the end of the current line, so
       emit one ourselves to keep prompts/errors on their own line */
    if (c == EOF) {
        handle_eof(in, out);
    }
}
void trim_n(str buf, size_t *bufs) {
    size_t l = *bufs;
    while(l > 0 && ((buf)[l - 1] == '\n' || (buf)[l - 1] == '\r'))
        buf[--l] = '\0';
    *bufs = l;
}



// basic wrapper for fgets
ptrdiff_t fgetstack(str *bufptr, size_t *n, FILE *in) {
    if (!bufptr || !n || !in || !*bufptr || *n < 2) { /* need room for atleast 1 char + NUL */
        errno = EINVAL;
        return -1;
    }
    int chunk = CLAMP(*n, (size_t)INT_MAX, int);

    if (!fgets(*bufptr, chunk, in))
        return ferror(in) ? -1 : 0; /* distinguish error from EOF */

    str nul = (str)memchr(*bufptr, '\0', *n);
    if (!nul) {
        errno = EOVERFLOW;
        return -1;
    }
    size_t len = (size_t)(nul - *bufptr);

    if (len == 0 && ferror(in))
        return -1;

    if (len > (size_t)PTRDIFF_MAX) {
        errno = EOVERFLOW;
        return -1;
    }
    return (ptrdiff_t)len;
}
ptrdiff_t fgetbatch(str *bufptr, size_t *n, FILE *in, bool stpN) {
    if (!bufptr || !n || !in) {
        errno = EINVAL;
        return -1; // wrong args
    }
    size_t len = 0;
    // we can use the same "realloc - resize"; realloc "NULL" is just a malloc
    IF_NGROW(char, *bufptr, n, len)
        return -1; // realloc failed
#if !ZERO
    // simplest version : dynamic mem alloc - handles null input 
    // char-by-char so any extension / refinement is easy to do 
    // os-independent, nothing like "getline" what only works "here and there" 
    while (1) {
        /* need room for next char + the NUL terminator */
        IF_NGROW(char, *bufptr, n, len)
            return -1; // realloc failed

        int c = fgetc(in);
        if (c == EOF)
          break; /* EOF or error */

        (*bufptr)[len++] = (char)c;
        if (c == '\n' && stpN)
            break; /* end of line */
    }
    goto ending;
#else
    if (!stpN) {
        while (1) {
            IF_NGROW(char, *bufptr, n, len)
                return -1; // realloc failed

            /* -1 reserves the NUL slot. fread never writes past it. */
            size_t got = fread((*bufptr) + len, 1, *n - len - 1, in);
            if (got == 0)
                break; /* EOF or error */
            len += got;
        }
        goto ending;
    }
    // fread is bad, since it does not stop at \n
    // so it's easier to just use fgets() since it stops at EOF and newline nicely
    while (1) {
        /* Room for at least 1 char + NUL. */
        IF_NGROW(char, *bufptr, n, len)
            return -1; // realloc failed

        size_t avail = *n - len;    /* room including NUL */
        int chunk = (avail > (size_t)INT_MAX) ? INT_MAX : (int)avail;

        if (!fgets((*bufptr) + len, chunk, in))
            break; /* EOF or error */

        /* fgets guarantees a NUL; memchr is bounded, unlike strlen, so no segfault. */
        str nul = (str)memchr((*bufptr) + len, '\0', (size_t)chunk);
        size_t written = (size_t)(nul - ((*bufptr) + len));
        len += written;

        if (written > 0 && (*bufptr)[len - 1] == '\n')
            break; /* got the line */
    }
    goto ending;
#endif
ending:;;
    /* important by all means, should not remove !! */
    (*bufptr)[len] = '\0';

    /* Not eof, but error */
    // maybe simply just ferror(in) would be fine, but then we would lose the partial input
    if (len == 0 && ferror(in))
        return -1;

    if (len > (size_t)PTRDIFF_MAX) {
        /*  *sher sound* "like that's ever gonna happen" */
        errno = EOVERFLOW;
        return -1;
    }
    return (ptrdiff_t)len;
}



ptrdiff_t fputbatch(cstr *bufptr, size_t *n, FILE *out, bool stpN) {
    if (!bufptr || !*bufptr || !n || *n == 0 || !out) {
        return -1;
    }
    size_t write_len = *n * sizeof(char);
    if (stpN) {
        str nl = (str)memchr(*bufptr, '\n', *n); // Search for '\n'
        if (nl != NULL) {
            // Calculate length including '\n'
            write_len = ((size_t)((str)nl - *bufptr) + 1) * sizeof(char);
        }
    }

    size_t pr = fwrite(*bufptr, sizeof(char), write_len, out);
    // "If an error occurs, the resulting value of the file position indicator for the stream is indeterminate."
    // Return value :
    // The number of objects written successfully, which will be less than count only if an error occurs.
    // - so no need for loops an retry, since it's IO error
    return CLAMP(pr, (size_t)PTRDIFF_MAX, ptrdiff_t);
}


int inpi(void) {
    return inpi_s("input an int: ", -10000, 10000);
}
uint inpu(void) {
    return inpu_s("input an unsigned: ", 0, 10000);
}
double inpd(void) {
    return inpd_s("input a double: ", -10000, 10000);
}
char inpc(void) {
    return inpc_s("input an alphabetic char: ", (predicate*)isalpha);
}int y_or_n(int c) {
    int ch = tolower(c);
    return ch == 'y' || ch == 'n';
}
bool confirm(cstr text) {
    return tolower(inpc_s(text, y_or_n)) == 'y';
}
str inps(void) {
    return inps_s("input a line: \n");
}

/* re-try inputs and easy use */

/* Beautiful !!*/
#define INP_NUM_RET(ty, txt, min, max) \
do { ty mi_ = (min); ty ma_ = (max);   \
  if(mi_>ma_){ty t=mi_;mi_=ma_;ma_=t;} \
    ty val; char buf[BUF_LEN];         \
    while(1) {                         \
        if (!read_str(txt, ARR_L(buf)))\
            continue;                  \
        bool ok = false;               \
        try_parse(ty, buf, &val, ok);  \
        if (!ok) {                     \
            puts(RETRY_TEXT);          \
            continue;                  \
        }                              \
        if (val >= mi_ && val <= ma_)  \
            return val;                \
        printf("input a number in ["   \
            SWITCH_FMT(ty) ","         \
            SWITCH_FMT(ty) "]\n",      \
            mi_, ma_);                 \
    }                                  \
} while (0)

int inpi_s(cstr prompt, int min, int max) {
    INP_NUM_RET(int, prompt, min, max);
}
uint inpu_s(cstr prompt, uint min, uint max) {
    INP_NUM_RET(uint, prompt, min, max);
}
double inpd_s(cstr prompt, double min, double max) {
    INP_NUM_RET(double, prompt, min, max);
}
long inpl_s(cstr prompt, long min, long max) {
    INP_NUM_RET(long, prompt, min, max);
}


char inpc_s(cstr prompt, predicate *filter) {
    char val;
    char buf[BUF_LEN];
read:;
    if (!read_str(prompt, ARR_L(buf)))
        goto read;
    if ((val = *buf) != '\0') {
        if (buf[1] == '\0' && filter && val >= 0 && filter(val))
            return val;
        else
            printf("wrong char [not allowed]\n");
    } else {
        puts(RETRY_TEXT);
    }
    goto read;
}

str inps_s(cstr prompt) {
    size_t bufs = BUF_LEN;
    str buf = New(char, bufs);
    if (bufs <= 1 || !buf)
        return NULL;
    if (prompt) {
        fputs(prompt, stdout);
        fflush(stdout);
    }

    ptrdiff_t l = fgetbatch(&buf, &bufs, stdin, true);
    if (feof(stdin)) {
        handle_eof(stdin, stdout);
    } else if (ferror(stdin)) {
        handle_eof(stdin, stdout);
        fprintf(stdout, "BIG ERROR err:%d\n", errno);
        goto ending;
    } else if (l == -1) {
        fprintf(stdout, "failed err:%d\n", errno);
        goto ending;
    }
    trim_n(buf, (size_t*)&l);
    return buf;

ending:;;
    free(buf);
    return NULL;
}
str read_str(cstr prompt, str buf, size_t bufs) {
    if (bufs <= 1 || !buf)
        return NULL;
    if (prompt) {
        fputs(prompt, stdout);
        fflush(stdout);
    }

    ptrdiff_t l = fgetstack(&buf, &bufs, stdin);
    if (!feof(stdin) && l > 0 && (buf)[l - 1] != '\n') {
        drain_line(stdin, NULL); // consume the rest of the line
    }
    if (feof(stdin)) {
        handle_eof(stdin, stdout);
    } else if (ferror(stdin)) {
        handle_eof(stdin, stdout);
        fprintf(stdout, "BIG ERROR err:%d\n", errno);
        goto ending;
    } else if (l == -1) {
        fprintf(stdout, "failed err:%d\n", errno);
        goto ending;
    }
    trim_n(buf, (size_t*)&l);
    return buf;

ending:;;
    return NULL;
}




int finish_parse_len(cstr text, str ptr, int *out_len) {
    if (ptr == text) { errno = EINVAL; return -1; }
    ptrdiff_t l = ptr - text;
    if (l<0||l>INT_MAX) { errno = EOVERFLOW; return -1; }
    *out_len = (int)l;
    return 0;
}
cstr first_non_ws(cstr s) {
    while (*s && isspace((uchar)*s)) s++;
    return s;
}

/* parsers */
// since they already have the string in memory going char-by-char is worse, so just use the standard
// "strto_" methods to convert from string to numbers nicely
#define DEFINE_PARSE_SIGNED(type, min_bound, max_bound)  \
int parse_##type(cstr text, type *num) {                  \
    if (!text || !num) { errno = EINVAL; return -1; }      \
    str endptr = NULL; int len = 0; errno = 0;              \
    llong v = strtoll(text, &endptr, 10);                    \
    if (finish_parse_len(text, endptr, &len) != 0) return -1; \
    if (errno == ERANGE || v < (llong)(min_bound) ||          \
        v > (llong)(max_bound)) {                             \
        errno = ERANGE; return -1;                            \
    }                                                         \
    *num = (type)v;                                           \
    return len;                                               \
}

#define DEFINE_PARSE_UNSIGNED(type, max_bound)                  \
int parse_##type(cstr text, type *num) {                         \
    if (!text || !num) { errno = EINVAL; return -1; }             \
    if (*first_non_ws(text) == '-') { errno = ERANGE; return -1; } \
    str endptr = NULL; int len = 0; errno = 0;                     \
    ullong v = strtoull(text, &endptr, 10);                        \
    if (finish_parse_len(text, endptr, &len) != 0) return -1;      \
    if (errno == ERANGE || v > (ullong)(max_bound)) {              \
        errno = ERANGE; return -1;                                 \
    }                                                              \
    *num = (type)v;                                                \
    return len;                                                    \
}

#define DEFINE_PARSE_FLOAT(type, parse_fn)               \
int parse_##type(cstr text, type *num) {                  \
    if (!text || !num) { errno = EINVAL; return -1; }      \
    str endptr = NULL; int len = 0; errno = 0;              \
    type v = parse_fn(text, &endptr);                        \
    if (finish_parse_len(text, endptr, &len) != 0) return -1; \
    if (errno == ERANGE) return -1;                           \
    *num = v;                                                 \
    return len;                                               \
}
// ... Macro expansion ............
DEFINE_PARSE_SIGNED(int, INT_MIN, INT_MAX)
DEFINE_PARSE_SIGNED(long, LONG_MIN, LONG_MAX)
DEFINE_PARSE_SIGNED(llong, LLONG_MIN, LLONG_MAX)

DEFINE_PARSE_UNSIGNED(uint, UINT_MAX)
DEFINE_PARSE_UNSIGNED(ulong, ULONG_MAX)
DEFINE_PARSE_UNSIGNED(ullong, ULLONG_MAX)

DEFINE_PARSE_FLOAT(float, strtof)
DEFINE_PARSE_FLOAT(double, strtod)
DEFINE_PARSE_FLOAT(ldouble, strtold)

