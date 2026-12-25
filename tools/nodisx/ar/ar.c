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
   matched by basename, as ar does (by path with P).

   Thin archives (T, `!<thin>`), as Linux 6.18 builds every built-in.a and
   vmlinux.a (`ar cDPrST`, then `ar mPiT POS vmlinux.a MEMBER...`): only
   the headers are stored, each member's name being its path relative to
   the archive's directory, in the `//` table; a thin archive added to a
   thin archive adds its members. S leaves the index out; m moves the named
   members, before POS with i or b, after it with a.
   feature-nodisx-gcc-4-7-4-built-by-pxx,
   feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;            /* basename; in a thin archive, the path from its directory */
    unsigned char *data;   /* NULL for a thin member not read yet */
    long size;
    char *path;            /* a thin member: its path from here */
} member;

static int thin, fullpath, noindex;
static const char *archdir = "";   /* the archive's directory, "" for here */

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
    mem[nmem].path = NULL;
    nmem++;
}

/* "a/b/x.o" -> "a/b/", "x.o" -> "" */
static char *dir_of(const char *p)
{
    const char *s = strrchr(p, '/');
    return dupstr(p, s ? s - p + 1 : 0);
}

/* a path from here as a path from the directory d ("" or ending in /):
   d's prefix is taken off, or a ../ is put on per component of d */
static char *rel_to(const char *d, const char *p)
{
    long n = strlen(d), k = 0;
    const char *q;
    char *r;
    if (p[0] == '/' || n == 0) return dupstr(p, strlen(p));
    if (strncmp(p, d, n) == 0) return dupstr(p + n, strlen(p + n));
    for (q = d; *q; q++) if (*q == '/') k++;
    r = malloc(3 * k + strlen(p) + 1);
    if (!r) die("out of memory", NULL);
    r[0] = 0;
    while (k-- > 0) strcat(r, "../");
    strcat(r, p);
    return r;
}

/* d ("" or ending in /) joined to a path relative to it */
static char *join(const char *d, const char *p)
{
    char *r;
    if (p[0] == '/' || !*d) return dupstr(p, strlen(p));
    r = malloc(strlen(d) + strlen(p) + 1);
    if (!r) die("out of memory", NULL);
    strcpy(r, d);
    strcat(r, p);
    return r;
}

/* the member a command-line name means: by basename, or by path with P
   (a thin archive's names are paths, so P compares them as such) */
static int find_arg(const char *arg)
{
    int i;
    char *key;
    if (!fullpath) {
        const char *bn = base_name(arg);
        for (i = 0; i < nmem; i++)
            if (strcmp(base_name(mem[i].name), bn) == 0) return i;
        return -1;
    }
    key = thin ? rel_to(archdir, arg) : dupstr(arg, strlen(arg));
    for (i = 0; i < nmem; i++)
        if (strcmp(mem[i].name, key) == 0) { free(key); return i; }
    free(key);
    return -1;
}

/* a thin member's bytes, read when the index needs them */
static void load_data(int m)
{
    long len;
    if (mem[m].data) return;
    mem[m].data = read_file(mem[m].path, &len);
    if (!mem[m].data) die("cannot read", mem[m].path);
    mem[m].size = len;
}

/* read an existing archive's members (the index and the long-name table
   are rebuilt on write). A thin one's members get the paths they name
   from here, through the archive's directory; as_member (a thin archive
   named as a member of the thin archive being written) adds them to it. */
