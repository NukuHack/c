
#if !defined(MY_MACRO)
#define MY_MACRO

/**
 * Why use Rust if we can use MACRO-s
 *  - the actual "zero const abstraction" !
 *  - perfectly compile time
 */

#if !defined(ZERO)
// so i have sintax highlight in "if 0"
#  define ZERO 0
#endif /* ZERO */

#if !defined(NOOP)
#  define NOOP
#endif /* NOOP - do nothing */

#if ZERO
#  define __STDC_WANT_LIB_EXT1__ 1 // this adds "safe" methods from std
#endif

#if ZERO
#  define _POSIX_C_SOURCE 200809L
#endif

/* "import std::*;" */
#include <stdio.h> // io
#include <stdbool.h> // bool
#include <stddef.h> // size_t, ptrdiff_t aka ssize_t
#include <stdlib.h> // basic memory & NULL
#include <string.h> // batch mem op
#include <stdint.h> // for max sizes
#include <errno.h> // error mainly for "EOF" and "errno" at builtin stuff

#if !defined(BUF_LEN)
#     define BUF_LEN 128
#endif /* BUF_LEN */

// only destroys pointers, files need different handling
#if !defined(destroy) && !defined(destroy_arr)
#    define destroy(x) do { void *ptr__ = (x); if (ptr__) free(ptr__); (x) = NULL; } while(0)
#    define destroy_arr(a, len) \
      do { \
        void **arr_ = (void**)(a); /* this is theoretically undefined-behaviour but for now it's fine */ \
        size_t count_ = (size_t)(len); \
        if (arr_ && count_) { \
            forx(count_) destroy(arr_[i]); \
            destroy(arr_); \
        } \
      }  while (0)
#endif /* destroy */

// array size + length 
#if !defined(ARR_L) && !defined(ARR_S)
#  define ARR_L(x) x, ARR_S(x) /* basic */
#  define ARR_LM(x) x, ARR_S(x)-1 /* if we reserve one last for nil */
#  define ARR_Str(x) x, strlen(x) /* basic string */
#  define ARR_S(x) (sizeof(x)/sizeof(x[0])) /* just size of stack alloc-ed arr */
#endif /* ARR_L and ARR_S */

// evaulates values multiple times, careful with the calling
#if !defined(CLAMP)
#  define CLAMP(a, b, Ty) (Ty)MIN((a),(b)) // clamp a to b, return min, in type Ty
#endif
#if !defined(MIN) && !defined(MAX) && !defined(ABS)
#  define MIN(a, b) ((a) < (b) ? (a) : (b))
#  define MAX(a, b) ((a) > (b) ? (a) : (b))
#  define ABS(a) ((a) < 0 ? -(a) : (a))
#  define MIN_D(a, b) MIN(*a, *b)
#  define MAX_D(a, b) MAX(*a, *b)
#endif /* MIN-MAX-ABS */

#if !defined(LLU) && !defined(LL) && !defined(LU)
#  define ULL long long unsigned int
#  define LLU ULL
#  define LL long long int
#  define UL long unsigned int
#  define LU UL
// basic :
#  define llong long long
#  define ulong UL
#  define ullong ULL
#endif /* LLU-LL-LU */

#if !defined(UINT_TYPE) && !defined(uint)
#  define UINT_TYPE
   typedef unsigned int uint;
#  define uint uint
#endif /* UINT_TYPE */

#if !defined(LDOUBLE_TYPE) && !defined(ldouble)
#  define LDOUBLE_TYPE
   typedef long double ldouble; // TODO : change this to a better name
#  define ldouble ldouble
#endif /* LDOUBLE_TYPE */

#if !defined(STR_TYPE) && !defined(str)
#  define STR_TYPE
   // since preprocessor does not like "char*"
   typedef char *str;
   typedef const char *cstr;
   typedef unsigned char uchar;
#  define str str
#  define cstr cstr
#  define uchar uchar
#endif /* STR_TYPE */

