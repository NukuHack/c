#ifndef MY_IO_H
#define MY_IO_H

#include "my_utils.h" // all utility

#if !defined(RETRY_TEXT)
#    define RETRY_TEXT "bad input, but retry"
#endif /* RETRY_TEXT */

/*
 * get:
 * reads from "FILE *in", including '\n' (even in stpN mode)
 * The buffer pointed to by "*bufptr" is alloc/realloc -ed
 * and is always "\0"-terminated on success
 *
 * put:
 * writes to "FILE *out", including '\n' (even in stpN mode)
 * The buffer and size is not touched, writes up to *n chars
 *
 * RETURN :
 * On success : returns number of bytes read/written (excluding the "\0")
 * On error   : returns -1 and sets errno
 * On instant EOF in read *wo "stpN" : returns -1 with no data consumed
 * - make sure "EOF" is only retried for streams that support it, and will not just loop forever
 *
 * MEMORY :
 * The caller owns "*bufptr" and must free() it
 *
 * in getbatch "*bufptr" must be "NULL", or a pointer from malloc/realloc (with (atleast) *n size)
 *  - if it is stack allocated resize is "Undefined" best case is crash use "fgetstack" for that
 *
 * in putbatch "*bufptr" can be anything other than "NULL" (with (atleast) *n size).
 */
ptrdiff_t fgetbatch(str *bufptr, size_t *n, FILE *in, bool stpN);
ptrdiff_t fgetstack(str *bufptr, size_t *n, FILE *in);
ptrdiff_t fputbatch(cstr *bufptr, size_t *n, FILE *out, bool stpN);
// put stack is not needed, since we can write from stack witht the same buffer

/* trim extra \n and \r */
void trim_n(str buf, size_t *bufs);

/* "high-level" input functions */
#define DECLARE_INP_NUM_S(suffix, ty) ty inp##suffix##_s(cstr prompt, ty min, ty max);

DECLARE_INP_NUM_S(i, int)
DECLARE_INP_NUM_S(u, uint)
DECLARE_INP_NUM_S(d, double)
DECLARE_INP_NUM_S(l, long)

// Num inputs have a min-max of 10K, reason being ... nothing
// usually we take in that kind of numbers, over 10k the caller should be explicit
#define inpi() inpi_s("input an int: ", -10000, 10000)
#define inpu() inpu_s("input an unsigned: ", 0, 10000)
#define inpd() inpd_s("input a double: ", -10000, 10000)
#define inpl() inpl_s("input a long: ", -10000, 10000)

// used for char
typedef int (predicate)(int);
/* char input, allows predicate that returns "true" */
char inpc_s(cstr text, predicate *filter);

#define inpc() inpc_s("input an alphabetic char: ", (predicate*)isalpha)

/* true if c is [yYnN] */
static inline int y_or_n(int c) {
    int ch = tolower(c);
    return ch == 'y' || ch == 'n';
}
static inline int always_true(int _) {
    UNUSED(_);
    return 1;
}
// returns true on 'y' || 'Y', retry on anything not 'n' || 'N'
#define confirm(text) (tolower(inpc_s(text, y_or_n)) == 'y')

// string stuff - MALLOCS must free it after use 
// all consumes any extra from stdin, No re-try
// on fail it return "NULL" (ofc no mem loss)
#define inps() inps_s("input a line: \n")
// TODO : max length for this
str inps_s(cstr text);
// read_str does not malloc, it uses the input buffer 
str read_str(cstr msg, str buf, size_t bufs);

/* parse from string, return the consumed chars */
#define DEFINE_PARSE(ty) int parse_##ty(cstr text, ty* num);

DEFINE_PARSE(int)
DEFINE_PARSE(long)
DEFINE_PARSE(llong)

DEFINE_PARSE(uint)
DEFINE_PARSE(ulong)
DEFINE_PARSE(ullong)

DEFINE_PARSE(float)
DEFINE_PARSE(double)
DEFINE_PARSE(ldouble)
// TODO : remove these : 
#define parse_i parse_int
#define parse_l parse_long
#define parse_ll parse_llong
#define parse_u parse_uint
#define parse_ul parse_ulong
#define parse_ull parse_ullong
#define parse_f parse_float
#define parse_d parse_double
#define parse_ld parse_ldouble

#define try_parse_char(txt, val, ret) \
    do { \
        str txt_ = (txt); \
        char *val_ = (val); \
        size_t len = strlen(txt_); \
        if (len != 1) { \
            (ret) = false; \
            break; \
        } \
        *val_ = txt_[0]; \
        (ret) = true; \
    } while(0)

/* small generic helpers for parse */

#define parse_num(ty, text, num) parse_##ty(text, num)

#define try_parse(ty, txt, num, ret) \
    do { \
        str text = (txt); \
        ty *num_ = (num); \
        size_t len = strlen(text); \
        int ret_ = parse_##ty(text, num_); \
        (ret) = ret_ > 0 && len == (size_t)ret_; \
    } while(0)

#endif /* MY_IO_H */