static int load_archive_as(const char *path, int as_member)
{
    long len, p = 8, sz;
    unsigned char *b = read_file(path, &len);
    const unsigned char *longs = NULL;
    long nlongs = 0;
    int is_thin = 0;
    char *pdir;
    if (!b) return 0;
    if (len >= 8 && memcmp(b, "!<thin>\n", 8) == 0) is_thin = 1;
    else if (len < 8 || memcmp(b, "!<arch>\n", 8) != 0) {
        if (as_member) { free(b); return 0; }
        die("not an archive", path);
    }
    if (as_member && !is_thin) { free(b); return 0; }
    if (!as_member && is_thin) thin = 1;
    pdir = dir_of(path);
    while (p + 60 <= len) {
        const unsigned char *h = b + p;
        char *name;
        int table;
        sz = field_num(h + 48, 10);
        table = h[0] == '/' && (h[1] == ' ' || h[1] == '/' || memcmp(h, "/SYM64/", 7) == 0);
        if ((!is_thin || table) && p + 60 + sz > len) die("truncated member", path);
        if (h[0] == '/' && (h[1] == ' ' || memcmp(h, "/SYM64/", 7) == 0)) {
            /* the index: rebuilt */
        } else if (h[0] == '/' && h[1] == '/') {
            longs = b + p + 60;
            nlongs = sz;
        } else {
            if (h[0] == '/' && h[1] >= '0' && h[1] <= '9') {
                long off = field_num(h + 1, 15), e = off;
                if (!longs || off >= nlongs) die("bad long member name", path);
                /* `name/\n`; a thin archive's names are paths, with
                   slashes of their own before that one */
                while (e < nlongs && longs[e] != '\n') e++;
                if (e > off && longs[e - 1] == '/') e--;
                name = dupstr((const char *)longs + off, e - off);
            } else {
                int n = 16;
                while (n > 0 && (h[n - 1] == ' ' || h[n - 1] == '/')) n--;
                name = dupstr((const char *)h, n);
            }
            if (is_thin) {
                char *from_here = join(pdir, name);
                if (as_member) {
                    /* flattened into the thin archive being written */
                    add_member(rel_to(archdir, from_here), NULL, sz);
                    free(name);
                } else add_member(name, NULL, sz);
                mem[nmem - 1].path = from_here;
            } else {
                unsigned char *d = malloc(sz > 0 ? sz : 1);
                if (!d) die("out of memory", NULL);
                memcpy(d, b + p + 60, sz);
                add_member(name, d, sz);
            }
        }
        /* a thin archive stores no member bytes, only its tables' */
        p += 60 + ((is_thin && !table) ? 0 : sz);
        if (p & 1) p++;
    }
    free(pdir);
    free(b);
    return 1;
}

static int load_archive(const char *path)
{
    return load_archive_as(path, 0);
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
    const unsigned char *d;
    long n;
    load_data(m);
    d = mem[m].data;
    n = mem[m].size;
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
    if (!noindex) for (i = 0; i < nmem; i++) index_member(i);
    /* names: short ones inline as `name/`, long ones in `//` as `name/\n` */
    hname = malloc((nmem ? nmem : 1) * sizeof *hname);
    hdroff = malloc((nmem ? nmem : 1) * sizeof *hdroff);
    if (!tmp || !hname || !hdroff) die("out of memory", NULL);
    for (i = 0; i < nmem; i++) {
        long n = strlen(mem[i].name);
        hname[i] = malloc(n + 24);
        if (!hname[i]) die("out of memory", NULL);
        /* a thin archive's names are all in `//`, as GNU ar writes them */
        if (n <= 15 && !thin) {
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
        p += 60 + (thin ? 0 : mem[i].size);
        if (p & 1) p++;
    }
    sprintf(tmp, "%s.artmp", path);
    f = fopen(tmp, "wb");
    if (!f) die("cannot create", tmp);
    fwrite(thin ? "!<thin>\n" : "!<arch>\n", 1, 8, f);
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
        if (thin) continue;
        fwrite(mem[i].data, 1, mem[i].size, f);
        if (mem[i].size & 1) fputc('\n', f);
    }
    if (fclose(f) != 0) die("write failed", tmp);
    if (rename(tmp, path) != 0) die("cannot replace", path);
}

static void usage(void)
{
    fprintf(stderr, "usage: ar {r|q|m|c|s|S|u|v|D|P|T|t|x|d}[a|b|i]... [POS] ARCHIVE [MEMBER...]\n"
                    "       ranlib ARCHIVE\n");
    exit(1);
}