#if !defined(KB) && !defined(MB) && !defined(GB) // rest not listed
extern const char *const units[]; // in code
// yes i know they "should be" called like "kibibyte" for 1024 multipliers
// but usually they are called "kilobyte" even if those should be just powers of 10 
// #define B 1L        //  byte      2**0
#  define KB 1024ULL   // kilobyte   2**10
#  define MB (KB * KB) // megabyte   2**20
#  define GB (MB * KB) // gigabyte   2**30
#  define TB (GB * KB) // terrabyte  2**40
#  define PB (TB * KB) // petabyte   2**50
#  define EB (PB * KB) // exabyte    2**60
#  define ZB (EB * KB) // zettabyte  2**70
#  define YB (ZB * KB) // yottabyte  2**80
#  define RB (YB * KB) // ronnabyte  2**90
#  define QB (RB * KB) // qettabyte  2**100
// btw, might overflow some systems, this should be in a 128-bit u-int
#endif


/* swap the data of 2 pointers */
#define mem_swap(Ty, a, b) \
  do { \
    Ty Tmp; size_t s = sizeof(Ty); \
    memcpy(&Tmp, (a), s); \
    memcpy((a), (b), s); \
    memcpy((b), &Tmp, s); \
  } while(0)


// even operations can be treated as "tokens" soo nice
#define Strcmp(A, o, B) (strcmp((A), (B)) o 0)

// auto cast memory alloc
#define New(Ty, n) ( (Ty *) malloc((size_t)(n) * sizeof(Ty)) )
#define New_c(Ty, n) ( (Ty *) calloc((size_t)(n), sizeof(Ty)) )
#define Re_New(Ty, old, n) ( (Ty *) realloc((old), (size_t)(n) * sizeof(Ty)) )

/**
 * "cap" is the current capacity, by default it doubles
 * "NULL" = failed, anything else is a prt caller must free
 */
static inline void *resize_buff(void *buf, size_t *cap, size_t size) {
    size_t cap_, new_cap;
    /* after this check it will NOT overflow on 64-bit systems */
    if (!cap || !size || size > GB || (cap_ = *cap) > GB) {
        errno = EINVAL;
        return NULL;
    }
    new_cap = MAX(cap_ << 1, BUF_LEN);
    void *new_buf = realloc(buf, new_cap * size);
    if (!new_buf) {
        errno = ENOMEM;
        return NULL;
    }
    *cap = new_cap;
    return new_buf;
}


/* this is the overhead for : insertion, null term for strings etc ... */
#if !defined(IF_NGROW_OVERHEAD)
#    define IF_NGROW_OVERHEAD 3u
#endif /* IF_NGROW_OVERHEAD */

// a proper name for this would be "if resizing the array failed"
#define IF_NGROW(Ty, buf, cap, count) \
    bool bool_at_grow_ = true; /* this is exposed outside so only one of this macro can be used in one scope */ \
    { /* inner scope not to expose the rest of the variables */ \
        size_t c_cap_ = *(cap),  c_count_ = (count); \
        void *buf_ptr_ = (buf), *p_; \
        if (!buf_ptr_ || c_cap_ < c_count_ + IF_NGROW_OVERHEAD) { \
            p_ = resize_buff(buf_ptr_, &c_cap_, sizeof(Ty)); \
            if (p_) { \
                (buf) = p_; \
                *(cap) = c_cap_; \
                bool_at_grow_ = false; \
            } \
        } else bool_at_grow_ = false; \
    } \
    if (!bool_at_grow_) {} else /* so after the macro we can do out custom handling */


#define UNUSED(x) (void)(x) /* to avoid unused warnings */

#if !defined(IO)
#  define IO stdin,stdout
#endif /* IO */


/* Basic string concat .. yet sooo powerful */
#define CAT_I(a, b) a##b
#define CAT(a, b) CAT_I(a, b)

/* bool */
#define NOT(c) CAT(NOT_, c)
#define NOT_0 1
#define NOT_1 0

/* Normalize any expression to 0 or 1 before pasting */
#define BOOL(x) NOT(NOT(x))
#define IF(cond, t, f) CAT(IF_, BOOL(cond))(t, f)
#define IF_0(t, f) f
#define IF_1(t, f) t
#define IF_T(cond, t) IF(cond, t, NOOP)
#define IF_F(cond, f) IF(cond, NOOP, f)



