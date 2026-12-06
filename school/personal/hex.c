#include "my_utils.h"
#include "my_io.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

#define BUF 16
#define HLF (BUF / 2)
#define SCRATCH 64

/* ---------------- alphabets ---------------- */

static const char B64AL[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* Printable ASCII, minus '|' (hexdump delimiter), space, quotes, backslash.
 * 90 symbols -> bases up to 90. */
static const char MASTER[] =
    "0123456789"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "!#$%&()*+,-./:;<=>?@[]^_`{}~";

#define MAX_BASE (sizeof(MASTER) - 1)   /* 90 */

static void get_alphabet(unsigned basec, char *out, size_t outsz) {
    if (basec == 64 && outsz >= 65) {
        memcpy(out, B64AL, 64);
        out[64] = '\0';
        return;
    }
    size_t n = basec;
    if (n > MAX_BASE) n = MAX_BASE;
    if (n >= outsz) n = outsz - 1;
    memcpy(out, MASTER, n);
    out[n] = '\0';
}

static int is_pow2(unsigned x) { return x >= 2 && !(x & (x - 1)); }

/* Number of base-`basec` digits needed to represent any `len`-byte value.
 * Equivalent to ceil(len*8 / log2(basec)), done with integer arithmetic:
 * repeatedly divide (256^len - 1) by basec and count steps.              */
static size_t digits_for(size_t len, unsigned basec) {
    if (len == 0) return 1;
    if (len > BUF) len = BUF;               /* defensive */

    unsigned char tmp[BUF];
    memset(tmp, 0xFF, len);

    size_t nlen = len, n = 0;
    while (nlen > 0) {
        unsigned rem = 0;
        for (size_t i = 0; i < nlen; i++) {
            unsigned cur = rem * 256u + tmp[i];
            tmp[i] = (unsigned char)(cur / basec);
            rem = cur % basec;
        }
        n++;
        size_t s = 0;
        while (s < nlen && tmp[s] == 0) s++;
        if (s) { memmove(tmp, tmp + s, nlen - s); nlen -= s; }
    }
    return n ? n : 1;
}

/* ---------------- bit-packing (pow2 bases) ---------------- */

static size_t bytes_to_base_bits(const unsigned char *in, size_t len, unsigned basec, const char *alphabet, char *out, size_t outcap) {
    unsigned k = 0;
    for (unsigned t = basec; t > 1; t >>= 1) k++;
    unsigned mask = basec - 1;
    unsigned acc = 0, nbits = 0;
    size_t o = 0;
    for (size_t i = 0; i < len; i++) {
        acc = (acc << 8) | in[i];
        nbits += 8;
        while (nbits >= k) {
            nbits -= k;
            if (o + 1 < outcap) out[o] = alphabet[(acc >> nbits) & mask];
            o++;
        }
        acc &= (1u << nbits) - 1; /* keep only un-emitted bits */
    }
    if (nbits && o + 1 < outcap)
        out[o++] = alphabet[(acc << (k - nbits)) & mask];
    if (o < outcap) out[o] = '\0';
    return o;
}

/* ---------------- big-integer (any base) ---------------- */

static size_t bytes_to_base(const unsigned char *in, size_t len, unsigned basec, const char *alphabet, char *out, size_t width) {
    if (basec < 2 || basec > MAX_BASE || !out) return 0;

    unsigned char num_s[SCRATCH];
    char rev_s[SCRATCH * 8 + 1];
    unsigned char *num = num_s;
    char *rev = rev_s;
    int heap = 0;

    if (len > sizeof num_s || width >= sizeof rev_s) {
        num = malloc(len ? len : 1);
        rev = malloc(width + 1);
        if (!num || !rev) { free(num); free(rev); return 0; }
        heap = 1;
    }
    if (len) memcpy(num, in, len);
    size_t nlen = len;

    size_t s = 0;
    while (s < nlen && num[s] == 0) s++;
    if (s) { memmove(num, num + s, nlen - s); nlen -= s; }

    size_t nrev = 0;
    while (nlen > 0) {
        unsigned rem = 0;
        for (size_t i = 0; i < nlen; i++) {
            unsigned cur = rem * 256u + num[i];
            num[i] = (unsigned char)(cur / basec);
            rem = cur % basec;
        }
        if (nrev >= width) goto fail;
        rev[nrev++] = alphabet[rem];
        s = 0;
        while (s < nlen && num[s] == 0) s++;
        if (s) { memmove(num, num + s, nlen - s); nlen -= s; }
    }

    {
        size_t pad = width > nrev ? width - nrev : 0;
        size_t o = 0;
        for (size_t i = 0; i < pad; i++) out[o++] = alphabet[0];
        for (size_t i = nrev; i-- > 0; ) out[o++] = rev[i];
        out[o] = '\0';
        if (heap) { free(num); free(rev); }
        return o;
    }
fail:
    if (heap) { free(num); free(rev); }
    return 0;
}

/* ---------------- unified entry point ---------------- */

static size_t convert_block(const unsigned char *in, size_t len, unsigned basec, const char *alphabet, char *out, size_t width) {
    size_t o;
    if (is_pow2(basec) && basec <= 64)
        o = bytes_to_base_bits(in, len, basec, alphabet, out, width + 1);
    else
        o = bytes_to_base(in, len, basec, alphabet, out, width);

    if (o > width) o = width;
    if (o < width) { /* defensive: should not happen */
        memmove(out + (width - o), out, o);
        for (size_t i = 0; i < width - o; i++) out[i] = alphabet[0];
        o = width;
    }
    out[o] = '\0';
    return o;
}

/* ---------------- hexdump ---------------- */

int print_a_file(FILE *fp, FILE *out, unsigned basec, const char *alphabet) {
    char buf[BUF];
    size_t cnt = 0;
    unsigned long addr = 0;
    char b64buf[BUF * 8 + 1];
    size_t width_outer = digits_for(BUF, basec);

    while ((cnt = fread(buf, 1, BUF, fp)) > 0) {
        if (ferror(fp)) return 1;

        fprintf(out, "%08lx  ", addr);

        int i;
        for (i = 0; i < (int)MIN(cnt, HLF); i++) {
            fprintf(out, "%02x", buf[i] & 0xff);
            fputc(' ', out);
        }
        for (; i < HLF; i++) fputs("   ", out);
        fputc(' ', out);
        for (; i < (int)cnt; i++) {
            fprintf(out, "%02x", buf[i] & 0xff);
            fputc(' ', out);
        }
        for (; i < BUF; i++) fputs("   ", out);

        /* --- base-N column --- */
        size_t width_inner = digits_for(cnt, basec);
        convert_block((unsigned char *)buf, cnt, basec, alphabet,
                      b64buf, width_inner);
        fputc(' ', out);
        fputc('|', out);
        fputs(b64buf, out);
        for (size_t w = width_inner; w < width_outer; w++) fputc(' ', out);
        fputc('|', out);

        /* --- ascii column --- */
        fputc('|', out);
        for (i = 0; i < (int)cnt; i++)
            fputc(isprint((unsigned char)buf[i]) ? buf[i] : '.', out);
        for (; i < BUF; i++) fputc(' ', out);
        fputc('|', out);
        fputc('\n', out);

        addr += cnt;
    }
    return 0;
}

/* ---------------- standalone converter ---------------- */

void toBase(FILE *in, FILE *out, unsigned basec, const char *alphabet) {
    unsigned char buf[BUF];
    size_t cnt;

    if (is_pow2(basec) && basec <= 64) {
        /* continuous bit-packing -> standard stream base64/32/16/... */
        unsigned k = 0;
        for (unsigned t = basec; t > 1; t >>= 1) k++;
        unsigned mask = basec - 1;
        unsigned acc = 0, nbits = 0;
        while ((cnt = fread(buf, 1, BUF, in)) > 0) {
            for (size_t i = 0; i < cnt; i++) {
                acc = (acc << 8) | buf[i];
                nbits += 8;
                while (nbits >= k) {
                    nbits -= k;
                    fputc(alphabet[(acc >> nbits) & mask], out);
                }
                acc &= (1u << nbits) - 1;
            }
        }
        if (nbits) fputc(alphabet[(acc << (k - nbits)) & mask], out);
        fputc('\n', out);
    } else {
        /* per-block big-integer (continuous would be O(n^2) over the stream) */
        while ((cnt = fread(buf, 1, BUF, in)) > 0) {
            size_t width = digits_for(cnt, basec);
            char tmp[BUF * 8 + 1];
            bytes_to_base(buf, cnt, basec, alphabet, tmp, width);
            fputs(tmp, out);
            fputc(' ', out);
        }
        fputc('\n', out);
    }
}

/* ---------------- main ---------------- */

int main(int argc, cstr *argv) {
    unsigned basec = 64;

    shift_args(&argc, &argv); /* drop program name */

    /* optional -b<base> or -b <base> */
    while (argc > 0) {
        cstr opt = *argv;
        if (!opt || opt[0] != '-' || opt[1] != 'b') break;
        shift_args(&argc, &argv);
        int b = 0;
        if (opt[2]) {
            b = atoi(opt + 2);
        } else if (argc > 0) {
            cstr val = *argv;
            shift_args(&argc, &argv);
            b = atoi(val);
        }
        if (b >= 2 && b <= (int)MAX_BASE) basec = (unsigned)b;
        else fprintf(stderr, "hex: base %d out of range [2,%zu]\n",
                     b, MAX_BASE);
    }

    char alphabet[257];
    get_alphabet(basec, alphabet, sizeof alphabet);

    if (argc == 0) {
        toBase(stdin, stdout, basec, alphabet);
        return 0;
    }

    int ret = 0;
    while (argc > 0) {
        cstr *argp = shift_args(&argc, &argv);
        if (!argp || !*argp) break;
        FILE *fp = fopen(*argp, "rb");
        if (!fp) {
            fprintf(stderr, "File (%s) open: %s\n", *argp, strerror(errno));
            ret++;
            continue;
        }
        fprintf(stdout, "File: %s\n", *argp);
        ret += print_a_file(fp, stdout, basec, alphabet);
        fclose(fp);
    }
    return ret;
}

