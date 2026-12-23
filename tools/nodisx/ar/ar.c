/* ar.c -- a small `ar` and `ranlib` for on-site builds: gcc's build, and
   any make that archives objects, without binutils. Written for pxx, no
   binutils code in it; compiled by pxx.

     ar OPS ARCHIVE [MEMBER...]     OPS: r c s u v D (insert/replace),
                                         q (append, keeping a same-named one),
                                         t (list), x (extract), d (delete)
     ranlib ARCHIVE                 (or `ar s ARCHIVE`): rewrite the index

   The archive is the System V / GNU format that ld and `pxx --link` read:
   `!<arch>\n`, a `/` symbol table (big-endian count, member header offsets,
   NUL-terminated names) of every global or weak symbol an ELF64 member
   defines, a `//` table for names longer than 15 bytes, then the members,
   each padded to an even size. The index is ALWAYS written (GNU ar's
   default, and what a linker needs); dates, owners and modes are fixed
   (D, deterministic), so the same inputs give the same bytes. Members are
   matched by basename, as ar does. Thin archives (T) are not supported.
   feature-nodisx-gcc-4-7-4-built-by-pxx */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;            /* basename */
    unsigned char *data;
    long size;
} member;

static member *mem;
static int nmem, capmem;
static const char *prog = "ar";

static void die(const char *what, const char *arg)
{
    fprintf(stderr, "%s: %s%s%s\n", prog, what, arg ? ": " : "", arg ? arg : "");
    exit(1);
}

static unsigned char *read_file(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    unsigned char *b;
    long n;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    b = malloc(n > 0 ? n : 1);
    if (!b) die("out of memory", path);
    if (n > 0 && fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f);
    *len = n;
    return b;
}

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

static char *dupstr(const char *s, long n)
{
    char *d = malloc(n + 1);
    if (!d) die("out of memory", NULL);
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}

static long field_num(const unsigned char *p, int w)
{
    long v = 0;
    int i;
    for (i = 0; i < w && p[i] >= '0' && p[i] <= '9'; i++) v = v * 10 + (p[i] - '0');
    return v;
}

static void add_member(char *name, unsigned char *data, long size)
{
    if (nmem == capmem) {
        capmem = capmem ? capmem * 2 : 16;
        mem = realloc(mem, capmem * sizeof *mem);
        if (!mem) die("out of memory", NULL);
    }
    mem[nmem].name = name;
    mem[nmem].data = data;
    mem[nmem].size = size;
    nmem++;
}

static int find_member(const char *name)
{
    int i;
    for (i = 0; i < nmem; i++)
        if (strcmp(mem[i].name, name) == 0) return i;
    return -1;
}

/* read an existing archive's members (the index and the long-name table
   are rebuilt on write) */
static int load_archive(const char *path)
{
    long len, p = 8, sz;
    unsigned char *b = read_file(path, &len);
    const unsigned char *longs = NULL;
    long nlongs = 0;
    if (!b) return 0;
    if (len < 8 || memcmp(b, "!<arch>\n", 8) != 0) {
        if (len >= 8 && memcmp(b, "!<thin>\n", 8) == 0) die("thin archives are not supported", path);
        die("not an archive", path);
    }
    while (p + 60 <= len) {
        const unsigned char *h = b + p;
        char *name;
        sz = field_num(h + 48, 10);
        if (p + 60 + sz > len) die("truncated member", path);
        if (h[0] == '/' && (h[1] == ' ' || memcmp(h, "/SYM64/", 7) == 0)) {
            /* the index: rebuilt */
        } else if (h[0] == '/' && h[1] == '/') {
            longs = b + p + 60;
            nlongs = sz;
        } else {
            if (h[0] == '/' && h[1] >= '0' && h[1] <= '9') {
                long off = field_num(h + 1, 15), e = off;
                if (!longs || off >= nlongs) die("bad long member name", path);
                while (e < nlongs && longs[e] != '\n' && longs[e] != '/') e++;
                name = dupstr((const char *)longs + off, e - off);
            } else {
                int n = 16;
                while (n > 0 && (h[n - 1] == ' ' || h[n - 1] == '/')) n--;
                name = dupstr((const char *)h, n);
            }
            {
                unsigned char *d = malloc(sz > 0 ? sz : 1);
                if (!d) die("out of memory", NULL);
                memcpy(d, b + p + 60, sz);
                add_member(name, d, sz);
            }
        }
        p += 60 + sz;
        if (p & 1) p++;
    }
    free(b);
    return 1;
}

/* ---- the index: the global and weak symbols an ELF64 member defines ---- */
static char **syms;
static int *symmem;
static int nsyms, capsyms;

