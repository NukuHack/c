// boot.c - Minimal Jai-to-C bootstrap compiler (LSan & strict C99 warning clean; emits C23)
// Build: gcc boot.c -o boot -W -Wall -Wextra -Wconversion -Warray-bounds -Wunused -Wwrite-strings -Wswitch -Wswitch-bool -Wmaybe-uninitialized -O -Waddress -Waggressive-loop-optimizations -pedantic -Wpedantic -std=c99 -g -fsanitize=leak

#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#define NORETURN __attribute__((noreturn))
#else
#define NORETURN
#endif

typedef enum {
    TOK_EOF, TOK_IDENT, TOK_INT, TOK_FLOAT, TOK_STR,
    TOK_COLON, TOK_DCOLON, TOK_CEQ, TOK_ARROW, TOK_DOTDOT,
    TOK_LPAREN, TOK_RPAREN, TOK_LBRACE, TOK_RBRACE,
    TOK_LBRACK, TOK_RBRACK, TOK_SEMI, TOK_COMMA, TOK_DOT,
    TOK_STAR, TOK_AMP, TOK_PLUS, TOK_MINUS, TOK_SLASH, TOK_PERCENT,
    TOK_EQ, TOK_EQEQ, TOK_NEQ, TOK_LT, TOK_GT, TOK_LE, TOK_GE,
    TOK_AND, TOK_OR, TOK_BANG, TOK_HASH,
    TOK_PIPE, TOK_CARET, TOK_TILDE, TOK_SHL, TOK_SHR,
    TOK_PLUSEQ, TOK_MINUSEQ, TOK_STAREQ, TOK_SLASHEQ, TOK_MODEQ,
    TOK_AMPEQ, TOK_PIPEEQ, TOK_XOREQ, TOK_SHLEQ, TOK_SHREQ
} TokenKind;

typedef struct {
    TokenKind kind;
    const char *text;
    long long int_val;
    int line;
} Token;

// Simple arena so temporary AST/code-gen strings have zero leak overhead
typedef struct ArenaBlock {
    struct ArenaBlock *next;
    size_t cap;
    size_t used;
    unsigned char data[];
} ArenaBlock;

static ArenaBlock *arena_head = NULL;

static void *arena_alloc(size_t sz) {
    if (sz == 0) sz = 1;
    size_t aligned = (sz + 15u) & ~15u;
    if (!arena_head || arena_head->used + aligned > arena_head->cap) {
        size_t block_cap = aligned > 65536u ? aligned : 65536u;
        ArenaBlock *b = malloc(sizeof(ArenaBlock) + block_cap);
        if (!b) {
            fprintf(stderr, "Out of memory\n");
            exit(1);
        }
        b->next = arena_head;
        b->cap = block_cap;
        b->used = 0;
        arena_head = b;
    }
    void *ptr = arena_head->data + arena_head->used;
    arena_head->used += aligned;
    return ptr;
}

static void arena_free_all(void) {
    ArenaBlock *b = arena_head;
    while (b) {
        ArenaBlock *next = b->next;
        free(b);
        b = next;
    }
    arena_head = NULL;
}

