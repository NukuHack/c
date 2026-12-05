// "A kezdeti méret 16 bájt."
#define BUF_LEN 16

#include "my_utils.h"
#include "my_io.h"
#include "my_cmd.h"
/* Több fájlba tagold a forrás kódodat! */

typedef struct RleBlokk {
    char karakter;          // Az ismétlődő karakter
    int darabszam;          // Hányszor ismétlődik egymás után
} RleBlokk;
typedef struct TomoritettAdat {
    int blokkok_szama;      // A dinamikus tömb aktuális mérete
    unsigned int checksum;  // Az adatintegritást védő ellenőrző összeg
    RleBlokk* blokkok;      // Dinamikusan foglalt tömb a blokkoknak
} TomoritettAdat;

TomoritettAdat *tomorit(const char* nyers_szoveg);
char* kitomorit(const TomoritettAdat* adat);

// "Olvasható, átlátható forráskód!" - how should I do that ?
// ...

#define Adat TomoritettAdat /* nicer name */
Adat *parse_adat(str raw);

size_t length(const Adat* adat) {
    if (!adat) return 0;
    RleBlokk *arr = adat->blokkok, *end = arr + adat->blokkok_szama, b;
    if (!arr) return 0;
    size_t len = 0;
    while (arr != end) { /* "A függvény számolja ki a szükséges végleges string hosszát" */
        b = *arr;
        len += (size_t)b.darabszam;
        arr++;
    }
    return len;
}
size_t comp_length(const Adat* adat) {
    if (!adat) return 0;
    size_t len = 50; //strlen("HEADER: "/*FMT_int*/";CS:"/*FMT_uint*/"\n"); // 20 or so for nums + safety
    len += 16 * (size_t)adat->blokkok_szama; // strlen(/*FMT_uint*/";"/*FMT_int*/"\n"); // 255;2147483647\n -> 3 + 1 + 11 + 1 = at max 16 / line
    return len;
}
str stringify_adat(const Adat *adat) {
    if (!adat) return NULL;
    RleBlokk *arr = adat->blokkok, *end = arr + adat->blokkok_szama, b;
    if (!arr) return NULL;
    size_t len = comp_length(adat);
    str txt = New(char, len + 1);
    if (!txt) return NULL;

    str set = txt;
    // HEADER: <blokkok_szama>;CS:<kiszámított_checksum>
    set += sprintf(set, "HEADER: "FMT_int";CS:"FMT_uint"\n", adat->blokkok_szama, adat->checksum);
    while (arr != end) {
        b = *arr;
        // <karakter_ascii_kodja>;<darabszam>
        // uint so parsing is easier (no negatives)
        //  - 2 step convert, so negative stays "real" data, not a giant 32bit num
        set += sprintf(set, FMT_uint";"FMT_int"\n", (uint)(uchar)b.karakter, b.darabszam);
        arr++;
    }
    *set = '\0';
    return txt;
}
long check_sum(const Adat *adat) {
    if (!adat) return -1;
    RleBlokk *arr = adat->blokkok, *end = arr + adat->blokkok_szama, b;
    if (!arr) return -1;
    long cs = 0;
    while (arr != end) {
        b = *arr;
        cs *= 31;
        cs += (uint)(uchar)b.karakter + (uint)b.darabszam;
        cs %= 1000000007;
        arr++;
    }
    return (uint)cs;
}

void print_header(const Adat *adat) {
    long ch = check_sum(adat);
    size_t len = length(adat);
    bool edited = adat->checksum != ch;
    fprintf(stdout, "Parsed Adat : \n"
            "check:'"FMT_uint"' calculated check:'"FMT_long"'\n"
            "it "FMT_str" manually edited\n"
            "block-count:'"FMT_int"' char-len:'"FMT_size_t"'\n",
            adat->checksum, ch,
            edited?"was":"wasn't",
            adat->blokkok_szama, len
        );
}

str read_from(const char *arg, bool decomp) {
    str var = read_from_arg(arg);
    if (!var) {
        perror("inp str"); // "Ha a fájl nem létezik vagy üres, a program írjon ki hibaüzenetet"
        return NULL;
    }
    if (decomp) {
        Adat *adat = parse_adat(var);
        destroy(var);
        if (!adat) return NULL;
        str raw_txt = kitomorit(adat);
        destroy(adat->blokkok);
        destroy(adat);
        if (!raw_txt) {
            perror("decomp failed");
            return NULL;
        }
        var = raw_txt;
    }
    return var;
}

