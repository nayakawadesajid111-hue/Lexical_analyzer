/*
 * lexi_main.c
 * A simple lexical analyzer (tokenizer) for C source code.
 *
 * Reads a C file into memory, splits it into tokens (keywords,
 * identifiers, numbers, strings, chars, operators, punctuation,
 * preprocessor lines), and writes one line per token to an output
 * file as "line:col  TYPE  text", followed by a per-type summary.
 * Comments and whitespace are skipped.
 */

#include <ctype.h>      
#include <stdio.h>      
#include <stdlib.h>     
#include <string.h>     
#include "lexi_main.h"  

/* Categories of tokens the lexer can produce.
 * TOK_COUNT is not a real token; it is the number of types and is
 * used to size the type_name[] and counts[] arrays. */
typedef enum
{
    TOK_KEYWORD,
    TOK_IDENTIFIER,
    TOK_NUMBER,
    TOK_STRING,
    TOK_CHAR,
    TOK_OPERATOR,
    TOK_PUNCT,
    TOK_PREPROC,
    TOK_ERROR,
    TOK_COUNT
} TokenType;

/* Printable names, indexed by TokenType (order must match the enum) */
static const char *type_name[TOK_COUNT] = {
    "KEYWORD", "IDENTIFIER", "NUMBER", "STRING", "CHAR",
    "OPERATOR", "PUNCT", "PREPROC", "ERROR"};

/* C keywords, NULL-terminated so loops can stop without a length */
static const char *keywords[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short",
    "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
    "unsigned", "void", "volatile", "while", "_Bool", NULL};

/* Multi-character operators, grouped by length so the lexer can try
 * the longest match first (e.g. "<<=" before "<<" before "<") */