static unsigned long long rd(const unsigned char *p, int w)
{
    unsigned long long v = 0;
    int i;
    for (i = w - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

static void add_sym(const char *name, int m)
{
    if (nsyms == capsyms) {
        capsyms = capsyms ? capsyms * 2 : 256;
        syms = realloc(syms, capsyms * sizeof *syms);
        symmem = realloc(symmem, capsyms * sizeof *symmem);
        if (!syms || !symmem) die("out of memory", NULL);
    }
    syms[nsyms] = dupstr(name, strlen(name));
    symmem[nsyms] = m;
    nsyms++;
}

static void index_member(int m)
{
    const unsigned char *d = mem[m].data;
    long n = mem[m].size;
    unsigned long long shoff, i, shnum, shentsize;
    if (n < 64 || memcmp(d, "\177ELF", 4) != 0 || d[4] != 2 || d[5] != 1) return; /* ELF64 LE only */
    shoff = rd(d + 0x28, 8);
    shentsize = rd(d + 0x3A, 2);
    shnum = rd(d + 0x3C, 2);
    if (shoff + shnum * shentsize > (unsigned long long)n) return;
    for (i = 0; i < shnum; i++) {
        const unsigned char *sh = d + shoff + i * shentsize;
        unsigned long long off, size, ent, link, j, stroff, strsize;
        const unsigned char *st;
        if (rd(sh + 4, 4) != 2) continue;               /* SHT_SYMTAB */
        off = rd(sh + 24, 8); size = rd(sh + 32, 8); ent = rd(sh + 56, 8); link = rd(sh + 40, 4);
        if (ent == 0 || link >= shnum || off + size > (unsigned long long)n) return;
        st = d + shoff + link * shentsize;
        stroff = rd(st + 24, 8); strsize = rd(st + 32, 8);
        if (stroff + strsize > (unsigned long long)n) return;
        for (j = 1; j < size / ent; j++) {
            const unsigned char *s = d + off + j * ent;
            unsigned bind = s[4] >> 4, type = s[4] & 15;
            unsigned long long nm = rd(s, 4), shndx = rd(s + 6, 2);
            if (bind != 1 && bind != 2) continue;           /* GLOBAL, WEAK */
            if (shndx == 0) continue;                       /* undefined */
            if (type == 4 || type == 3) continue;           /* FILE, SECTION */
            if (nm == 0 || nm >= strsize) continue;
            add_sym((const char *)d + stroff + nm, m);
        }
    }
}

/* ---- write ---- */
static void put_hdr(FILE *f, const char *name, long size)
{
    char h[61];
    sprintf(h, "%-16s%-12s%-6s%-6s%-8s%-10ld`\n", name, "0", "0", "0", "644", size);
    fwrite(h, 1, 60, f);
}

static void write_archive(const char *path)
{
    char *tmp = malloc(strlen(path) + 16);
    FILE *f;
    long longsz = 0, symsz = 0, p, *hdroff;
    char *longs = NULL, **hname;
    int i;
    nsyms = 0;
    for (i = 0; i < nmem; i++) index_member(i);
    /* names: short ones inline as `name/`, long ones in `//` as `name/\n` */
    hname = malloc((nmem ? nmem : 1) * sizeof *hname);
    hdroff = malloc((nmem ? nmem : 1) * sizeof *hdroff);
    if (!tmp || !hname || !hdroff) die("out of memory", NULL);
    for (i = 0; i < nmem; i++) {
        long n = strlen(mem[i].name);
        hname[i] = malloc(n + 24);
        if (!hname[i]) die("out of memory", NULL);
        if (n <= 15) {
            sprintf(hname[i], "%s/", mem[i].name);
        } else {
            sprintf(hname[i], "/%ld", longsz);
            longs = realloc(longs, longsz + n + 2);
            if (!longs) die("out of memory", NULL);
            memcpy(longs + longsz, mem[i].name, n);
            longs[longsz + n] = '/';
            longs[longsz + n + 1] = '\n';
            longsz += n + 2;
        }
    }
    if (nsyms > 0) {
        symsz = 4 + 4L * nsyms;
        for (i = 0; i < nsyms; i++) symsz += strlen(syms[i]) + 1;
    }
    /* member header offsets, for the index */
    p = 8;
    if (nsyms > 0) { p += 60 + symsz; if (p & 1) p++; }
    if (longsz > 0) { p += 60 + longsz; if (p & 1) p++; }
    for (i = 0; i < nmem; i++) {
        hdroff[i] = p;
        p += 60 + mem[i].size;
        if (p & 1) p++;
    }
    sprintf(tmp, "%s.artmp", path);
    f = fopen(tmp, "wb");
    if (!f) die("cannot create", tmp);
    fwrite("!<arch>\n", 1, 8, f);
    if (nsyms > 0) {
        unsigned char be[4];
        long v;
        put_hdr(f, "/", symsz);
        v = nsyms;
        be[0] = v >> 24; be[1] = v >> 16; be[2] = v >> 8; be[3] = v;
        fwrite(be, 1, 4, f);
        for (i = 0; i < nsyms; i++) {
            v = hdroff[symmem[i]];
            be[0] = v >> 24; be[1] = v >> 16; be[2] = v >> 8; be[3] = v;
            fwrite(be, 1, 4, f);
        }
        for (i = 0; i < nsyms; i++) fwrite(syms[i], 1, strlen(syms[i]) + 1, f);
        if (symsz & 1) fputc('\n', f);
    }
    if (longsz > 0) {
        put_hdr(f, "//", longsz);
        fwrite(longs, 1, longsz, f);
        if (longsz & 1) fputc('\n', f);
    }
    for (i = 0; i < nmem; i++) {
        put_hdr(f, hname[i], mem[i].size);
        fwrite(mem[i].data, 1, mem[i].size, f);
        if (mem[i].size & 1) fputc('\n', f);
    }
    if (fclose(f) != 0) die("write failed", tmp);
    if (rename(tmp, path) != 0) die("cannot replace", path);
}

static void usage(void)
{
    fprintf(stderr, "usage: ar {r|q|c|s|u|v|D|t|x|d}... ARCHIVE [MEMBER...]\n"
                    "       ranlib ARCHIVE\n");
    exit(1);
}

int main(int argc, char **argv)
{
    const char *ops, *arch;
    int i, op = 0, create = 0, verbose = 0, exists;
    prog = base_name(argv[0]);
    if (strstr(prog, "ranlib")) {
        if (argc < 2) usage();
        for (i = 1; i < argc; i++) {
            if (argv[i][0] == '-') continue;   /* -t, -D: nothing to do */
            nmem = 0;
            if (!load_archive(argv[i])) die("cannot read", argv[i]);
            write_archive(argv[i]);
        }
        return 0;
    }
    if (argc < 3) usage();
    ops = argv[1];
    if (*ops == '-') ops++;
    for (; *ops; ops++) {
        switch (*ops) {
        case 'r': op = op ? op : 'r'; break;
        case 'q': op = op ? op : 'q'; break;
        case 't': case 'x': case 'd': op = *ops; break;
        case 's': if (!op) op = 's'; break;
        case 'c': create = 1; break;
        case 'v': verbose = 1; break;
        case 'u': case 'D': case 'U': break;
        case 'T': die("thin archives are not supported", NULL);
        default: usage();
        }
    }
    arch = argv[2];
    exists = load_archive(arch);
    if (!exists && (op == 't' || op == 'x' || op == 'd' || op == 's')) die("cannot read", arch);
    if (op == 't') {
        for (i = 0; i < nmem; i++) printf("%s\n", mem[i].name);
        return 0;
    }
    if (op == 'x') {
        int k;
        for (i = 0; i < nmem; i++) {
            FILE *f;
            int want = argc == 3;
            for (k = 3; k < argc; k++) if (strcmp(base_name(argv[k]), mem[i].name) == 0) want = 1;
            if (!want) continue;
            f = fopen(mem[i].name, "wb");
            if (!f) die("cannot create", mem[i].name);
            fwrite(mem[i].data, 1, mem[i].size, f);
            fclose(f);
            if (verbose) printf("x - %s\n", mem[i].name);
        }
        return 0;
    }
    if (op == 'd') {
        int k, j;
        for (k = 3; k < argc; k++) {
            j = find_member(base_name(argv[k]));
            if (j < 0) continue;
            memmove(mem + j, mem + j + 1, (nmem - j - 1) * sizeof *mem);
            nmem--;
        }
        write_archive(arch);
        return 0;
    }
    if (op == 'r' || op == 'q') {
        if (!exists && !create) fprintf(stderr, "%s: creating %s\n", prog, arch);
        for (i = 3; i < argc; i++) {
            long len;
            unsigned char *d = read_file(argv[i], &len);
            const char *bn = base_name(argv[i]);
            int j;
            if (!d) die("cannot read", argv[i]);
            /* q appends and never replaces: an archive may hold two members
               of one name (gmp's mpz/sub.o and mpf/sub.o) */
            j = op == 'q' ? -1 : find_member(bn);
            if (j >= 0) { mem[j].data = d; mem[j].size = len; }
            else add_member(dupstr(bn, strlen(bn)), d, len);
            if (verbose) printf("%c - %s\n", j >= 0 ? 'r' : 'a', argv[i]);
        }
    }
    write_archive(arch);
    return 0;
}