int main(int argc, char **argv)
{
    const char *ops, *arch, *posname = NULL;
    int i, op = 0, create = 0, verbose = 0, exists, mkthin = 0, where = 0, first;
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
        case 't': case 'x': case 'd': case 'm': op = *ops; break;
        case 's': if (!op) op = 's'; noindex = 0; break;
        case 'S': noindex = 1; break;
        case 'c': create = 1; break;
        case 'v': verbose = 1; break;
        case 'P': fullpath = 1; break;
        case 'T': mkthin = 1; break;
        case 'a': where = 'a'; break;
        case 'b': case 'i': where = 'b'; break;
        case 'u': case 'D': case 'U': break;
        default: usage();
        }
    }
    first = 3;
    if (where) {
        if (argc < 4) usage();
        posname = argv[2];
        first = 4;
    }
    arch = argv[first - 1];
    archdir = dir_of(arch);
    exists = load_archive(arch);
    if (mkthin && !exists) thin = 1;
    if (mkthin && exists && !thin) die("a normal archive cannot become thin", arch);
    if (!exists && (op == 't' || op == 'x' || op == 'd' || op == 's')) die("cannot read", arch);
    if (op == 't') {
        for (i = 0; i < nmem; i++) printf("%s\n", mem[i].name);
        return 0;
    }
    if (op == 'x') {
        int k;
        for (i = 0; i < nmem; i++) {
            FILE *f;
            int want = argc == first;
            for (k = first; k < argc; k++) if (strcmp(base_name(argv[k]), base_name(mem[i].name)) == 0) want = 1;
            if (!want) continue;
            load_data(i);
            f = fopen(base_name(mem[i].name), "wb");
            if (!f) die("cannot create", mem[i].name);
            fwrite(mem[i].data, 1, mem[i].size, f);
            fclose(f);
            if (verbose) printf("x - %s\n", mem[i].name);
        }
        return 0;
    }
    if (op == 'd') {
        int k, j;
        for (k = first; k < argc; k++) {
            j = find_arg(argv[k]);
            if (j < 0) continue;
            memmove(mem + j, mem + j + 1, (nmem - j - 1) * sizeof *mem);
            nmem--;
        }
        write_archive(arch);
        return 0;
    }
    if (op == 'm') {
        /* the named members out, then in again before or after POS */
        member *moved = malloc((argc + 1) * sizeof *moved);
        int nmoved = 0, k, at;
        if (!moved) die("out of memory", NULL);
        for (k = first; k < argc; k++) {
            int j = find_arg(argv[k]);
            if (j < 0) die("no such member", argv[k]);
            moved[nmoved++] = mem[j];
            memmove(mem + j, mem + j + 1, (nmem - j - 1) * sizeof *mem);
            nmem--;
        }
        at = nmem;
        if (posname) {
            at = find_arg(posname);
            if (at < 0) die("no such member", posname);
            if (where == 'a') at++;
        }
        if (nmem + nmoved > capmem) {
            capmem = nmem + nmoved;
            mem = realloc(mem, capmem * sizeof *mem);
            if (!mem) die("out of memory", NULL);
        }
        memmove(mem + at + nmoved, mem + at, (nmem - at) * sizeof *mem);
        memcpy(mem + at, moved, nmoved * sizeof *mem);
        nmem += nmoved;
        write_archive(arch);
        return 0;
    }
    if (op == 'r' || op == 'q') {
        if (!exists && !create) fprintf(stderr, "%s: creating %s\n", prog, arch);
        for (i = first; i < argc; i++) {
            long len;
            unsigned char *d;
            const char *bn = base_name(argv[i]);
            int j;
            /* a thin archive into a thin archive: its members */
            if (thin && load_archive_as(argv[i], 1)) continue;
            d = read_file(argv[i], &len);
            if (!d) die("cannot read", argv[i]);
            /* q appends and never replaces: an archive may hold two members
               of one name (gmp's mpz/sub.o and mpf/sub.o) */
            j = op == 'q' ? -1 : find_arg(argv[i]);
            if (j >= 0) { mem[j].data = d; mem[j].size = len; }
            else if (thin) {
                add_member(rel_to(archdir, argv[i]), d, len);
                mem[nmem - 1].path = dupstr(argv[i], strlen(argv[i]));
            }
            else add_member(dupstr(bn, strlen(bn)), d, len);
            if (verbose) printf("%c - %s\n", j >= 0 ? 'r' : 'a', argv[i]);
        }
    }
    write_archive(arch);
    return 0;
}