static const char *ops3[] = {"<<=", ">>=", "...", NULL};
static const char *ops2[] = {
    "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||",
    "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "##", NULL};

/* Single-character operators and punctuation, checked with strchr() */
#define OPS1 "+-*/%=<>!&|^~?:.#"
#define PUNCT "(){}[];,"

/* Lexer state: the source buffer and the current read position */
typedef struct
{
    const char *src;   /* entire source text */
    size_t len, pos;   /* total length, current index */
    int line, col;     /* current position, both 1-based */
} Lexer;

/* Looks 'off' characters ahead of the current position without
 * consuming anything. Returns '\0' if that is past the end. */
static char peek(const Lexer *L, size_t off)
{
    return (L->pos + off < L->len) ? L->src[L->pos + off] : '\0';
}

/* Consumes one character and updates line/column tracking:
 * a newline moves to column 1 of the next line, anything else
 * moves one column right. Does nothing at end of input. */
static void advance(Lexer *L)
{
    if (L->pos >= L->len)
        return;
    if (L->src[L->pos++] == '\n')
    {
        L->line++;
        L->col = 1;
    }
    else
        L->col++;
}

/* Returns 1 if the n characters at s exactly match a C keyword.
 * The length check prevents "int" from matching the start of "integer". */
static int is_keyword(const char *s, size_t n)
{
    for (int i = 0; keywords[i]; i++)
        if (strlen(keywords[i]) == n && strncmp(keywords[i], s, n) == 0)
            return 1;
    return 0;
}

/* Checks whether the text at the current position starts with any
 * operator in 'table' (all entries must be exactly n chars long).
 * Returns n on a match, 0 otherwise. Does not consume input. */
static int match_op(const Lexer *L, const char *table[], size_t n)
{
    for (int i = 0; table[i]; i++)
        if (L->pos + n <= L->len && strncmp(L->src + L->pos, table[i], n) == 0)
            return (int)n;
    return 0;
}

/* Reads a whole file into a newly allocated, NUL-terminated buffer.
 * path : file to read
 * len  : receives the number of bytes actually read
 * Returns the buffer (caller must free) or NULL on failure. */
static char *read_file(const char *path, size_t *len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return NULL;

    /* Find file size by seeking to the end, then go back to the start */
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    rewind(fp);
    if (sz < 0)
    {
        fclose(fp);
        return NULL;
    }

    char *buf = malloc((size_t)sz + 1);   /* +1 for the '\0' */
    if (!buf)
    {
        fclose(fp);
        return NULL;
    }
    *len = fread(buf, 1, (size_t)sz, fp);
    buf[*len] = '\0';
    fclose(fp);
    return buf;
}

/* Writes one token line to the output and bumps that type's counter.
 * Format: "<line>:<col> <TYPE> <text>"
 * s, n : token text (not NUL-terminated, so printed with %.*s) */
static void emit(FILE *out, TokenType t, int line, int col,
                 const char *s, size_t n, int counts[])
{
    fprintf(out, "%4d:%-3d %-10s %.*s\n", line, col, type_name[t], (int)n, s);
    counts[t]++;
}

/* Main lexer driver.
 * in_path  : C source file to tokenize
 * out_path : file to write the token list and summary to
 * Returns 0 on success, -1 if a file could not be opened or if any
 * ERROR tokens were found. */
int run_lexer(const char *in_path, const char *out_path)
{
    size_t len = 0;
    char *buf = read_file(in_path, &len);
    if (!buf)
    {
        fprintf(stderr, "ERROR: cannot read '%s'\n", in_path);
        return -1;
    }

    FILE *out = fopen(out_path, "w");
    if (!out)
    {
        fprintf(stderr, "ERROR: cannot write '%s'\n", out_path);
        free(buf);
        return -1;
    }

    Lexer L = {buf, len, 0, 1, 1};   /* start at line 1, column 1 */
    int counts[TOK_COUNT] = {0};     /* tokens seen per type */
    int at_bol = 1; /* only whitespace seen on this line so far */

    while (L.pos < L.len)
    {
        char c = peek(&L, 0);

        /* ---- whitespace ---- */
        if (c == '\n')
        {
            advance(&L);
            at_bol = 1;      /* a new line begins */
            continue;
        }
        if (isspace((unsigned char)c))
        {
            advance(&L);
            continue;
        }

        /* ---- comments (skipped, produce no token) ---- */

        /* line comment: skip to end of line, leave '\n' for the loop */
        if (c == '/' && peek(&L, 1) == '/')
        {
            while (L.pos < L.len && peek(&L, 0) != '\n')
                advance(&L);
            continue;
        }
        /* block comment: skip until the closing star-slash */
        if (c == '/' && peek(&L, 1) == '*')
        {
            int sl = L.line, sc = L.col;   /* remember where it began */
            advance(&L);                   /* consume '/' */
            advance(&L);                   /* consume '*' */
            while (L.pos < L.len && !(peek(&L, 0) == '*' && peek(&L, 1) == '/'))
                advance(&L);
            if (L.pos >= L.len)            /* hit EOF without closing */
                emit(out, TOK_ERROR, sl, sc, "unterminated comment", 20, counts);
            else
            {
                advance(&L);               /* consume '*' */
                advance(&L);               /* consume '/' */
            }
            continue;
        }

        /* Record where this token starts (for position and text) */
        int sl = L.line, sc = L.col;
        size_t start = L.pos;

        /* ---- preprocessor line (supports backslash continuation) ---- */
        /* '#' only starts a directive if it is the first non-blank
         * character on the line. The whole line becomes one token. */
        if (c == '#' && at_bol)
        {
            while (L.pos < L.len && peek(&L, 0) != '\n')
            {
                /* backslash-newline joins the next line to this directive */
                if (peek(&L, 0) == '\\' && peek(&L, 1) == '\n')
                {
                    advance(&L);
                    advance(&L);
                }
                else
                    advance(&L);
            }
            emit(out, TOK_PREPROC, sl, sc, buf + start, L.pos - start, counts);
            continue;
        }
        at_bol = 0;   /* any real token ends the "start of line" state */

        /* ---- identifier / keyword ---- */
        /* starts with a letter or '_', continues with letters/digits/'_' */
        if (isalpha((unsigned char)c) || c == '_')
        {
            while (isalnum((unsigned char)peek(&L, 0)) || peek(&L, 0) == '_')
                advance(&L);
            size_t n = L.pos - start;
            emit(out, is_keyword(buf + start, n) ? TOK_KEYWORD : TOK_IDENTIFIER,
                 sl, sc, buf + start, n, counts);
            continue;
        }

        /* ---- number: 42, 0x1F, 3.14f, 1e-9, .5, 10UL ---- */
        /* Starts with a digit, or '.' followed by a digit */
        if (isdigit((unsigned char)c) || (c == '.' && isdigit((unsigned char)peek(&L, 1))))
        {
            int hex = (c == '0' && (peek(&L, 1) == 'x' || peek(&L, 1) == 'X'));
            while (L.pos < L.len)
            {
                char ch = peek(&L, 0);
                /* letters, digits, and '.' cover digits, hex digits,
                 * suffixes (f, UL), and the decimal point */
                if (isalnum((unsigned char)ch) || ch == '.')
                    advance(&L);
                /* a sign is only part of the number right after an
                 * exponent marker: 'e/E' (decimal) or 'p/P' (hex float) */
                else if ((ch == '+' || ch == '-') && L.pos > start)
                {
                    char p = buf[L.pos - 1];
                    if (hex ? (p == 'p' || p == 'P') : (p == 'e' || p == 'E'))
                        advance(&L);
                    else
                        break;
                }
                else
                    break;
            }
            emit(out, TOK_NUMBER, sl, sc, buf + start, L.pos - start, counts);
            continue;
        }

        /* ---- string / char literal ---- */
        if (c == '"' || c == '\'')
        {
            char q = c;       /* the opening quote we must match */
            int closed = 0;
            advance(&L);      /* consume the opening quote */
            while (L.pos < L.len)
            {
                char ch = peek(&L, 0);
                /* escape sequence: skip the backslash and the next char,
                 * so \" and \' do not end the literal */
                if (ch == '\\')
                {
                    advance(&L);
                    if (L.pos < L.len)
                        advance(&L);
                    continue;
                }
                if (ch == q)          /* closing quote found */
                {
                    advance(&L);
                    closed = 1;
                    break;
                }
                if (ch == '\n')       /* literal can't span lines */
                    break;
                advance(&L);
            }
            if (closed)
                emit(out, q == '"' ? TOK_STRING : TOK_CHAR, sl, sc,
                     buf + start, L.pos - start, counts);
            else   /* unterminated: report the text read so far as an error */
                emit(out, TOK_ERROR, sl, sc, buf + start, L.pos - start, counts);
            continue;
        }

        /* ---- operators: longest match first ---- */
        int n = match_op(&L, ops3, 3);    /* try 3-char operators */
        if (!n)
            n = match_op(&L, ops2, 2);    /* then 2-char operators */
        if (n)
        {
            for (int i = 0; i < n; i++)
                advance(&L);
            emit(out, TOK_OPERATOR, sl, sc, buf + start, (size_t)n, counts);
            continue;
        }
        /* single-character operator */
        if (strchr(OPS1, c))
        {
            advance(&L);
            emit(out, TOK_OPERATOR, sl, sc, buf + start, 1, counts);
            continue;
        }
        /* punctuation: ( ) { } [ ] ; , */
        if (strchr(PUNCT, c))
        {
            advance(&L);
            emit(out, TOK_PUNCT, sl, sc, buf + start, 1, counts);
            continue;
        }

        /* ---- anything else is an unknown character ---- */
        advance(&L);
        emit(out, TOK_ERROR, sl, sc, buf + start, 1, counts);
    }

    /* Write the per-type token counts at the end of the output */
    fprintf(out, "\n--- summary ---\n");
    for (int t = 0; t < TOK_COUNT; t++)
        fprintf(out, "%-10s %d\n", type_name[t], counts[t]);

    fclose(out);
    free(buf);

    /* Non-zero return if any lexical errors were found */
    if(counts[TOK_ERROR])
    {
        return -1;
    }

    
    return 0;

    
}