#define FMT_bool "%.1d"
#define FMT__Bool FMT_bool
#define FMT_int "%d"
#define FMT_long "%ld"
#define FMT_llong "%lld"
#define FMT_double "%lf"
#define FMT_char "%c"
#define FMT_str "%s"
#define FMT_cstr FMT_str
#define FMT_uint "%u"
#define FMT_ulong "%lu"
#define FMT_ullong "%llu"
#define FMT_float "%f"
#define FMT_short FMT_int
#define FMT_size_t "%zu"
#define FMT_ptrdiff_t "%td"

/**
 * Compile time switch !!!!!!
 * since this is a macro, but just a concat, it is really easy to extend to anything new from other files
 * - could make it safer, with default fallback (here it could be just an error print at compiletime)
 * - but that would need much more checking prop. __VA_ARGS__ so pain ...
 */
#define SWITCH(cond) CAT(SWITCH_, cond)
#define SWITCH_FMT(Ty) CAT(FMT_, Ty)

/* "high level wrappers" */
#define printF(Ty, val) printf(SWITCH_FMT(Ty) "\n", val)
#define VAR(Ty, name, val) Ty name = val;

/* print a pointer, if null print error */
#define printP(Ty, ptr) \
    do { \
        Ty *ptr_ = (ptr); \
        if (!ptr_) fprintf(stderr, "expected \""#Ty"\" ptr, got Null\n"); \
        else printF(Ty, *ptr_); \
    } while (0)




// "array" macros
#define arr_reverse(Ty, arr, len) \
    do { \
        size_t len_ = (size_t)(len); \
        Ty *ar_ = (arr); \
        if (ar_ != NULL && len_ >= 2u) \
        forx(len_ / 2u) { \
            Ty tmp = ar_[i]; \
            ar_[i] = ar_[len_ - i - 1u]; \
            ar_[len_ - i - 1u] = tmp; \
        } \
    } while (0)

/**
 * only one foreach, can't put one inside another (like 2d foreach)
 * adds the star, so if input "Ty" has "*", this will break
 */
#define arr_foreach(Ty, var, arr, len) \
    for (Ty var, *arr_start_ = (Ty *)(arr), *arr_ptr_ = arr_start_, \
         *arr_end_ = arr_start_ ? arr_start_ + (size_t)(len) : arr_start_; \
         arr_ptr_ != arr_end_ && ((var = *arr_ptr_), 1); arr_ptr_++)

#define arr_foreach_p(Ty, var, arr, len) \
    for (Ty *var, *arr_start_ = (Ty *)(arr), *arr_ptr_ = arr_start_, \
         *arr_end_ = arr_start_ ? arr_start_ + (size_t)(len) : arr_start_; \
         arr_ptr_ != arr_end_ && ((var = arr_ptr_), 1); arr_ptr_++)


//void arr_fill(int *arr, size_t len);
//decided to evaluate "val" each set, so random will work
#define arr_fill(Ty, arr, len, val) \
    arr_foreach_p(Ty, var, arr, len) \
        *var = val;


/* Current index; valid only inside an arr_foreach/arr_foreach_p body. */
#define arr_for_i ((size_t)(arr_ptr_ - arr_start_))

/* for x times */
#define forx(count) for (size_t i = 0, for_end_ = (count); i < for_end_; i++)

/* print an array, in one line */
#define arr_print(Ty, arr, len) \
    arr_print_fmt(Ty, SWITCH_FMT(Ty), arr, len)

/* fmt must be a compile time Known */
#define arr_print_fmt(Ty, fmt, arr, len) \
    do { \
        size_t len_ = (len); \
        fputs(#arr ") : [", stdout); \
        arr_foreach(Ty, var, (arr), len_) { \
            if (arr_for_i != len_-1) \
                printf(fmt ", ", var); \
            else printf(fmt, var); \
        } \
        puts("]"); \
    } while (0)

/* print an array, each item in a new line */
#define arr_print_n(Ty, arr, len) \
    arr_foreach(Ty, var, (arr), (len)) \
        printf("idx "FMT_size_t") : "SWITCH_FMT(Ty)"\n", arr_for_i, var);


#endif /* MY_MACRO */

