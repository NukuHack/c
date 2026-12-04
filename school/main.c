// "A kezdeti méret 16 bájt."
#define BUF_LEN 16

#include "my_utils.h"
#include "my_io.h"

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
    str var = NULL;
    size_t len = 0;
    if (is_space(arg)) {
        var = inps_s(NULL);
        if (!var) {
            perror("inp str");
            return NULL;
        }
        len = strlen(var);
    } else {
        FILE *fp = fopen(arg, "rb"); // b so stupid windows won't complain
        if (!fp) {
            perror("file open"); // "Ha a fájl nem létezik vagy üres, a program írjon ki hibaüzenetet"
            return NULL;
        }
        size_t cap = 0;
        // here we assume that the user does not want to read in a file bigger than their ram
        ptrdiff_t red = fgetbatch(&var, &cap, fp, false);
        fclose(fp);
        if (red == 0) {
            destroy(var);
            fputs("no file data\n", stderr);
            return NULL;
        } else if (red < 0) {
            destroy(var);
            perror("file read");
            return NULL;
        }
        len = (size_t)red;
    }
    if (decomp) {
        Adat *adat = parse_adat(var);
        destroy(var);
        if (!adat)
            return NULL;
        str raw_txt = kitomorit(adat);
        destroy(adat->blokkok);
        destroy(adat);
        if (!raw_txt) {
            return NULL;
        }
        var = raw_txt;
        len = strlen(var);
    }
    // "A beolvasás végén a memóriát pontosan akkora méretűre kell zsugorítani, amilyen hosszú a szöveg lett (a lezáró \0-t is beleértve)."
    str txt = New(char, len + 1);
    if (!txt) {
        destroy(var);
        perror("malloc");
        return NULL;
    }
    memcpy(txt, var, len+1); // including 0 term
    destroy(var);
    return txt;
}

bool print_wrap(const Adat *adat, FILE *out, bool comp) {
    if (!adat)
        return false;
    if (comp) {
        if (check_sum(adat) != adat->checksum) { // only for debug
            fputs("checked 'checksum' BUT it does Not match\n", stdout);
            return false;
        }
        // HEADER: <blokkok_szama>;CS:<kiszámított_checksum>
        fprintf(out, "HEADER: "FMT_int";CS:"FMT_uint"\n", adat->blokkok_szama, adat->checksum);
        arr_foreach(RleBlokk, var, adat->blokkok, adat->blokkok_szama) {
            // <karakter_ascii_kodja>;<darabszam>
            // uint so parsing is easier (no negatives)
            //  - 2 step convert, so negative stays "real" data, not a giant 32bit num
            fprintf(out, FMT_uint";"FMT_int"\n", (uint)(uchar)var.karakter, var.darabszam);
        }
        return true;
    }

    str txt = kitomorit(adat);
    if (!txt)
        return false;
    size_t len = strlen(txt);
    ptrdiff_t wrote = fputbatch((cstr*)&txt, &len, out, false);
    if (wrote <= 0 || len != (size_t)wrote) {
        destroy(txt);
        perror("write decomp");
        return false;
    }
    if (txt[len-1] != '\n')
        putc('\n', out);
    destroy(txt);
    return true;
}
bool write_to(cstr arg, const Adat *adat, bool comp) {
    bool ret = false;
    errno = 0;
    if (is_space(arg)) {
        ret = print_wrap(adat, stdout, comp);
        goto ending;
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
    ret = print_wrap(adat, fp, comp);
    fclose(fp);

ending:;;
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
    if (!txt)
        goto memch;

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

bool append_blokk(Adat *adat, size_t *cap, RleBlokk b) {
    IF_NGROW(RleBlokk, adat->blokkok, cap, (size_t)adat->blokkok_szama) {
        perror("adat, grow");
        return false;
    }
    adat->blokkok[adat->blokkok_szama++] = b;
    return true;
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

    while (*txt) {
        if (*txt == b.karakter)
            b.darabszam++;
        else {
            if (!append_blokk(adat, &cap, b))
                goto ending;
            b.karakter = *txt;
            b.darabszam = 1;
        }
        txt++;
    }

    if (!append_blokk(adat, &cap, b))
        goto ending;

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