bool write_to(cstr arg, const Adat *adat, bool comp) {
    str txt = NULL;
    if (comp) {
        txt = stringify_adat(adat);
    } else {
        txt = kitomorit(adat);
    }
    if (!txt) return false;
    bool ret = write_to_arg(arg, txt);
    destroy(txt);
    if (!ret) {
        if (!errno) errno = EINVAL;
        perror("write failed");
    }
    return ret;
}

int main(int argc, cstr *argv) {
    bool ret = 1;
    goto body;
memch:;
#if defined(MEMCHECK)
    check_mem_freed(); // mem leak check
#endif
    return ret;
body:;
/*
5. részfeladat: Main és statisztika
A program a parancssori argumentumként beolvasott fájlt
  olvassa be
  tömörítse
  írja ki fájlba : <eredeti_fajlnev>.archive
  olvassa vissza a tömörített állományt
  ellenőrizze az adatintegritást majd
  végezze el a kitömörítést
*/
    cstr arg = *shift_args(&argc, &argv);
    if (!argc) {
        fprintf(stdout, "Usage %s <input-file>\n", arg);
        goto memch;
    }
    arg = *shift_args(&argc, &argv); // file as arg input

    str txt = read_from(arg, false); // read-in
    if (!txt) goto memch;

    Adat *adat = tomorit(txt);
    size_t og_len = strlen(txt); // save for later "compression rate"
    if (!adat) {
        destroy(txt);
        fputs("could not compress\n", stderr);
        goto memch;
    }
    str archive = change_ext(arg, ".archive"); // "Mentés (<eredeti_fajlnev>.archive)"
    ret = write_to(archive, adat, true); // write it out, with compression
    destroy(adat->blokkok);
    destroy(adat);
    if (!ret) {
        destroy(txt);
        destroy(archive);
        fputs("could not write\n", stderr);
        goto memch;
    }
    size_t file_len = file_length(archive);
    str txt2 = read_from(archive, true); // read it in, if bad fail underneath
    destroy(archive);
    if (!txt2) {
        destroy(txt);
        fputs("could not read back\n", stderr);
        goto memch;
    }
    bool eq = Strcmp(txt2, ==, txt);
    double rate = (double)file_len / (double)og_len * 100;
    destroy(txt2);
    destroy(txt);
    
    if (eq) {
        printf("The original ("FMT_size_t"b), and the compressed ("FMT_size_t
                "b) data match, compressed size : '%.2lf%%'\n", og_len, file_len, rate);
    } else {
        printf("BUG the original ("FMT_size_t"b), and the compressed ("FMT_size_t
                "b) data Doesn't match, compressed size : '%.2lf%%'\n", og_len, file_len, rate);
    }

    goto memch;
}

int main_t(void) {
    bool ret = 1;
    goto body;
memch:;
#if defined(MEMCHECK)
    check_mem_freed();
#endif
    return ret;
body:;
    str inp = inps_s("Input file (default stdin): ");
    bool decomp = confirm("encoded? y/n: ");
    str txt = read_from(inp, decomp);
    destroy(inp);
    if (!txt) {
        goto memch;
    }

    Adat *adat = tomorit(txt);
    destroy(txt);
    if (!adat) {
        fputs("could not compress\n", stderr);
        goto memch;
    }
    print_header(adat);

    str out = inps_s("Output file: ");
    bool comp = confirm("compress? y/n: ");
    ret = write_to(out, adat, comp);
    destroy(out);
    destroy(adat->blokkok);
    destroy(adat);

    goto memch;
}

cstr next_line(str *text) {
    size_t len = strlen(*text);
    str nil = memchr(*text, '\n', len);
    if (!nil) return NULL;
    *nil = '\0';
    str f = *text;
    *text = nil + 1;
    return (cstr)f;
}
#define advance(line, p) \
    do { \
        ptrdiff_t evaled_ = (ptrdiff_t)(p); \
        if (!evaled_) { \
            perror("no number data"); \
            goto ending; \
        } else if (evaled_< 0) { \
            perror("bad number data"); \
            goto ending; \
        } else { \
            line += evaled_; \
        } \
    } while (0)