static char *a_strndup(const char *s, size_t n) {
    char *p = arena_alloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static char *a_strdup(const char *s) {
    return a_strndup(s, strlen(s));
}

static char *fmt(const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    int n = vsnprintf(NULL, 0, f, ap);
    va_end(ap);
    if (n < 0) {
        fprintf(stderr, "Format error\n");
        exit(1);
    }
    size_t len = (size_t)n;
    char *buf = arena_alloc(len + 1);
    va_start(ap, f);
    vsnprintf(buf, len + 1, f, ap);
    va_end(ap);
    return buf;
}

static const char *src;
static int pos = 0, line = 1;
static Token cur;

NORETURN static void error(const char *fmt_str, ...) {
    va_list ap;
    va_start(ap, fmt_str);
    fprintf(stderr, "[Line %d] Error: ", cur.line);
    vfprintf(stderr, fmt_str, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    arena_free_all();
    exit(1);
}

// Track pointer variables/fields so `ptr.field` auto-dereferences to `ptr->field`
typedef struct PtrSym {
    const char *name;
    bool is_ptr;
    struct PtrSym *next;
} PtrSym;

static PtrSym *ptr_syms = NULL;

static void register_sym(const char *name, const char *c_type) {
    size_t len = strlen(c_type);
    bool is_ptr = (len > 0 && c_type[len - 1] == '*');
    PtrSym *s = arena_alloc(sizeof(PtrSym));
    s->name = name;
    s->is_ptr = is_ptr;
    s->next = ptr_syms;
    ptr_syms = s;
}

static bool is_ptr_sym(const char *name) {
    for (PtrSym *s = ptr_syms; s; s = s->next) {
        if (strcmp(s->name, name) == 0) return s->is_ptr;
    }
    return false;
}

// Per-block defer stack
#define MAX_BLOCK_DEPTH 64
#define MAX_DEFERS_PER_BLOCK 64

static const char *defer_stack[MAX_BLOCK_DEPTH][MAX_DEFERS_PER_BLOCK];
static int defer_counts[MAX_BLOCK_DEPTH];
static int block_depth = 0;

static void push_defer(const char *stmt) {
    if (block_depth <= 0 || block_depth >= MAX_BLOCK_DEPTH) {
        error("'defer' used outside of a block or block nesting too deep");
    }
    int idx = defer_counts[block_depth];
    if (idx >= MAX_DEFERS_PER_BLOCK) {
        error("Too many 'defer' statements in one block");
    }
    defer_stack[block_depth][idx] = stmt;
    defer_counts[block_depth] = idx + 1;
}

static void print_indent(FILE *out, int n) {
    for (int i = 0; i < n; i++) fputs("    ", out);
}

static void emit_defers_for_depth(FILE *out, int depth, int indent) {
    for (int i = defer_counts[depth] - 1; i >= 0; i--) {
        print_indent(out, indent);
        fprintf(out, "%s\n", defer_stack[depth][i]);
    }
}

static void emit_all_active_defers(FILE *out, int indent) {
    for (int d = block_depth; d >= 1; d--) {
        emit_defers_for_depth(out, d, indent);
    }
}

static void next_tok(void) {
    while (src[pos]) {
        if (isspace((unsigned char)src[pos])) {
            if (src[pos] == '\n') line++;
            pos++;
        } else if (src[pos] == '/' && src[pos + 1] == '/') {
            while (src[pos] && src[pos] != '\n') pos++;
        } else {
            break;
        }
    }
    cur.line = line;
    char c = src[pos];
    if (!c) { cur.kind = TOK_EOF; cur.text = "EOF"; return; }

    if (isalpha((unsigned char)c) || c == '_') {
        int start = pos;
        while (isalnum((unsigned char)src[pos]) || src[pos] == '_') pos++;
        cur.kind = TOK_IDENT;
        cur.text = a_strndup(src + start, (size_t)(pos - start));
        return;
    }
    if (isdigit((unsigned char)c)) {
        int start = pos;
        if (c == '0' && (src[pos + 1] == 'x' || src[pos + 1] == 'X')) {
            pos += 2;
            while (isxdigit((unsigned char)src[pos]) || src[pos] == '_') pos++;
            char *clean = arena_alloc((size_t)(pos - start + 1));
            int j = 0;
            for (int i = start; i < pos; i++) {
                if (src[i] != '_') clean[j++] = src[i];
            }
            clean[j] = '\0';
            cur.kind = TOK_INT;
            cur.text = clean;
            cur.int_val = strtoll(clean, NULL, 16);
            return;
        }
        if (c == '0' && (src[pos + 1] == 'b' || src[pos + 1] == 'B')) {
            pos += 2;
            long long val = 0;
            while (src[pos] == '0' || src[pos] == '1' || src[pos] == '_') {
                if (src[pos] != '_') val = (val << 1) | (src[pos] - '0');
                pos++;
            }
            cur.kind = TOK_INT;
            cur.text = fmt("%lldLL", val);
            cur.int_val = val;
            return;
        }
        bool is_float = false;
        while (isdigit((unsigned char)src[pos]) || src[pos] == '_') pos++;
        if (src[pos] == '.' && isdigit((unsigned char)src[pos + 1])) {
            is_float = true;
            pos++;
            while (isdigit((unsigned char)src[pos]) || src[pos] == '_') pos++;
        }
        char *clean = arena_alloc((size_t)(pos - start + 1));
        int j = 0;
        for (int i = start; i < pos; i++) {
            if (src[i] != '_') clean[j++] = src[i];
        }
        clean[j] = '\0';
        if (is_float) {
            cur.kind = TOK_FLOAT;
            cur.text = clean;
        } else {
            cur.kind = TOK_INT;
            cur.text = clean;
            cur.int_val = strtoll(clean, NULL, 10);
        }
        return;
    }
    if (c == '\'') {
        int start = pos++;
        if (src[pos] == '\\' && src[pos + 1]) pos++;
        if (!src[pos]) error("Unterminated character literal");
        pos++;
        if (src[pos] != '\'') error("Expected closing '\''");
        pos++;
        cur.kind = TOK_INT;
        cur.text = a_strndup(src + start, (size_t)(pos - start));
        return;
    }
    if (c == '"') {
        int start = pos++;
        while (src[pos] && src[pos] != '"') {
            if (src[pos] == '\\' && src[pos + 1]) pos++;
            pos++;
        }
        if (src[pos] != '"') error("Unterminated string literal");
        pos++;
        cur.kind = TOK_STR;
        cur.text = a_strndup(src + start, (size_t)(pos - start));
        return;
    }

    pos++;
    switch (c) {
        case ':':
            if (src[pos] == ':') { pos++; cur.kind = TOK_DCOLON; cur.text = "::"; }
            else if (src[pos] == '=') { pos++; cur.kind = TOK_CEQ; cur.text = ":="; }
            else { cur.kind = TOK_COLON; cur.text = ":"; }
            return;
        case '-':
            if (src[pos] == '>') { pos++; cur.kind = TOK_ARROW; cur.text = "->"; }
            else if (src[pos] == '=') { pos++; cur.kind = TOK_MINUSEQ; cur.text = "-="; }
            else { cur.kind = TOK_MINUS; cur.text = "-"; }
            return;
        case '=':
            if (src[pos] == '=') { pos++; cur.kind = TOK_EQEQ; cur.text = "=="; }
            else { cur.kind = TOK_EQ; cur.text = "="; }
            return;
        case '!':
            if (src[pos] == '=') { pos++; cur.kind = TOK_NEQ; cur.text = "!="; }
            else { cur.kind = TOK_BANG; cur.text = "!"; }
            return;
        case '<':
            if (src[pos] == '=') { pos++; cur.kind = TOK_LE; cur.text = "<="; }
            else if (src[pos] == '<') {
                pos++;
                if (src[pos] == '=') { pos++; cur.kind = TOK_SHLEQ; cur.text = "<<="; }
                else { cur.kind = TOK_SHL; cur.text = "<<"; }
            }
            else { cur.kind = TOK_LT; cur.text = "<"; }
            return;
        case '>':
            if (src[pos] == '=') { pos++; cur.kind = TOK_GE; cur.text = ">="; }
            else if (src[pos] == '>') {
                pos++;
                if (src[pos] == '=') { pos++; cur.kind = TOK_SHREQ; cur.text = ">>="; }
                else { cur.kind = TOK_SHR; cur.text = ">>"; }
            }
            else { cur.kind = TOK_GT; cur.text = ">"; }
            return;
        case '&':
            if (src[pos] == '&') { pos++; cur.kind = TOK_AND; cur.text = "&&"; }
            else if (src[pos] == '=') { pos++; cur.kind = TOK_AMPEQ; cur.text = "&="; }
            else { cur.kind = TOK_AMP; cur.text = "&"; }
            return;
        case '|':
            if (src[pos] == '|') { pos++; cur.kind = TOK_OR; cur.text = "||"; }
            else if (src[pos] == '=') { pos++; cur.kind = TOK_PIPEEQ; cur.text = "|="; }
            else { cur.kind = TOK_PIPE; cur.text = "|"; }
            return;
        case '^':
            if (src[pos] == '=') { pos++; cur.kind = TOK_XOREQ; cur.text = "^="; }
            else { cur.kind = TOK_CARET; cur.text = "^"; }
            return;
        case '~': cur.kind = TOK_TILDE; cur.text = "~"; return;
        case '+':
            if (src[pos] == '=') { pos++; cur.kind = TOK_PLUSEQ; cur.text = "+="; }
            else { cur.kind = TOK_PLUS; cur.text = "+"; }
            return;
        case '*':
            if (src[pos] == '=') { pos++; cur.kind = TOK_STAREQ; cur.text = "*="; }
            else { cur.kind = TOK_STAR; cur.text = "*"; }
            return;
        case '/':
            if (src[pos] == '=') { pos++; cur.kind = TOK_SLASHEQ; cur.text = "/="; }
            else { cur.kind = TOK_SLASH; cur.text = "/"; }
            return;
        case '%':
            if (src[pos] == '=') { pos++; cur.kind = TOK_MODEQ; cur.text = "%="; }
            else { cur.kind = TOK_PERCENT; cur.text = "%"; }
            return;
        case '.':
            if (src[pos] == '.') { pos++; cur.kind = TOK_DOTDOT; cur.text = ".."; }
            else { cur.kind = TOK_DOT; cur.text = "."; }
            return;
        case '(': cur.kind = TOK_LPAREN; cur.text = "("; return;
        case ')': cur.kind = TOK_RPAREN; cur.text = ")"; return;
        case '{': cur.kind = TOK_LBRACE; cur.text = "{"; return;
        case '}': cur.kind = TOK_RBRACE; cur.text = "}"; return;
        case '[': cur.kind = TOK_LBRACK; cur.text = "["; return;
        case ']': cur.kind = TOK_RBRACK; cur.text = "]"; return;
        case ';': cur.kind = TOK_SEMI;   cur.text = ";"; return;
        case ',': cur.kind = TOK_COMMA;  cur.text = ","; return;
        case '#': cur.kind = TOK_HASH;   cur.text = "#"; return;
        default: error("Unexpected character '%c'", c);
    }
}

static bool match(TokenKind k) {
    if (cur.kind == k) { next_tok(); return true; }
    return false;
}

static bool match_ident(const char *s) {
    if (cur.kind == TOK_IDENT && strcmp(cur.text, s) == 0) { next_tok(); return true; }
    return false;
}

static void expect(TokenKind k, const char *what) {
    if (!match(k)) error("Expected %s, got '%s'", what, cur.text);
}

static char *parse_expr(int min_prec);

// Parses type and optional array suffix (for fixed arrays like `buf: [16]u8`)
static char *parse_type_decl(const char *var_name, bool *out_is_array) {
    if (out_is_array) *out_is_array = false;
    if (match(TOK_STAR) || match(TOK_CARET)) {
        char *inner = parse_type_decl(NULL, NULL);
        char *ptr_ty = fmt("%s*", inner);
        return var_name ? fmt("%s %s", ptr_ty, var_name) : ptr_ty;
    }
    if (match(TOK_LBRACK)) {
        if (match(TOK_RBRACK)) {
            (void)parse_type_decl(NULL, NULL);
            return var_name ? fmt("Slice %s", var_name) : a_strdup("Slice");
        }
        char *len_expr = parse_expr(0);
        expect(TOK_RBRACK, "']'");
        char *elem_ty = parse_type_decl(NULL, NULL);
        if (out_is_array) *out_is_array = true;
        if (var_name) {
            return fmt("%s %s[%s]", elem_ty, var_name, len_expr);
        }
        return fmt("%s*", elem_ty);
    }
    if (cur.kind != TOK_IDENT) error("Expected type name, got '%s'", cur.text);
    const char *t = cur.text;
    next_tok();
    const char *c_ty = t;
    if (strcmp(t, "int") == 0 || strcmp(t, "s64") == 0) c_ty = "int64_t";
    else if (strcmp(t, "s32") == 0) c_ty = "int32_t";
    else if (strcmp(t, "s16") == 0) c_ty = "int16_t";
    else if (strcmp(t, "s8") == 0)  c_ty = "int8_t";
    else if (strcmp(t, "u64") == 0) c_ty = "uint64_t";
    else if (strcmp(t, "u32") == 0) c_ty = "uint32_t";
    else if (strcmp(t, "u16") == 0) c_ty = "uint16_t";
    else if (strcmp(t, "u8") == 0)  c_ty = "uint8_t";
    else if (strcmp(t, "f64") == 0) c_ty = "double";
    else if (strcmp(t, "f32") == 0) c_ty = "float";
    else if (strcmp(t, "bool") == 0) c_ty = "bool";
    else if (strcmp(t, "void") == 0) c_ty = "void";
    else if (strcmp(t, "string") == 0) c_ty = "Slice";
    return var_name ? fmt("%s %s", c_ty, var_name) : a_strdup(c_ty);
}

static char *parse_type(void) {
    return parse_type_decl(NULL, NULL);
}

static int get_prec(TokenKind k) {
    switch (k) {
        case TOK_OR: return 1;
        case TOK_AND: return 2;
        case TOK_PIPE: return 3;
        case TOK_CARET: return 4;
        case TOK_AMP: return 5;
        case TOK_EQEQ: case TOK_NEQ: return 6;
        case TOK_LT: case TOK_GT: case TOK_LE: case TOK_GE: return 7;
        case TOK_SHL: case TOK_SHR: return 8;
        case TOK_PLUS: case TOK_MINUS: return 9;
        case TOK_STAR: case TOK_SLASH: case TOK_PERCENT: return 10;
        default: return 0;
    }
}

static char *parse_primary(void) {
    if (cur.kind == TOK_INT || cur.kind == TOK_FLOAT) {
        char *s = a_strdup(cur.text); next_tok(); return s;
    }
    if (cur.kind == TOK_STR) {
        char *s = fmt("make_str(%s)", cur.text);
        next_tok();
        return s;
    }
    if (match_ident("true")) return a_strdup("true");
    if (match_ident("false")) return a_strdup("false");
    if (match_ident("null")) return a_strdup("NULL");

    if (match_ident("cast")) {
        expect(TOK_LPAREN, "'('");
        char *ty = parse_type();
        expect(TOK_RPAREN, "')'");
        char *e = parse_expr(11);
        return fmt("((%s)(%s))", ty, e);
    }
    if (match_ident("size_of")) {
        expect(TOK_LPAREN, "'('");
        char *ty = parse_type();
        expect(TOK_RPAREN, "')'");
        return fmt("((int64_t)sizeof(%s))", ty);
    }
    if (match(TOK_MINUS)) return fmt("(-%s)", parse_expr(11));
    if (match(TOK_BANG))  return fmt("(!%s)", parse_expr(11));
    if (match(TOK_TILDE)) return fmt("(~%s)", parse_expr(11));
    if (match(TOK_AMP))   return fmt("(&%s)", parse_expr(11));
    if (match(TOK_SHL))   return fmt("(*%s)", parse_expr(11)); // Jai <<ptr dereference

    if (match(TOK_LPAREN)) {
        char *e = parse_expr(0);
        expect(TOK_RPAREN, "')'");
        return fmt("(%s)", e);
    }

    if (cur.kind == TOK_IDENT) {
        char *id = a_strdup(cur.text);
        next_tok();
        return id;
    }
    error("Unexpected token '%s' in expression", cur.text);
}

static char *parse_postfix(void) {
    char *lhs = parse_primary();
    bool lhs_is_ptr = is_ptr_sym(lhs);
    for (;;) {
        if (match(TOK_LPAREN)) {
            char *args = a_strdup("");
            while (cur.kind != TOK_RPAREN && cur.kind != TOK_EOF) {
                char *arg = parse_expr(0);
                args = args[0] != '\0' ? fmt("%s, %s", args, arg) : arg;
                if (!match(TOK_COMMA)) break;
            }
            expect(TOK_RPAREN, "')'");
            lhs = fmt("%s(%s)", lhs, args);
            lhs_is_ptr = false;
        } else if (match(TOK_LBRACK)) {
            char *idx = parse_expr(0);
            expect(TOK_RBRACK, "']'");
            lhs = fmt("%s[%s]", lhs, idx);
            lhs_is_ptr = false;
        } else if (match(TOK_DOT)) {
            if (match(TOK_STAR)) {
                lhs = fmt("(*%s)", lhs);
                lhs_is_ptr = false;
            } else if (cur.kind == TOK_IDENT) {
                const char *field = cur.text;
                next_tok();
                if (lhs_is_ptr) {
                    lhs = fmt("%s->%s", lhs, field);
                } else {
                    lhs = fmt("%s.%s", lhs, field);
                }
                lhs_is_ptr = is_ptr_sym(field);
            } else {
                error("Expected field name or '*' after '.'");
            }
        } else {
            break;
        }
    }
    return lhs;
}

static char *parse_expr(int min_prec) {
    char *lhs = parse_postfix();
    for (;;) {
        int prec = get_prec(cur.kind);
        if (prec == 0 || prec <= min_prec) break;
        const char *op = cur.text;
        next_tok();
        char *rhs = parse_expr(prec);
        lhs = fmt("(%s %s %s)", lhs, op, rhs);
    }
    return lhs;
}

static void parse_block(FILE *out, int indent);
static char *parse_stmt_to_str(void);

static void parse_stmt(FILE *out, int indent) {
    if (cur.kind == TOK_LBRACE) {
        parse_block(out, indent);
        return;
    }
    if (match_ident("defer")) {
        char *deferred = parse_stmt_to_str();
        push_defer(deferred);
        return;
    }
    if (match_ident("if")) {
        char *cond = parse_expr(0);
        print_indent(out, indent);
        fprintf(out, "if (%s) ", cond);
        parse_stmt(out, indent);
        if (match_ident("else")) {
            print_indent(out, indent);
            fputs("else ", out);
            parse_stmt(out, indent);
        }
        return;
    }
    if (match_ident("while")) {
        char *cond = parse_expr(0);
        print_indent(out, indent);
        fprintf(out, "while (%s) ", cond);
        parse_stmt(out, indent);
        return;
    }
    if (match_ident("for")) {
        if (cur.kind != TOK_IDENT) error("Expected loop variable after 'for'");
        const char *var = cur.text;
        next_tok();
        expect(TOK_COLON, "':'");
        char *start_expr = parse_expr(0);
        expect(TOK_DOTDOT, "'..'");
        bool inclusive = true;
        if (match(TOK_LT)) inclusive = false;
        char *end_expr = parse_expr(0);
        print_indent(out, indent);
        fprintf(out, "for (int64_t %s = %s; %s %s %s; %s++) ",
                var, start_expr, var, inclusive ? "<=" : "<", end_expr, var);
        parse_stmt(out, indent);
        return;
    }
    if (match_ident("return")) {
        if (match(TOK_SEMI)) {
            emit_all_active_defers(out, indent);
            print_indent(out, indent);
            fputs("return;\n", out);
        } else {
            char *e = parse_expr(0);
            expect(TOK_SEMI, "';'");
            if (block_depth > 0) {
                print_indent(out, indent);
                fprintf(out, "{ __auto_type _jai_ret = (%s);\n", e);
                emit_all_active_defers(out, indent + 1);
                print_indent(out, indent + 1);
                fputs("return _jai_ret; }\n", out);
            } else {
                print_indent(out, indent);
                fprintf(out, "return %s;\n", e);
            }
        }
        return;
    }
    if (match_ident("break")) {
        expect(TOK_SEMI, "';'");
        if (block_depth > 0) emit_defers_for_depth(out, block_depth, indent);
        print_indent(out, indent);
        fputs("break;\n", out);
        return;
    }
    if (match_ident("continue")) {
        expect(TOK_SEMI, "';'");
        if (block_depth > 0) emit_defers_for_depth(out, block_depth, indent);
        print_indent(out, indent);
        fputs("continue;\n", out);
        return;
    }

    if (cur.kind == TOK_IDENT) {
        int saved_pos = pos, saved_line = line;
        Token saved_cur = cur;
        const char *name = cur.text;
        next_tok();

        if (match(TOK_CEQ)) {
            char *rhs = parse_expr(0);
            expect(TOK_SEMI, "';'");
            print_indent(out, indent);
            fprintf(out, "__auto_type %s = %s;\n", name, rhs);
            return;
        }
        if (match(TOK_COLON)) {
            bool is_arr = false;
            char *decl = parse_type_decl(name, &is_arr);
            register_sym(name, is_arr ? "*" : decl);
            print_indent(out, indent);
            if (match(TOK_EQ)) {
                char *rhs = parse_expr(0);
                expect(TOK_SEMI, "';'");
                fprintf(out, "%s = %s;\n", decl, rhs);
            } else {
                expect(TOK_SEMI, "';'");
                fprintf(out, "%s = {0};\n", decl);
            }
            return;
        }
        pos = saved_pos; line = saved_line; cur = saved_cur;
    }

    char *lhs = parse_expr(0);
    print_indent(out, indent);
    if (cur.kind == TOK_EQ || cur.kind == TOK_PLUSEQ || cur.kind == TOK_MINUSEQ ||
        cur.kind == TOK_STAREQ || cur.kind == TOK_SLASHEQ || cur.kind == TOK_MODEQ ||
        cur.kind == TOK_AMPEQ || cur.kind == TOK_PIPEEQ || cur.kind == TOK_XOREQ ||
        cur.kind == TOK_SHLEQ || cur.kind == TOK_SHREQ) {
        const char *op = cur.text;
        next_tok();
        char *rhs = parse_expr(0);
        expect(TOK_SEMI, "';'");
        fprintf(out, "%s %s %s;\n", lhs, op, rhs);
    } else {
        expect(TOK_SEMI, "';'");
        fprintf(out, "%s;\n", lhs);
    }
}

static char *parse_stmt_to_str(void) {
    char *lhs = parse_expr(0);
    if (cur.kind == TOK_EQ || cur.kind == TOK_PLUSEQ || cur.kind == TOK_MINUSEQ ||
        cur.kind == TOK_STAREQ || cur.kind == TOK_SLASHEQ || cur.kind == TOK_MODEQ ||
        cur.kind == TOK_AMPEQ || cur.kind == TOK_PIPEEQ || cur.kind == TOK_XOREQ ||
        cur.kind == TOK_SHLEQ || cur.kind == TOK_SHREQ) {
        const char *op = cur.text;
        next_tok();
        char *rhs = parse_expr(0);
        expect(TOK_SEMI, "';'");
        return fmt("%s %s %s;", lhs, op, rhs);
    }
    expect(TOK_SEMI, "';'");
    return fmt("%s;", lhs);
}

static void parse_block(FILE *out, int indent) {
    expect(TOK_LBRACE, "'{'");
    block_depth++;
    if (block_depth >= MAX_BLOCK_DEPTH) error("Block nesting too deep");
    defer_counts[block_depth] = 0;

    fputs("{\n", out);
    while (cur.kind != TOK_RBRACE && cur.kind != TOK_EOF) {
        parse_stmt(out, indent + 1);
    }
    expect(TOK_RBRACE, "'}'");
    emit_defers_for_depth(out, block_depth, indent + 1);
    block_depth--;

    print_indent(out, indent);
    fputs("}\n", out);
}

static void write_basic_wrappers(FILE *out) {
    fputs("#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n#include <stdlib.h>\n#include <stdio.h>\n#include <string.h>\n\n", out);
    fputs("typedef struct { uint8_t *data; int64_t count; } Slice;\n", out);
    fputs("#define make_str(s) ((Slice){ (uint8_t*)(s), (int64_t)(sizeof(s) - 1) })\n\n", out);
    fputs("static inline void*   jai_malloc(int64_t n) { return n > 0 ? malloc((size_t)n) : NULL; }\n", out);
    fputs("static inline void    jai_free(void* ptr) { free(ptr); }\n", out);
    fputs("static inline void*   jai_fopen(uint8_t *p, uint8_t *m) { return (void*)fopen((const char*)p, (const char*)m); }\n", out);
    fputs("static inline void*   jai_stdin(void) { return (void*)stdin; }\n", out);
    fputs("static inline void*   jai_stdout(void) { return (void*)stdout; }\n", out);
    fputs("static inline void*   jai_stderr(void) { return (void*)stderr; }\n", out);
    fputs("static inline int32_t jai_fseek(void *f, int64_t off, int64_t whence) { return (int32_t)fseek((FILE*)f, (long)off, (int)whence); }\n", out);
    fputs("static inline int64_t jai_ftell(void *f) { return (int64_t)ftell((FILE*)f); }\n", out);
    fputs("static inline int64_t jai_fread(void *ptr, int64_t sz, int64_t n, void *f) { return (int64_t)fread(ptr, (size_t)sz, (size_t)n, (FILE*)f); }\n", out);
    fputs("static inline int32_t jai_fclose(void *f) { return f ? (int32_t)fclose((FILE*)f) : 0; }\n", out);
    fputs("static inline void    jai_exit(uint32_t n) { exit(n); }\n", out);
    fputs("static inline void    jai_print(uint8_t *s) { if (s) fputs((const char*)s, stdout); }\n", out);
    fputs("static inline void    jai_print_int(int64_t v) { printf(\"%lld\", (long long)v); }\n\n", out);
}

static void parse_top_level(FILE *out) {
    next_tok();
    write_basic_wrappers(out);

    while (cur.kind != TOK_EOF) {
        if (match(TOK_HASH)) {
            if (match_ident("c_include")) {
                if (cur.kind != TOK_STR) error("Expected header string after '#c_include'");
                const char *raw = cur.text;
                size_t len = strlen(raw);
                char *hdr = a_strndup(raw + 1, len >= 2 ? len - 2 : 0);
                next_tok();
                expect(TOK_SEMI, "';'");
                if (hdr[0] == '<') {
                    fprintf(out, "#include %s\n\n", hdr);
                } else {
                    fprintf(out, "#include \"%s\"\n\n", hdr);
                }
                continue;
            }
            error("Unknown top-level directive '#%s'", cur.text);
        }

        if (cur.kind != TOK_IDENT) error("Expected top-level identifier, got '%s'", cur.text);
        const char *name = cur.text;
        next_tok();

        if (match(TOK_DCOLON)) {
            if (match_ident("struct")) {
                fprintf(out, "typedef struct %s %s;\nstruct %s {\n", name, name, name);
                expect(TOK_LBRACE, "'{'");
                while (cur.kind != TOK_RBRACE && cur.kind != TOK_EOF) {
                    if (cur.kind != TOK_IDENT) error("Expected field name");
                    const char *fname = cur.text;
                    next_tok();
                    expect(TOK_COLON, "':'");
                    bool is_arr = false;
                    char *fdecl = parse_type_decl(fname, &is_arr);
                    register_sym(fname, is_arr ? "*" : fdecl);
                    expect(TOK_SEMI, "';'");
                    fprintf(out, "    %s;\n", fdecl);
                }
                expect(TOK_RBRACE, "'}'");
                fputs("};\n\n", out);
            } else if (match_ident("union")) {
                fprintf(out, "typedef union %s %s;\nunion %s {\n", name, name, name);
                expect(TOK_LBRACE, "'{'");
                while (cur.kind != TOK_RBRACE && cur.kind != TOK_EOF) {
                    if (cur.kind != TOK_IDENT) error("Expected field name");
                    const char *fname = cur.text;
                    next_tok();
                    expect(TOK_COLON, "':'");
                    bool is_arr = false;
                    char *fdecl = parse_type_decl(fname, &is_arr);
                    register_sym(fname, is_arr ? "*" : fdecl);
                    expect(TOK_SEMI, "';'");
                    fprintf(out, "    %s;\n", fdecl);
                }
                expect(TOK_RBRACE, "'}'");
                fputs("};\n\n", out);
            } else if (match_ident("enum")) {
                fprintf(out, "typedef enum {\n");
                expect(TOK_LBRACE, "'{'");
                while (cur.kind != TOK_RBRACE && cur.kind != TOK_EOF) {
                    if (cur.kind != TOK_IDENT) error("Expected enum member name");
                    const char *mname = cur.text;
                    next_tok();
                    if (match(TOK_DCOLON) || match(TOK_EQ)) {
                        char *val = parse_expr(0);
                        fprintf(out, "    %s = %s,\n", mname, val);
                    } else {
                        fprintf(out, "    %s,\n", mname);
                    }
                    expect(TOK_SEMI, "';'");
                }
                expect(TOK_RBRACE, "'}'");
                fprintf(out, "} %s;\n\n", name);
            } else if (match(TOK_LPAREN)) {
                char *params = a_strdup("");
                while (cur.kind != TOK_RPAREN && cur.kind != TOK_EOF) {
                    if (cur.kind != TOK_IDENT) error("Expected parameter name");
                    const char *pname = cur.text;
                    next_tok();
                    expect(TOK_COLON, "':'");
                    char *pty = parse_type();
                    register_sym(pname, pty);
                    char *pdecl = fmt("%s %s", pty, pname);
                    params = params[0] != '\0' ? fmt("%s, %s", params, pdecl) : pdecl;
                    if (!match(TOK_COMMA)) break;
                }
                expect(TOK_RPAREN, "')'");
                char *ret_ty = a_strdup("void");
                if (match(TOK_ARROW)) {
                    ret_ty = parse_type();
                }

                if (match(TOK_HASH)) {
                    if (!match_ident("foreign")) error("Expected 'foreign' after '#'");
                    const char *c_sym = name;
                    if (cur.kind == TOK_STR) {
                        size_t len = strlen(cur.text);
                        c_sym = a_strndup(cur.text + 1, len >= 2 ? len - 2 : 0);
                        next_tok();
                    }
                    expect(TOK_SEMI, "';'");
                    if (strcmp(c_sym, name) != 0) {
                        fprintf(out, "extern %s %s(%s);\n#define %s %s\n\n",
                                ret_ty, c_sym, params[0] != '\0' ? params : "void", name, c_sym);
                    } else {
                        fprintf(out, "extern %s %s(%s);\n\n",
                                ret_ty, name, params[0] != '\0' ? params : "void");
                    }
                } else {
                    fprintf(out, "%s %s(%s) ", ret_ty, name, params[0] != '\0' ? params : "void");
                    parse_block(out, 0);
                    fputs("\n", out);
                }
            } else {
                char *val = parse_expr(0);
                expect(TOK_SEMI, "';'");
                fprintf(out, "#ifndef %s\nstatic const __auto_type %s = (%s);\n#endif\n\n", name, name, val);
            }
        } else if (match(TOK_COLON)) {
            bool is_arr = false;
            char *decl = parse_type_decl(name, &is_arr);
            register_sym(name, is_arr ? "*" : decl);
            if (match(TOK_EQ)) {
                char *rhs = parse_expr(0);
                expect(TOK_SEMI, "';'");
                fprintf(out, "%s = %s;\n\n", decl, rhs);
            } else {
                expect(TOK_SEMI, "';'");
                fprintf(out, "%s = {0};\n\n", decl);
            }
        } else {
            error("Expected '::' or ':' after '%s'", name);
        }
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <file.jai> <out.c>\n", argv[0]);
        return 1;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror("fopen"); return 1; }

    if (fseek(f, 0, SEEK_END) != 0) { perror("fseek"); fclose(f); return 1; }
    long sz = ftell(f);
    if (sz < 0) { perror("ftell"); fclose(f); return 1; }
    if (fseek(f, 0, SEEK_SET) != 0) { perror("fseek"); fclose(f); return 1; }

    size_t usz = (size_t)sz;
    char *buf = malloc(usz + 1);
    if (!buf) { perror("malloc"); fclose(f); return 1; }
    size_t red = fread(buf, 1, usz, f);
    buf[red] = '\0';
    fclose(f);

    src = buf;

    FILE *o = fopen(argv[2], "w");
    if (!o) {
        perror("fopen");
        free(buf);
        return 1;
    }

    parse_top_level(o);
    fclose(o);
    free(buf);
    arena_free_all();
    return 0;
}
