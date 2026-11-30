jai_malloc    :: (n: int) -> *void #foreign;
jai_free      :: (n: *void) -> void #foreign;
jai_fopen     :: (p: *u8, m: *u8) -> *void #foreign;
jai_fseek     :: (f: *void, off: int, whence: int) -> s32 #foreign;
jai_ftell     :: (f: *void) -> int #foreign;
jai_fread     :: (ptr: *void, sz: int, n: int, f: *void) -> int #foreign;
jai_fclose    :: (f: *void) -> s32 #foreign;
jai_stdin     :: () -> *void #foreign;
jai_stdout    :: () -> *void #foreign;
jai_stderr    :: () -> *void #foreign;
jai_exit      :: (n: u32) -> void #foreign;
jai_print     :: (s: *u8) -> void #foreign;
jai_print_int :: (v: int) -> void #foreign;

SEEK_END :: 2;
SEEK_SET :: 0;
EOF :: -1;
NULL :: 0;

BUF_SIZE :: 128;

Token :: struct {
    kind: int;
    line: int;
    val:  int;
}
Lexer :: struct {
    data:  *u8;
    count: int;
    pos:   int;
    line:  int;
}

read_file :: (path: string) -> string {
    f := jai_fopen(path.data, "rb".data);
    if f == null {
        jai_print("Failed to open file\n".data);
        res: string;
        return res;
    }
    jai_fseek(f, 0, SEEK_END);
    size := jai_ftell(f);
    jai_fseek(f, 0, SEEK_SET);

    buf := cast(*u8) jai_malloc(size + 1);
    if buf == null {
        jai_fclose(f);
        res: string;
        return res;
    }
    red := jai_fread(buf, 1, size, f);
    buf[red] = 0;
    jai_fclose(f);

    out: string;
    out.data = buf;
    out.count = red;
    return out;
}

is_digit :: (c: u8) -> bool {
    return c >= 48 && c <= 57;
}

lex_count_tokens :: (src: string) -> int {
    l: Lexer;
    l.data = src.data;
    l.count = src.count;
    l.pos = 0;
    l.line = 1;

    tokens := 0;
    while l.pos < l.count {
        c := l.data[l.pos];
        if c == 32 || c == 9 || c == 13 {
            l.pos += 1;
        } else if c == 10 {
            l.line += 1;
            l.pos += 1;
        } else if is_digit(c) {
            while l.pos < l.count && is_digit(l.data[l.pos]) {
                l.pos += 1;
            }
            tokens += 1;
        } else {
            l.pos += 1;
            tokens += 1;
        }
    }
    return tokens;
}

read_str :: (prompt : string) -> string {
    jai_print(prompt.data);
    buf := cast(*u8) jai_malloc(BUF_SIZE);
    if buf == null {
        res: string;
        return res;
    }
    size := jai_fread(buf, 1, BUF_SIZE - 1, jai_stdin());
    if size <= 0 {
        jai_free(buf);
        res: string;
        return res;
    }
    while size > 0 && (buf[size - 1] == 10 || buf[size - 1] == 13) {
        size -= 1;
    }
    buf[size] = 0;

    out: string;
    out.data = buf;
    out.count = size;
    return out;
}

main :: () -> s32 {
    file := read_str("file to comp: ");
    source := read_file(file);
    jai_free(file.data);
    if source.count == 0 jai_exit(1);

    count := lex_count_tokens(source);
    jai_free(source.data);
    jai_print("Self-hosted Jai lexer scanned ".data);
    jai_print_int(count);
    jai_print(" tokens!\n".data);
    jai_exit(0);
}