Adat *parse_adat(str raw) {
    size_t len = 0;
    cstr line = NULL;
    if (!raw || !(len = strlen(raw)) || !(line = next_line(&raw))) {
        fputs("no input\n", stderr);
        return NULL;
    }
    Adat *adat = New_c(Adat, 1);
    if(!adat) {
        perror("adat, malloc");
        return NULL;
    }
    line += strlen("HEADER: ");
    int count = 0;
    advance(line, parse_i(line, &count));
    if (count < 0) {
        fputs("bad block count\n", stderr);
        goto ending;
    }
    line += strlen(";CS:");
    long check = 0;
    advance(line, parse_l(line, &check));
    
    RleBlokk b = {0}, *arr = New_c(RleBlokk, (size_t)count);
    if (!arr) {
        destroy(adat);
        perror("malloc");
        return NULL;
    }
    adat->blokkok = arr;
    while ((line = next_line(&raw))) {
        if (*line == '\0') continue;
        if (arr - adat->blokkok >= count) {
            fprintf(stderr, "too many blocks (expected %d)\n", count);
            goto ending;
        }
        int tmpc = 0; uint tmpu = 0;
        advance(line, parse_i(line, &tmpc));
        if (tmpc <= 0 || tmpc > UCHAR_MAX) {
            fputs("bad char code\n", stderr);
            goto ending;
        }
        b.karakter = (char)(uchar)tmpc;
        line++; // the middle ';'
        advance(line, parse_u(line, &tmpu));
        b.darabszam = (int)tmpu;
        *arr = b;
        arr++;
    }
    adat->blokkok_szama = (int)(arr - adat->blokkok);

    long cs = check_sum(adat);
    if (cs < 0) {
        fputs("adat, checksum\n", stderr);
        goto ending;
    } else if (cs != check) { /* "Beolvasáskor a program számolja újra a checksumot a beolvasott blokkokból." */
        fprintf(stderr, "adat, checksum edited (og: "FMT_long", new: "FMT_long"), aborting!!\n", cs, check);
        goto ending;
    }

    adat->checksum = (uint)cs; 
    return adat;
ending:;;
    if (adat->blokkok)
        destroy(adat->blokkok);
    destroy(adat);
    return NULL;
}

str kitomorit(const Adat* adat) {
    if (!adat) return NULL;
    size_t len = length(adat);
    if (!len) return NULL;
    str txt = New(char, len + 1);
    if (!txt) return NULL;

    RleBlokk *arr = adat->blokkok, *end = arr + adat->blokkok_szama, b;
    if (!arr) {
        destroy(txt);
        return NULL;
    }
    //size_t cur = 0;
    str set = txt;
    while (arr != end) {
        b = *arr;
        // memset(txt + cur, b.karakter, (size_t)b.darabszam); // nicer version
        while (0 < b.darabszam--)
            *set++ = b.karakter;
        //cur += (size_t)b.darabszam;
        arr++;
    }
    *set = '\0';
    return txt;
}


// might fail -> NULL
// otherwise this needs freeing
Adat *tomorit(const char* txt) {
    size_t len = 0;
    if (!txt || !(len = strlen(txt))) {
        fputs("no input\n", stderr);
        return NULL;
    }
    Adat *adat = New_c(Adat, 1);
    if(!adat) {
        perror("adat, malloc");
        return NULL;
    }

    size_t cap = 0;
    RleBlokk b = { *txt++, 1 };

    for (;; txt++) {
        if (*txt == b.karakter) {
            b.darabszam++;
            continue;
        }
        /* character changed OR end-of-string */
        IF_NGROW(RleBlokk, adat->blokkok, &cap, (size_t)adat->blokkok_szama) {
            perror("adat, grow");
            goto ending;
        }
        adat->blokkok[adat->blokkok_szama++] = b;
        // end-of-string
        if (!*txt) break;
        
        b.karakter = *txt;
        b.darabszam = 1;
    }

    long cs = check_sum(adat);
    if (cs < 0) {
        fputs("adat, checksum\n", stderr);
        goto ending;
    }

    adat->checksum = (uint)cs; 
    return adat;
ending:;;
    if (adat->blokkok)
        destroy(adat->blokkok);
    destroy(adat);
    return NULL;
}

