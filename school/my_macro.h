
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

#define _POSIX_C_SOURCE 200809L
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
#  define CLAMP(a, b, ty) (ty)MIN((a),(b)) // clamp a to b, return min, in type ty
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
#define mem_swap(ty, a, b) \
  do { \
    ty Tmp; size_t s = sizeof(ty); \
    memcpy(&Tmp, (a), s); \
    memcpy((a), (b), s); \
    memcpy((b), &Tmp, s); \
  } while(0)


// even operations can be treated as "tokens" soo nice
#define Strcmp(A, o, B) (strcmp((A), (B)) o 0)

// auto cast memory alloc
#define New(ty, n) ( (ty *) malloc((n) * sizeof(ty)) )
#define New_c(ty, n) ( (ty *) calloc((n), sizeof(ty)) )
#define Re_New(ty, old, n) ( (ty *) realloc((old), (n) * sizeof(ty)) )

/**
 * "cap" is the current capacity, by default it doubles
 * "NULL" = failed, anything else is a prt caller must free
 */
#if ZERO // original function, before macro
void *resize_buff(void *buf, size_t *cap, size_t size) {
    if (!cap || size == 0 || size > GB || *cap > GB) {
        errno = EINVAL;
        return NULL;
    }
    size_t new_cap = *cap ? *cap * 2 : BUF_LEN;
    if (*cap * size > SIZE_MAX >> 1) {
        errno = ENOMEM;
        return NULL;
    }
    void *p = realloc(buf, new_cap * size);
    if (!p) return NULL;
    *cap = new_cap;
    return p;
}
#endif
#define resize_buff(out, buf, cap, size) \
    do { \
        size_t *cap_p = (cap),  cap_,  size_, new_cap; \
        void *buf_ = (buf); \
        if (!cap_p || (size_ = (size)) == 0 || size_ > GB || (cap_ = *cap_p) > GB) { \
            errno = EINVAL; \
            (out) = NULL; \
            break; \
        } /* after this check it will NOT overflow in 64 bit systems */ \
        new_cap = cap_ ? cap_ * 2 : BUF_LEN; \
        (out) = realloc(buf_, new_cap * size_); \
        if (!(out)) { \
            errno = ENOMEM; \
            (out) = NULL; \
            break; \
        } \
        *(cap) = new_cap; \
    } while (0)

// never frees, dealloc must be handled by the user
//  - this is an unconditional grow, check before
#define TRY_GROW(buf, cap, size, out_ok_) \
    do { \
        void *buf_ptr_ = (buf), *ptr; \
        size_t temp_cap_ = *(cap),  elem_size_ = (size); \
        resize_buff(ptr, buf_ptr_, &temp_cap_, elem_size_); \
        if (ptr) { \
            (buf) = ptr; \
            *(cap) = temp_cap_; \
            (out_ok_) = true; \
        } else { \
            (out_ok_) = false; \
        } \
    } while (0)

// a proper name for this would be "if resizing the array failed"
#define IF_NGROW(Ty, buf, cap, count) \
    bool tested_bool_at_grow_ = true; /* this is exposed outside so only one of this macro can be used in one scope */ \
    do { /* inner scope not to expose the rest of the variables */ \
        size_t current_size_ = *(cap); \
        size_t current_count_ = (count); \
        void *buf_ptr_ = (buf), *p; \
        if (!buf_ptr_ || current_size_ < 4u || current_size_ < current_count_ + 3u) { \
            resize_buff(p, buf_ptr_, &current_size_, sizeof(Ty)); \
            if (p) { \
                (buf) = p; \
                *(cap) = current_size_; \
                tested_bool_at_grow_ = false; \
            } \
        } else { \
            tested_bool_at_grow_ = false; \
        } \
    } while (0); \
    if (!tested_bool_at_grow_) {} else /* so after the macro we can do out custom handling */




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

/**
 * this is insainly unsafe
 * - what if the condition's result is not 0 or 1 ...
 */
#define IF(cond, t, f) CAT(IF_, cond)(t, f)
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
#define FMT_ptrdiff_t FMT_size_t

/**
 * Compile time switch !!!!!!
 * since this is a macro, but just a concat, it is really easy to extend to anything new from other files
 * - could make it safer, with default fallback (here it could be just an error print at compiletime)
 * - but that would need much more checking prop. __VA_ARGS__ so pain ...
 */
#define SWITCH(cond) CAT(SWITCH_, cond)
#define SWITCH_FMT(ty) CAT(FMT_, ty)

/* "high level wrappers" */
#define printF(ty, val) printf(SWITCH_FMT(ty) "\n", val)
#define VAR(ty, name, val) ty name = val;

/* print a pointer, if null print error */
#define printP(ty, ptr) \
    do { \
        ty *ptr_ = (ptr); \
        if (!ptr_) { \
            perror("expected \""#ty"\" ptr, got Null"); \
        } else { \
            printF(ty, *ptr_); \
        } \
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

/* Current index; valid only inside an arr_foreach/arr_foreach_p body. */
#define arr_for_i ((size_t)(arr_ptr_ - arr_start_))

/* for x times */
#define forx(count) for (size_t i = 0, for_end_ = (count); i < for_end_; i++)

/* print an array, in one line */
#define arr_print(ty, arr, len) \
    arr_print_fmt(ty, SWITCH_FMT(ty), arr, len)

/* fmt must be a compile time Known */
#define arr_print_fmt(ty, fmt, arr, len) \
    do { \
        size_t len_ = (len); \
        fputs(#arr ") : [", stdout); \
        arr_foreach(ty, var, (arr), len_) { \
            if (arr_for_i != len_-1) \
                printf(fmt ", ", var); \
            else \
                printf(fmt, var); \
        } \
        puts("]"); \
    } while (0)

/* print an array, each item in a new line */
#define arr_print_n(ty, arr, len) \
    arr_foreach(ty, var, (arr), (len)) \
        printf("idx "FMT_size_t") : "SWITCH_FMT(ty)"\n", arr_for_i, var);


#endif /* MY_MACRO */

