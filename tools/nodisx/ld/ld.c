/* ld.c -- a linker for kernels, for on-site builds without binutils.
   Written for pxx, no binutils code in it; compiled by pxx.

   pxx --link links programs (static, pxx's runtime, crtl as libc). A
   kernel's links are of another kind, and this does them, one at a time:

     ld -r -o OUT [--whole-archive] INPUT... [--no-whole-archive]
           [--start-group ARCHIVE... --end-group]

   -r, a relocatable (partial) link: the inputs' sections of one name are
   concatenated into one output section (each at its own alignment), the
   symbols merged (every local kept, the globals resolved: a definition
   over an undefined reference, a strong one over a weak one, COMMON kept
   as COMMON at the largest size and alignment), and the relocations kept,
   rebased: an offset moves with its section, a relocation against an
   input section's symbol becomes one against the output section's, its
   addend moved by the input section's place in it (x86-64 is RELA, so the
   addend is in the relocation). Sections in a COMDAT group, and
   SHF_LINK_ORDER ones, stay sections of their own (their link and group
   rewritten); a group whose signature was already seen is dropped, with
   its sections.

   Inputs are ELF64 x86-64 objects and archives, normal or thin. An
   archive's member is taken when it defines a symbol still undefined
   (again over a --start-group/--end-group set until nothing changes), or
   every member under --whole-archive.

   Linux 6.18: vmlinux.o is `ld -m elf_x86_64 -r -o vmlinux.o
   --whole-archive vmlinux.a --no-whole-archive --start-group lib/lib.a
   arch/x86/lib/lib.a --end-group`. Linker scripts (-T) and -shared are the
   next steps. feature-nodisx-a-kernel-linker-for-the-ladder */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *prog = "ld";

static void die(const char *what, const char *arg)
{
    fprintf(stderr, "%s: %s%s%s\n", prog, what, arg ? ": " : "", arg ? arg : "");
    exit(1);
}

static void *xmalloc(long n)
{
    void *p = malloc(n > 0 ? n : 1);
    if (!p) die("out of memory", NULL);
    return p;
}

static void *xrealloc(void *p, long n)
{
    p = realloc(p, n > 0 ? n : 1);
    if (!p) die("out of memory", NULL);
    return p;
}

static char *xstrdup(const char *s)
{
    long n = strlen(s);
    char *d = xmalloc(n + 1);
    memcpy(d, s, n + 1);
    return d;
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
    b = xmalloc(n);
    if (n > 0 && fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f);
    *len = n;
    return b;
}

static unsigned long long rd(const unsigned char *p, int w)
{
    unsigned long long v = 0;
    int i;
    for (i = w - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

static void wr(unsigned char *p, unsigned long long v, int w)
{
    int i;
    for (i = 0; i < w; i++) { p[i] = (unsigned char)v; v >>= 8; }
}

/* ---- ELF constants ---- */
#define SHT_NULL     0
#define SHT_PROGBITS 1
#define SHT_SYMTAB   2
#define SHT_STRTAB   3
#define SHT_RELA     4
#define SHT_NOBITS   8
#define SHT_REL      9
#define SHT_GROUP    17
#define SHT_SYMTAB_SHNDX 18
#define SHF_GROUP      0x200
#define SHF_LINK_ORDER 0x80
#define SHN_UNDEF  0
#define SHN_ABS    0xfff1
#define SHN_COMMON 0xfff2
#define STB_LOCAL  0
#define STB_GLOBAL 1
#define STB_WEAK   2
#define STT_SECTION 3
#define STT_FILE    4
#define GRP_COMDAT  1

/* ---- inputs ---- */
typedef struct {
    char *name;
    unsigned type;
    unsigned long long flags, addr, size, entsize, align;
    unsigned link, info;
    const unsigned char *data;   /* NULL for NOBITS */
    int out;                     /* output section, -1 dropped */
    unsigned long long off;      /* its offset in the output section */
    void *ost;                   /* -T: the output section statement that took it */
} isec;

typedef struct {
    char *name;
    unsigned char info, other;
    unsigned shndx;
    unsigned long long value, size;
    int out;                     /* output symbol index */
} isym;

typedef struct {
    char *path;
    const unsigned char *b;
    long len;
    int nsec;
    isec *sec;
    int nsym;
    isym *sym;
    int symtab;                  /* section index of .symtab, 0 none */
    int cls;                     /* 64 (x86-64) or 32 (i386) */
} iobj;

static iobj *objs;
static int nobjs, capobjs;

/* ---- the global symbol table ---- */
typedef struct {
    char *name;
    int obj, sym;          /* the definition (or first reference) */
    int defined;           /* 0 undefined, 1 weak, 2 strong, 3 common */
    unsigned long long csize, calign;
    int out;
    int next;              /* hash chain */
} gsym;

#define GHASH 65536
static gsym *gs;
static int ngs, capgs;
static int ghead[GHASH];

static unsigned hash(const char *s)
{
    unsigned h = 2166136261u;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h & (GHASH - 1);
}

static int gfind(const char *name, int create)
{
    unsigned h = hash(name);
    int i;
    for (i = ghead[h]; i >= 0; i = gs[i].next)
        if (strcmp(gs[i].name, name) == 0) return i;
    if (!create) return -1;
    if (ngs == capgs) {
        capgs = capgs ? capgs * 2 : 4096;
        gs = xrealloc(gs, capgs * sizeof *gs);
    }
    i = ngs++;
    memset(&gs[i], 0, sizeof gs[i]);
    gs[i].name = xstrdup(name);
    gs[i].obj = -1;
    gs[i].out = -1;
    gs[i].next = ghead[h];
    ghead[h] = i;
    return i;
}

/* how many global symbols are referenced but not defined */
static int nundef;

/* read an ELF64 relocatable object */
static void load_obj(const char *path, const unsigned char *b, long len)
{
    iobj *o;
    unsigned long long shoff;
    int shnum, shentsize, shstrndx, i;
    const unsigned char *shstr;
    int cls;
    if (len < 52 || memcmp(b, "\177ELF", 4) != 0) die("not an ELF file", path);
    if (b[5] != 1) die("not little-endian", path);
    cls = b[4] == 2 ? 64 : b[4] == 1 ? 32 : 0;
    if (!cls || (cls == 64 && len < 64)) die("not an ELF file", path);
    if (rd(b + 16, 2) != 1) die("not a relocatable object", path);
    if (cls == 64 && rd(b + 18, 2) != 62) die("not x86-64", path);
    if (cls == 32 && rd(b + 18, 2) != 3) die("not i386", path);
    if (nobjs == capobjs) {
        capobjs = capobjs ? capobjs * 2 : 256;
        objs = xrealloc(objs, capobjs * sizeof *objs);
    }
    o = &objs[nobjs];
    memset(o, 0, sizeof *o);
    o->path = xstrdup(path);
    o->b = b;
    o->len = len;
    o->cls = cls;
    if (cls == 64) {
        shoff = rd(b + 0x28, 8);
        shentsize = (int)rd(b + 0x3A, 2);
        shnum = (int)rd(b + 0x3C, 2);
        shstrndx = (int)rd(b + 0x3E, 2);
        if (shnum == 0 && shoff) shnum = (int)rd(b + shoff + 32, 8);
        if (shstrndx == 0xffff && shoff) shstrndx = (int)rd(b + shoff + 40, 4);
    } else {
        shoff = rd(b + 0x20, 4);
        shentsize = (int)rd(b + 0x2E, 2);
        shnum = (int)rd(b + 0x30, 2);
        shstrndx = (int)rd(b + 0x32, 2);
        if (shnum == 0 && shoff) shnum = (int)rd(b + shoff + 20, 4);
        if (shstrndx == 0xffff && shoff) shstrndx = (int)rd(b + shoff + 24, 4);
    }
    if (shoff + (unsigned long long)shnum * shentsize > (unsigned long long)len) die("truncated section headers", path);
    o->nsec = shnum;
    o->sec = xmalloc(shnum * sizeof *o->sec);
    shstr = b + (cls == 64 ? rd(b + shoff + shstrndx * shentsize + 24, 8) : rd(b + shoff + shstrndx * shentsize + 16, 4));
    for (i = 0; i < shnum; i++) {
        const unsigned char *h = b + shoff + (unsigned long long)i * shentsize;
        isec *s = &o->sec[i];
        unsigned long long off;
        s->name = (char *)shstr + rd(h, 4);
        s->type = (unsigned)rd(h + 4, 4);
        if (cls == 64) {
            s->flags = rd(h + 8, 8);
            s->addr = rd(h + 16, 8);
            off = rd(h + 24, 8);
            s->size = rd(h + 32, 8);
            s->link = (unsigned)rd(h + 40, 4);
            s->info = (unsigned)rd(h + 44, 4);
            s->align = rd(h + 48, 8);
            s->entsize = rd(h + 56, 8);
        } else {
            s->flags = rd(h + 8, 4);
            s->addr = rd(h + 12, 4);
            off = rd(h + 16, 4);
            s->size = rd(h + 20, 4);
            s->link = (unsigned)rd(h + 24, 4);
            s->info = (unsigned)rd(h + 28, 4);
            s->align = rd(h + 32, 4);
            s->entsize = rd(h + 36, 4);
        }
        s->ost = NULL;
        if (s->type != SHT_NOBITS) {
            if (off + s->size > (unsigned long long)len) die("truncated section", path);
            s->data = b + off;
        } else s->data = NULL;
        s->out = -1;
        s->off = 0;
        if (s->type == SHT_SYMTAB) o->symtab = i;
        if (s->type == SHT_REL && cls == 64) die("REL relocations in an x86-64 object", path);
    }
    if (o->symtab) {
        isec *st = &o->sec[o->symtab];
        const char *str = (const char *)o->sec[st->link].data;
        int es = cls == 64 ? 24 : 16;
        int n = (int)(st->size / es);
        o->nsym = n;
        o->sym = xmalloc(n * sizeof *o->sym);
        for (i = 0; i < n; i++) {
            const unsigned char *e = st->data + (long)es * i;
            isym *y = &o->sym[i];
            y->name = (char *)str + rd(e, 4);
            if (cls == 64) {
                y->info = e[4];
                y->other = e[5];
                y->shndx = (unsigned)rd(e + 6, 2);
                y->value = rd(e + 8, 8);
                y->size = rd(e + 16, 8);
            } else {
                y->value = rd(e + 4, 4);
                y->size = rd(e + 8, 4);
                y->info = e[12];
                y->other = e[13];
                y->shndx = (unsigned)rd(e + 14, 2);
            }
            y->out = -1;
            if (y->shndx == 0xffff) die("extended section indices (SHN_XINDEX)", path);
        }
    }
    nobjs++;
}

/* the object's globals into the table: a definition over an undefined
   reference, strong over weak, the largest COMMON */
static void add_globals(int oi)
{
    iobj *o = &objs[oi];
    int i;
    for (i = 1; i < o->nsym; i++) {
        isym *y = &o->sym[i];
        int bind = y->info >> 4, g, d;
        if (bind == STB_LOCAL) continue;
        g = gfind(y->name, 1);
        if (y->shndx == SHN_UNDEF) d = 0;
        else if (y->shndx == SHN_COMMON) d = 3;
        else if (bind == STB_WEAK) d = 1;
        else d = 2;
        if (gs[g].obj < 0) {
            gs[g].obj = oi; gs[g].sym = i; gs[g].defined = d;
            if (d == 0) nundef++;
            if (d == 3) { gs[g].csize = y->size; gs[g].calign = y->value; }
            continue;
        }
        if (d == 0) continue;
        if (gs[g].defined == 0) {
            nundef--;
            gs[g].obj = oi; gs[g].sym = i; gs[g].defined = d;
            if (d == 3) { gs[g].csize = y->size; gs[g].calign = y->value; }
        } else if (d == 3 && gs[g].defined == 3) {
            if (y->size > gs[g].csize) gs[g].csize = y->size;
            if (y->value > gs[g].calign) gs[g].calign = y->value;
        } else if (d == 2 && gs[g].defined == 2) {
            /* two definitions in COMDAT groups of one signature: the first
               group stays (link_r drops the other) */
            iobj *fo = &objs[gs[g].obj];
            unsigned fs = fo->sym[gs[g].sym].shndx;
            if ((y->shndx < (unsigned)o->nsec && (o->sec[y->shndx].flags & SHF_GROUP)) ||
                (fs < (unsigned)fo->nsec && (fo->sec[fs].flags & SHF_GROUP))) continue;
            fprintf(stderr, "%s: %s: multiple definition of `%s' (first in %s)\n",
                    prog, o->path, y->name, objs[gs[g].obj].path);
            exit(1);
        } else if (d == 2 || (d == 1 && gs[g].defined == 3)) {
            gs[g].obj = oi; gs[g].sym = i; gs[g].defined = d;
        }
    }
}

/* ---- archives ---- */
typedef struct {
    char *name;      /* the member's name (a thin one: its path from here) */
    long off, size;  /* in the archive; -1 off for a thin member */
} amem;

typedef struct {
    char *path;
    unsigned char *b;
    long len;
    int thin;
    int n;
    amem *m;
    char *taken;
    /* the index: symbol -> member */
    int nsyms;
    char **syms;
    int *symmem;
} archive;

static char *dir_of(const char *p)
{
    const char *s = strrchr(p, '/');
    long n = s ? s - p + 1 : 0;
    char *d = xmalloc(n + 1);
    memcpy(d, p, n);
    d[n] = 0;
    return d;
}

static void load_archive(archive *a, const char *path, unsigned char *b, long len)
{
    long p = 8;
    const unsigned char *longs = NULL;
    long nlongs = 0;
    const unsigned char *idx = NULL;
    long idxsz = 0;
    char *dir = dir_of(path);
    memset(a, 0, sizeof *a);
    a->path = xstrdup(path);
    a->b = b;
    a->len = len;
    a->thin = memcmp(b, "!<thin>\n", 8) == 0;
    while (p + 60 <= len) {
        const unsigned char *h = b + p;
        long sz = 0;
        int k, table;
        for (k = 48; k < 58 && h[k] >= '0' && h[k] <= '9'; k++) sz = sz * 10 + (h[k] - '0');
        table = h[0] == '/' && (h[1] == ' ' || h[1] == '/' || memcmp(h, "/SYM64/", 7) == 0);
        if (table) {
            if (h[1] == '/') { longs = b + p + 60; nlongs = sz; }
            else if (h[1] == ' ') { idx = b + p + 60; idxsz = sz; }
        } else {
            char *name;
            if (h[0] == '/' && h[1] >= '0' && h[1] <= '9') {
                long off = 0, e;
                for (k = 1; k < 16 && h[k] >= '0' && h[k] <= '9'; k++) off = off * 10 + (h[k] - '0');
                if (!longs || off >= nlongs) die("bad long member name", path);
                e = off;
                while (e < nlongs && longs[e] != '\n') e++;
                if (e > off && longs[e - 1] == '/') e--;
                name = xmalloc(e - off + 1);
                memcpy(name, longs + off, e - off);
                name[e - off] = 0;
            } else {
                int n = 16;
                while (n > 0 && (h[n - 1] == ' ' || h[n - 1] == '/')) n--;
                name = xmalloc(n + 1);
                memcpy(name, h, n);
                name[n] = 0;
            }
            a->m = xrealloc(a->m, (a->n + 1) * sizeof *a->m);
            if (a->thin) {
                char *full;
                if (name[0] == '/' || !*dir) full = name;
                else {
                    full = xmalloc(strlen(dir) + strlen(name) + 1);
                    strcpy(full, dir);
                    strcat(full, name);
                }
                a->m[a->n].name = full;
                a->m[a->n].off = -1;
            } else {
                a->m[a->n].name = name;
                a->m[a->n].off = p + 60;
            }
            a->m[a->n].size = sz;
            a->n++;
        }
        p += 60 + ((a->thin && !table) ? 0 : sz);
        if (p & 1) p++;
    }
    a->taken = xmalloc(a->n + 1);
    memset(a->taken, 0, a->n + 1);
    /* the index: big-endian count, member header offsets, names */
    if (idx && idxsz >= 4) {
        long cnt = (long)((idx[0] << 24) | (idx[1] << 16) | (idx[2] << 8) | idx[3]);
        const unsigned char *names = idx + 4 + 4 * cnt;
        long i;
        a->nsyms = (int)cnt;
        a->syms = xmalloc(cnt * sizeof *a->syms);
        a->symmem = xmalloc(cnt * sizeof *a->symmem);
        for (i = 0; i < cnt; i++) {
            long hoff = (long)((idx[4 + 4 * i] << 24) | (idx[5 + 4 * i] << 16) | (idx[6 + 4 * i] << 8) | idx[7 + 4 * i]);
            int m, which = -1;
            /* the member whose header is at hoff: walk again */
            long q = 8;
            int mi = 0;
            while (q + 60 <= len) {
                const unsigned char *h = b + q;
                long sz = 0;
                int k, table;
                for (k = 48; k < 58 && h[k] >= '0' && h[k] <= '9'; k++) sz = sz * 10 + (h[k] - '0');
                table = h[0] == '/' && (h[1] == ' ' || h[1] == '/' || memcmp(h, "/SYM64/", 7) == 0);
                if (!table) {
                    if (q == hoff) { which = mi; break; }
                    mi++;
                }
                q += 60 + ((a->thin && !table) ? 0 : sz);
                if (q & 1) q++;
            }
            m = which;
            a->syms[i] = (char *)names;
            a->symmem[i] = m;
            names += strlen((const char *)names) + 1;
        }
    }
    free(dir);
}

static void take_member(archive *a, int m)
{
    const unsigned char *d;
    long len;
    char *nm;
    if (a->taken[m]) return;
    a->taken[m] = 1;
    if (a->thin) {
        unsigned char *f = read_file(a->m[m].name, &len);
        if (!f) die("cannot read", a->m[m].name);
        if (len >= 8 && (memcmp(f, "!<thin>\n", 8) == 0 || memcmp(f, "!<arch>\n", 8) == 0))
            die("an archive inside an archive", a->m[m].name);
        d = f;
        nm = xstrdup(a->m[m].name);
    } else {
        d = a->b + a->m[m].off;
        len = a->m[m].size;
        nm = xmalloc(strlen(a->path) + strlen(a->m[m].name) + 3);
        sprintf(nm, "%s(%s)", a->path, a->m[m].name);
    }
    load_obj(nm, d, len);
    add_globals(nobjs - 1);
}

/* take the members that define a symbol still undefined; 1 if any */
static int pull(archive *a)
{
    int i, any = 0;
    if (a->nsyms == 0 && a->n > 0) {
        /* no index: look into each member's symbols */
        int m;
        for (m = 0; m < a->n; m++) {
            int before = nobjs, j, want = 0;
            iobj *o;
            if (a->taken[m]) continue;
            /* a trial read, without adding the globals */
            {
                const unsigned char *d;
                long len;
                if (a->thin) {
                    unsigned char *f = read_file(a->m[m].name, &len);
                    if (!f) die("cannot read", a->m[m].name);
                    d = f;
                } else { d = a->b + a->m[m].off; len = a->m[m].size; }
                load_obj(a->m[m].name, d, len);
            }
            o = &objs[before];
            for (j = 1; j < o->nsym && !want; j++) {
                int g;
                if ((o->sym[j].info >> 4) == STB_LOCAL || o->sym[j].shndx == SHN_UNDEF) continue;
                g = gfind(o->sym[j].name, 0);
                if (g >= 0 && gs[g].defined == 0) want = 1;
            }
            nobjs = before;
            if (want) { take_member(a, m); any = 1; }
        }
        return any;
    }
    for (i = 0; i < a->nsyms; i++) {
        int g, m = a->symmem[i];
        if (m < 0 || a->taken[m]) continue;
        g = gfind(a->syms[i], 0);
        if (g >= 0 && gs[g].defined == 0) { take_member(a, m); any = 1; }
    }
    return any;
}

/* ---- output sections ---- */
typedef struct {
    char *name;
    unsigned type;
    unsigned long long flags, entsize, align, size;
    unsigned link, info;   /* for groups and link-order sections: input refs */
    int link_obj, link_sec;    /* SHF_LINK_ORDER: the input section linked */
    int group_obj, group_sec;  /* SHT_GROUP: the input group */
    int solo;                  /* not merged by name */
    unsigned char *data;
    long cap;
    int index;                 /* its section header index */
    int rela;                  /* its relocation section's header index, 0 none */
    int symidx;                /* its STT_SECTION symbol */
} osec;

static osec *os;
static int nos;

static int out_section(iobj *o, int si)
{
    isec *s = &o->sec[si];
    int i, solo = (s->flags & (SHF_GROUP | SHF_LINK_ORDER)) != 0 || s->type == SHT_GROUP;
    if (!solo)
        for (i = 0; i < nos; i++)
            if (!os[i].solo && os[i].type == s->type && strcmp(os[i].name, s->name) == 0 &&
                os[i].flags == s->flags && os[i].entsize == s->entsize)
                return i;
    os = xrealloc(os, (nos + 1) * sizeof *os);
    memset(&os[nos], 0, sizeof os[nos]);
    os[nos].name = s->name;
    os[nos].type = s->type;
    os[nos].flags = s->flags;
    os[nos].entsize = s->entsize;
    os[nos].align = 1;
    os[nos].solo = solo;
    os[nos].link_obj = os[nos].group_obj = -1;
    return nos++;
}

/* x86 NOPs over n bytes, as GNU ld pads code: the 10-byte
   nopw %cs:0L(%rax,%rax,1) repeated, then the one that fits the rest
   (i386: 66 90 and 90) */
static int outcls;   /* 64 or 32; set from -m or the first object */

static void nop_fill(unsigned char *p, unsigned long long n, int cls)
{
    static const unsigned char nops[10][10] = {
        { 0x90 }, { 0x66, 0x90 }, { 0x0f, 0x1f, 0x00 }, { 0x0f, 0x1f, 0x40, 0x00 },
        { 0x0f, 0x1f, 0x44, 0x00, 0x00 }, { 0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00 },
        { 0x0f, 0x1f, 0x80, 0x00, 0x00, 0x00, 0x00 }, { 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00 },
        { 0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00 },
        { 0x66, 0x2e, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00 } };
    unsigned long long big = cls == 32 ? 2 : 10;
    while (n >= big) { memcpy(p, nops[big - 1], (size_t)big); p += big; n -= big; }
    if (n) memcpy(p, nops[n - 1], (size_t)n);
}

static void append(osec *q, iobj *o, isec *s)
{
    unsigned long long al = s->align ? s->align : 1, at;
    at = (q->size + al - 1) / al * al;
    if (al > q->align) q->align = al;
    if (q->type != SHT_NOBITS) {
        if ((long)(at + s->size) > q->cap) {
            q->cap = (long)(at + s->size) * 2 + 64;
            q->data = xrealloc(q->data, q->cap);
        }
        /* ld -r pads code with NOPs too: objtool decodes vmlinux.o's
           .text from its start, and zeros put it out of step
           (secondary_startup_64(): can't find starting instruction) */
        if (q->flags & 4) nop_fill(q->data + q->size, at - q->size, outcls ? outcls : o->cls);
        else memset(q->data + q->size, 0, at - q->size);
        if (s->size) memcpy(q->data + at, s->data, s->size);
    }
    s->off = at;
    q->size = at + s->size;
    (void)o;
}

/* ---- output buffer ---- */
static unsigned char *ob;
static long olen, ocap;

static void oput(const void *p, long n)
{
    if (olen + n > ocap) {
        ocap = (olen + n) * 2 + 4096;
        ob = xrealloc(ob, ocap);
    }
    memcpy(ob + olen, p, n);
    olen += n;
}

static void opad(long al)
{
    static const unsigned char z[16];
    while (olen % al) oput(z, 1);
}

/* the output string tables */
static char *strtab, *shstr;
static long nstr, capstr, nsh, capsh;

static unsigned addstr(char **t, long *n, long *cap, const char *s)
{
    long k = strlen(s) + 1;
    unsigned at = (unsigned)*n;
    if (*n + k > *cap) {
        *cap = (*n + k) * 2 + 1024;
        *t = xrealloc(*t, *cap);
    }
    memcpy(*t + *n, s, k);
    *n += k;
    return at;
}

/* ---- the -r link ---- */
static int link_r(const char *outpath)
{
    int oi, i, j;
    /* COMDAT groups: the first of each signature stays */
    char **seen = NULL;
    int nseen = 0;
    unsigned char *syms = NULL;
    long nsyms = 0, capsyms = 0;
    int nlocal;
    int shnum, shstrndx, symtabndx, strtabndx;
    long shoff;
    FILE *f;

    for (oi = 0; oi < nobjs; oi++)
        if (objs[oi].cls != 64) die("ld -r of i386 objects is not supported", objs[oi].path);
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsec; i++) {
            isec *s = &o->sec[i];
            if (s->type != SHT_GROUP) continue;
            {
                const char *sig = o->sym[s->info].name;
                unsigned fl = (unsigned)rd(s->data, 4);
                int dup = 0, k;
                if (fl & GRP_COMDAT) {
                    for (k = 0; k < nseen; k++) if (strcmp(seen[k], sig) == 0) dup = 1;
                    if (!dup) { seen = xrealloc(seen, (nseen + 1) * sizeof *seen); seen[nseen++] = (char *)sig; }
                }
                if (dup) {
                    /* the group and its members out */
                    unsigned long long w;
                    s->out = -2;
                    for (w = 4; w < s->size; w += 4) o->sec[rd(s->data + w, 4)].out = -2;
                }
            }
        }
    }
    /* sections into output sections, in the order they come */
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsec; i++) {
            isec *s = &o->sec[i];
            int q;
            if (s->out == -2) { s->out = -1; continue; }
            if (s->type == SHT_SYMTAB || s->type == SHT_STRTAB || s->type == SHT_RELA ||
                s->type == SHT_NULL || s->type == SHT_SYMTAB_SHNDX) continue;
            q = out_section(o, i);
            if (s->type == SHT_GROUP) { os[q].group_obj = oi; os[q].group_sec = i; }
            if (s->flags & SHF_LINK_ORDER) { os[q].link_obj = oi; os[q].link_sec = (int)s->link; }
            append(&os[q], o, s);
            s->out = q;
        }
    }
    /* section headers: null, the output sections, then each one's .rela,
       then .symtab .strtab .shstrtab */
    addstr(&shstr, &nsh, &capsh, "");
    for (i = 0; i < nos; i++) os[i].index = 1 + i;
    shnum = 1 + nos;
    for (i = 0; i < nos; i++) {
        int has = 0;
        for (oi = 0; oi < nobjs && !has; oi++) {
            iobj *o = &objs[oi];
            for (j = 1; j < o->nsec; j++)
                if (o->sec[j].type == SHT_RELA && o->sec[j].info < (unsigned)o->nsec &&
                    o->sec[o->sec[j].info].out == i) { has = 1; break; }
        }
        if (has) os[i].rela = shnum++;
    }
    symtabndx = shnum++;
    strtabndx = shnum++;
    shstrndx = shnum++;

    /* symbols: null, a section symbol per output section, every input's
       locals, then the globals */
    addstr(&strtab, &nstr, &capstr, "");
#define PUTSYM(nm, info_, other_, shndx_, value_, size_) do { \
        if ((nsyms + 1) * 24 > capsyms) { capsyms = (nsyms + 1) * 48 + 4096; syms = xrealloc(syms, capsyms); } \
        { unsigned char *e_ = syms + nsyms * 24; memset(e_, 0, 24); \
          wr(e_, (nm), 4); e_[4] = (unsigned char)(info_); e_[5] = (unsigned char)(other_); \
          wr(e_ + 6, (shndx_), 2); wr(e_ + 8, (value_), 8); wr(e_ + 16, (size_), 8); } \
        nsyms++; } while (0)
    PUTSYM(0, 0, 0, 0, 0, 0);
    for (i = 0; i < nos; i++) {
        os[i].symidx = (int)nsyms;
        PUTSYM(0, STT_SECTION, 0, os[i].index, 0, 0);
    }
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsym; i++) {
            isym *y = &o->sym[i];
            int t = y->info & 15;
            unsigned shndx;
            unsigned long long v;
            if ((y->info >> 4) != STB_LOCAL) continue;
            if (t == STT_SECTION) {
                if (y->shndx < (unsigned)o->nsec && o->sec[y->shndx].out >= 0)
                    y->out = os[o->sec[y->shndx].out].symidx;
                continue;
            }
            shndx = y->shndx;
            v = y->value;
            if (shndx != SHN_UNDEF && shndx < 0xff00) {
                if (shndx >= (unsigned)o->nsec || o->sec[shndx].out < 0) continue;   /* in a dropped group */
                v += o->sec[shndx].off;
                shndx = os[o->sec[shndx].out].index;
            }
            y->out = (int)nsyms;
            PUTSYM(addstr(&strtab, &nstr, &capstr, y->name), y->info, y->other, shndx, v, y->size);
        }
    }
    nlocal = (int)nsyms;
    for (i = 0; i < ngs; i++) {
        gsym *g = &gs[i];
        iobj *o = &objs[g->obj];
        isym *y = &o->sym[g->sym];
        unsigned shndx = y->shndx;
        unsigned long long v = y->value, sz = y->size;
        unsigned char info = y->info;
        if (g->defined == 3) { shndx = SHN_COMMON; v = g->calign; sz = g->csize; }
        else if (g->defined == 0) { shndx = SHN_UNDEF; v = 0; sz = 0; }
        else if (shndx < 0xff00) {
            if (o->sec[shndx].out < 0) { shndx = SHN_UNDEF; v = 0; sz = 0; }
            else { v += o->sec[shndx].off; shndx = os[o->sec[shndx].out].index; }
        }
        /* an undefined weak reference stays weak; a strong one makes it global */
        if (g->defined == 0) {
            int k, strong = 0;
            for (oi = 0; oi < nobjs && !strong; oi++)
                for (k = 1; k < objs[oi].nsym; k++)
                    if ((objs[oi].sym[k].info >> 4) == STB_GLOBAL && objs[oi].sym[k].shndx == SHN_UNDEF &&
                        strcmp(objs[oi].sym[k].name, g->name) == 0) { strong = 1; break; }
            info = (unsigned char)(((strong ? STB_GLOBAL : STB_WEAK) << 4) | (info & 15));
        }
        g->out = (int)nsyms;
        PUTSYM(addstr(&strtab, &nstr, &capstr, g->name), info, y->other, shndx, v, sz);
    }
    /* every input global symbol to its output one */
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsym; i++)
            if ((o->sym[i].info >> 4) != STB_LOCAL) o->sym[i].out = gs[gfind(o->sym[i].name, 0)].out;
    }

    /* the file: header, section bodies, relocations, tables, headers */
    olen = 0;
    {
        unsigned char eh[64];
        memset(eh, 0, 64);
        oput(eh, 64);
    }
    {
        long *secoff = xmalloc((shnum + 1) * sizeof *secoff);
        unsigned long long *secsize = xmalloc((shnum + 1) * sizeof *secsize);
        memset(secoff, 0, (shnum + 1) * sizeof *secoff);
        memset(secsize, 0, (shnum + 1) * sizeof *secsize);
        for (i = 0; i < nos; i++) {
            osec *q = &os[i];
            if (q->type == SHT_GROUP) {
                /* the group's word list, with its members' output indices */
                iobj *o = &objs[q->group_obj];
                isec *s = &o->sec[q->group_sec];
                unsigned long long w;
                for (w = 4; w < s->size; w += 4) {
                    isec *m = &o->sec[rd(s->data + w, 4)];
                    if (m->out >= 0) wr(q->data + w, os[m->out].index, 4);
                }
            }
            opad(q->align > 16 ? 16 : (long)q->align);
            while (olen % (long)(q->align ? q->align : 1)) { unsigned char z = 0; oput(&z, 1); }
            secoff[q->index] = olen;
            secsize[q->index] = q->size;
            if (q->type != SHT_NOBITS && q->size) oput(q->data, (long)q->size);
        }
        /* relocations */
        for (i = 0; i < nos; i++) {
            if (!os[i].rela) continue;
            opad(8);
            secoff[os[i].rela] = olen;
            for (oi = 0; oi < nobjs; oi++) {
                iobj *o = &objs[oi];
                for (j = 1; j < o->nsec; j++) {
                    isec *r = &o->sec[j];
                    isec *t;
                    unsigned long long k;
                    if (r->type != SHT_RELA || r->info >= (unsigned)o->nsec) continue;
                    t = &o->sec[r->info];
                    if (t->out != i) continue;
                    for (k = 0; k + 24 <= r->size; k += 24) {
                        unsigned char e[24];
                        unsigned long long off = rd(r->data + k, 8), info = rd(r->data + k + 8, 8);
                        long long add = (long long)rd(r->data + k + 16, 8);
                        unsigned sidx = (unsigned)(info >> 32), typ = (unsigned)info;
                        int outsym = 0;
                        if (sidx) {
                            isym *y = &o->sym[sidx];
                            if ((y->info & 15) == STT_SECTION && (y->info >> 4) == STB_LOCAL) {
                                if (y->shndx >= (unsigned)o->nsec || o->sec[y->shndx].out < 0) {
                                    /* a relocation into a dropped group: to nothing */
                                    outsym = 0;
                                } else {
                                    outsym = os[o->sec[y->shndx].out].symidx;
                                    add += (long long)o->sec[y->shndx].off;
                                }
                            } else if (y->out < 0) {
                                fprintf(stderr, "%s: %s: a relocation against `%s', which is dropped\n", prog, o->path, y->name);
                                exit(1);
                            } else outsym = y->out;
                        }
                        wr(e, off + t->off, 8);
                        wr(e + 8, ((unsigned long long)outsym << 32) | typ, 8);
                        wr(e + 16, (unsigned long long)add, 8);
                        oput(e, 24);
                    }
                }
            }
            secsize[os[i].rela] = olen - secoff[os[i].rela];
        }
        opad(8);
        secoff[symtabndx] = olen;
        oput(syms, nsyms * 24);
        secsize[symtabndx] = nsyms * 24;
        secoff[strtabndx] = olen;
        oput(strtab, nstr);
        secsize[strtabndx] = nstr;
        /* section names */
        {
            unsigned *nameoff = xmalloc((shnum + 1) * sizeof *nameoff);
            char *rn;
            for (i = 0; i < nos; i++) {
                nameoff[os[i].index] = addstr(&shstr, &nsh, &capsh, os[i].name);
                if (os[i].rela) {
                    rn = xmalloc(strlen(os[i].name) + 6);
                    sprintf(rn, ".rela%s", os[i].name);
                    nameoff[os[i].rela] = addstr(&shstr, &nsh, &capsh, rn);
                    free(rn);
                }
            }
            nameoff[symtabndx] = addstr(&shstr, &nsh, &capsh, ".symtab");
            nameoff[strtabndx] = addstr(&shstr, &nsh, &capsh, ".strtab");
            nameoff[shstrndx] = addstr(&shstr, &nsh, &capsh, ".shstrtab");
            secoff[shstrndx] = olen;
            oput(shstr, nsh);
            secsize[shstrndx] = nsh;
            opad(8);
            shoff = olen;
            {
                unsigned char h[64];
                memset(h, 0, 64);
                oput(h, 64);                                    /* null */
                for (i = 0; i < nos; i++) {
                    osec *q = &os[i];
                    unsigned link = 0, info = 0;
                    memset(h, 0, 64);
                    if (q->type == SHT_GROUP) {
                        iobj *o = &objs[q->group_obj];
                        link = symtabndx;
                        info = (unsigned)o->sym[o->sec[q->group_sec].info].out;
                    } else if (q->link_obj >= 0) {
                        isec *l = &objs[q->link_obj].sec[q->link_sec];
                        link = l->out >= 0 ? (unsigned)os[l->out].index : 0;
                    }
                    wr(h, nameoff[q->index], 4);
                    wr(h + 4, q->type, 4);
                    wr(h + 8, q->flags, 8);
                    wr(h + 24, secoff[q->index], 8);
                    wr(h + 32, secsize[q->index], 8);
                    wr(h + 40, link, 4);
                    wr(h + 44, info, 4);
                    wr(h + 48, q->align, 8);
                    wr(h + 56, q->entsize, 8);
                    oput(h, 64);
                }
                for (i = 0; i < nos; i++) {
                    if (!os[i].rela) continue;
                    memset(h, 0, 64);
                    wr(h, nameoff[os[i].rela], 4);
                    wr(h + 4, SHT_RELA, 4);
                    wr(h + 8, 0x40, 8);                         /* SHF_INFO_LINK */
                    wr(h + 24, secoff[os[i].rela], 8);
                    wr(h + 32, secsize[os[i].rela], 8);
                    wr(h + 40, symtabndx, 4);
                    wr(h + 44, os[i].index, 4);
                    wr(h + 48, 8, 8);
                    wr(h + 56, 24, 8);
                    oput(h, 64);
                }
                memset(h, 0, 64);
                wr(h, nameoff[symtabndx], 4); wr(h + 4, SHT_SYMTAB, 4);
                wr(h + 24, secoff[symtabndx], 8); wr(h + 32, secsize[symtabndx], 8);
                wr(h + 40, strtabndx, 4); wr(h + 44, nlocal, 4); wr(h + 48, 8, 8); wr(h + 56, 24, 8);
                oput(h, 64);
                memset(h, 0, 64);
                wr(h, nameoff[strtabndx], 4); wr(h + 4, SHT_STRTAB, 4);
                wr(h + 24, secoff[strtabndx], 8); wr(h + 32, secsize[strtabndx], 8); wr(h + 48, 1, 8);
                oput(h, 64);
                memset(h, 0, 64);
                wr(h, nameoff[shstrndx], 4); wr(h + 4, SHT_STRTAB, 4);
                wr(h + 24, secoff[shstrndx], 8); wr(h + 32, secsize[shstrndx], 8); wr(h + 48, 1, 8);
                oput(h, 64);
            }
        }
    }
    /* the ELF header */
    memcpy(ob, "\177ELF", 4);
    ob[4] = 2; ob[5] = 1; ob[6] = 1;
    wr(ob + 16, 1, 2);          /* ET_REL */
    wr(ob + 18, 62, 2);         /* EM_X86_64 */
    wr(ob + 20, 1, 4);
    wr(ob + 0x28, shoff, 8);
    wr(ob + 0x34, 64, 2);
    wr(ob + 0x3A, 64, 2);
    wr(ob + 0x3C, shnum, 2);
    wr(ob + 0x3E, shstrndx, 2);
    f = fopen(outpath, "wb");
    if (!f) die("cannot create", outpath);
    if (fwrite(ob, 1, olen, f) != (size_t)olen || fclose(f) != 0) die("write failed", outpath);
    return 0;
}

/* ==== a link by a GNU linker script (-T): an executable ====

   The script is read whole (cpp has run already, as for Linux's *.lds):
   SECTIONS with output sections (an address, AT(), ALIGN(), SUBALIGN(),
   (NOLOAD) (INFO), `:phdr`, `= fill`), input descriptions (file and
   section wildcards, KEEP, SORT, SORT_BY_ALIGNMENT, EXCLUDE_FILE),
   assignments (also to `.`), PROVIDE, PROVIDE_HIDDEN, HIDDEN, ASSERT,
   BYTE/SHORT/LONG/QUAD, PHDRS, ENTRY, OUTPUT_FORMAT. Expressions have
   ADDR, LOADADDR, SIZEOF, ALIGNOF, ALIGN, ABSOLUTE, DEFINED, MAX, MIN,
   CONSTANT, LOG2CEIL, SEGMENT_START, SIZEOF_HEADERS.

   The layout is repeated until no address and no symbol changes (a
   symbol may be used before the script defines it). Input sections no
   statement takes (orphans) go after the last output section of their
   kind (code, read-only, data, bss), or at the end if not allocated.
   Then every relocation is applied; --emit-relocs keeps them as well, as
   arch/x86/tools/relocs reads them. Output is ELF64 x86-64 or ELF32 i386
   (realmode.elf, setup.elf) as the inputs, -m or OUTPUT_FORMAT say. */

typedef struct ex {
    int op;
    long long num;
    char *name;
    struct ex *a, *b, *c;
} ex;

enum { E_NUM = 1, E_DOT, E_SYM, E_NEG, E_NOT, E_BNOT, E_COND, E_FN, E_BIN };
enum { B_MUL = 1, B_DIV, B_MOD, B_ADD, B_SUB, B_SHL, B_SHR, B_LT, B_GT, B_LE, B_GE,
       B_EQ, B_NE, B_BAND, B_XOR, B_BOR, B_LAND, B_LOR };

typedef struct { char *pat; int sort; char **excl; int nexcl; } spat;

typedef struct stmt {
    int kind;
    /* an assignment */
    char *sym; int aop; ex *e; int provide, hidden;
    char *msg;                     /* ASSERT */
    /* an output section */
    char *name; ex *addr, *at, *align, *subalign, *fill;
    int noload, info;
    struct stmt **items; int nitems;
    char **phdrs; int nphdrs;
    int discard;
    int q;                         /* its output section, -1 none */
    /* an input description */
    char *filepat; char **fexcl; int nfexcl; spat *pats; int npats;
    int *in_obj, *in_sec; int nin;
    /* BYTE ... QUAD */
    int width; unsigned long long dataoff; long long dataval;
} stmt;

enum { S_ASSIGN = 1, S_ASSERT, S_OSEC, S_INPUT, S_DATA, S_FILL };

typedef struct { char *name; unsigned type; ex *flags; int filehdr; } phdr_t;

typedef struct {
    char *name;
    stmt *st;
    unsigned type;
    unsigned long long flags, align, entsize;
    unsigned long long vma, lma, size;
    int alloc, keep;
    unsigned char *data;
    int index, symidx;
    unsigned long long off;
    int ph[8], nph;
    unsigned char *rel; long nrel, caprel;
} lsec;

static char *sc;
static long sp, sclen;
static const char *scpath;
static stmt **top;
static int ntop;
static phdr_t *phs;
static int nphs;
static char *entry_name;
static int outcls;
static unsigned long long maxpage = 0x1000;
static int emit_relocs, strip_debug, build_id;
/* -shared: a small shared object, as the vDSO is */
static int shared;
static char *soname;
static char *vername;              /* the version script's (one) version */
static char **vglob;               /* its global: patterns */
static int nvglob;
static int *dyn_g, ndyn;           /* the exported symbols (gs indices) */
static unsigned long dynstr_size;
static unsigned hash_nbucket;

static void serr(const char *what)
{
    long line = 1, i;
    for (i = 0; i < sp && i < sclen; i++) if (sc[i] == '\n') line++;
    fprintf(stderr, "%s: %s:%ld: %s\n", prog, scpath, line, what);
    exit(1);
}

static void skipws(void)
{
    for (;;) {
        while (sp < sclen && (sc[sp] == ' ' || sc[sp] == '\t' || sc[sp] == '\n' || sc[sp] == '\r' || sc[sp] == '\f')) sp++;
        if (sp + 1 < sclen && sc[sp] == '/' && sc[sp + 1] == '*') {
            long e = sp + 2;
            while (e + 1 < sclen && !(sc[e] == '*' && sc[e + 1] == '/')) e++;
            if (e + 1 >= sclen) serr("unterminated comment");
            sp = e + 2;
            continue;
        }
        if (sp < sclen && sc[sp] == '#') { while (sp < sclen && sc[sp] != '\n') sp++; continue; }
        break;
    }
}

static int peek(void) { skipws(); return sp < sclen ? (unsigned char)sc[sp] : 0; }
static int peek2(void) { return sp + 1 < sclen ? (unsigned char)sc[sp + 1] : 0; }

static void expect(int c)
{
    char m[40];
    if (peek() != c) { sprintf(m, "expected '%c'", c); serr(m); }
    sp++;
}

static int accept(int c) { if (peek() == c) { sp++; return 1; } return 0; }

static char *substr(long a, long b)
{
    char *s = xmalloc(b - a + 1);
    memcpy(s, sc + a, b - a);
    s[b - a] = 0;
    return s;
}

/* a word: up to a blank or a character of STOP; or a quoted string */
static char *word(const char *stop)
{
    long a;
    skipws();
    if (sp < sclen && sc[sp] == '"') {
        sp++;
        a = sp;
        while (sp < sclen && sc[sp] != '"') sp++;
        if (sp >= sclen) serr("unterminated string");
        sp++;
        return substr(a, sp - 1);
    }
    a = sp;
    while (sp < sclen && !strchr(" \t\n\r\f", sc[sp]) && !strchr(stop, sc[sp])) {
        if (sc[sp] == '/' && sp + 1 < sclen && sc[sp + 1] == '*') break;
        sp++;
    }
    return substr(a, sp);
}

static int namec(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '.' || c == '$' || c == '-';
}

static ex *mkex(int op)
{
    ex *e = xmalloc(sizeof *e);
    memset(e, 0, sizeof *e);
    e->op = op;
    return e;
}

static ex *pexpr(void);

static ex *pprimary(void)
{
    int c = peek();
    ex *e;
    if (c == '(') { sp++; e = pexpr(); expect(')'); return e; }
    if (c == '-') { sp++; e = mkex(E_NEG); e->a = pprimary(); return e; }
    if (c == '+') { sp++; return pprimary(); }
    if (c == '!') { sp++; e = mkex(E_NOT); e->a = pprimary(); return e; }
    if (c == '~') { sp++; e = mkex(E_BNOT); e->a = pprimary(); return e; }
    if (c >= '0' && c <= '9') {
        unsigned long long v = 0;
        int base = 10;
        if (sc[sp] == '0' && (peek2() == 'x' || peek2() == 'X')) { base = 16; sp += 2; }
        else if (sc[sp] == '0') base = 8;
        for (;;) {
            int ch = sp < sclen ? sc[sp] : 0, d;
            if (ch >= '0' && ch <= '9') d = ch - '0';
            else if (base == 16 && ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
            else if (base == 16 && ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
            else break;
            if (d >= base) serr("bad number");
            v = v * base + d;
            sp++;
        }
        if (sp < sclen && (sc[sp] == 'K' || sc[sp] == 'k')) { v <<= 10; sp++; }
        else if (sp < sclen && (sc[sp] == 'M' || sc[sp] == 'm')) { v <<= 20; sp++; }
        e = mkex(E_NUM);
        e->num = (long long)v;
        return e;
    }
    if (c == '"') { e = mkex(E_SYM); e->name = word(""); return e; }
    if (namec(c) && c != '-') {
        long a = sp;
        char *nm;
        while (sp < sclen && namec((unsigned char)sc[sp])) {
            if (sc[sp] == '-' && sp == a + 1 && sc[a] == '.') break;   /* .-4 */
            sp++;
        }
        nm = substr(a, sp);
        if (strcmp(nm, ".") == 0) return mkex(E_DOT);
        if (peek() == '(') {
            sp++;
            e = mkex(E_FN);
            e->name = nm;
            if (!strcmp(nm, "ADDR") || !strcmp(nm, "LOADADDR") || !strcmp(nm, "SIZEOF") ||
                !strcmp(nm, "ALIGNOF") || !strcmp(nm, "DEFINED") || !strcmp(nm, "CONSTANT")) {
                e->a = mkex(E_SYM);
                e->a->name = word("()");
            } else if (peek() != ')') {
                e->a = pexpr();
                if (accept(',')) {
                    if (!strcmp(nm, "ASSERT")) { e->b = mkex(E_SYM); e->b->name = word(")"); }
                    else e->b = pexpr();
                }
            }
            expect(')');
            return e;
        }
        e = mkex(E_SYM);
        e->name = nm;
        return e;
    }
    serr("expected an expression");
    return NULL;
}

static int peekop(int *prec, int *len)
{
    int c, d;
    skipws();
    if (sp >= sclen) return 0;
    c = sc[sp];
    d = peek2();
    *len = 2;
    if (c == '<' && d == '<') { if (sp + 2 < sclen && sc[sp + 2] == '=') return 0; *prec = 9; return B_SHL; }
    if (c == '>' && d == '>') { if (sp + 2 < sclen && sc[sp + 2] == '=') return 0; *prec = 9; return B_SHR; }
    if (c == '<' && d == '=') { *prec = 8; return B_LE; }
    if (c == '>' && d == '=') { *prec = 8; return B_GE; }
    if (c == '=' && d == '=') { *prec = 7; return B_EQ; }
    if (c == '!' && d == '=') { *prec = 7; return B_NE; }
    if (c == '&' && d == '&') { *prec = 3; return B_LAND; }
    if (c == '|' && d == '|') { *prec = 2; return B_LOR; }
    *len = 1;
    if (d == '=') return 0;
    switch (c) {
    case '*': *prec = 11; return B_MUL;
    case '/': *prec = 11; return B_DIV;
    case '%': *prec = 11; return B_MOD;
    case '+': *prec = 10; return B_ADD;
    case '-': *prec = 10; return B_SUB;
    case '<': *prec = 8; return B_LT;
    case '>': *prec = 8; return B_GT;
    case '&': *prec = 6; return B_BAND;
    case '^': *prec = 5; return B_XOR;
    case '|': *prec = 4; return B_BOR;
    }
    return 0;
}

static ex *pbin(int minp)
{
    ex *l = pprimary();
    for (;;) {
        int p, n, op = peekop(&p, &n);
        ex *e;
        if (!op || p < minp) break;
        sp += n;
        e = mkex(E_BIN);
        e->num = op;
        e->a = l;
        e->b = pbin(p + 1);
        l = e;
    }
    return l;
}

static ex *pexpr(void)
{
    ex *c = pbin(2), *e;
    if (peek() == '?') {
        sp++;
        e = mkex(E_COND);
        e->a = c;
        e->b = pexpr();
        expect(':');
        e->c = pexpr();
        return e;
    }
    return c;
}

static stmt *mkst(int k)
{
    stmt *s = xmalloc(sizeof *s);
    memset(s, 0, sizeof *s);
    s->kind = k;
    s->q = -1;
    return s;
}

static void add_st(stmt ***list, int *n, stmt *s)
{
    *list = xrealloc(*list, (*n + 1) * sizeof **list);
    (*list)[(*n)++] = s;
}

static int assign_ahead(void)
{
    int c = peek(), d = peek2();
    if (c == '=' && d != '=') return 1;
    if (c && strchr("+-*/&|", c) && d == '=') return 1;
    if ((c == '<' || c == '>') && d == c && sp + 2 < sclen && sc[sp + 2] == '=') return 1;
    return 0;
}

/* a word that may run into its assignment operator (`.+=4`) */
static char *stword(void)
{
    char *w = word("(){};,=:");
    long n = strlen(w);
    if (n > 1 && strchr("+-*/&|", w[n - 1]) && sp < sclen && sc[sp] == '=') { w[n - 1] = 0; sp--; }
    return w;
}

static stmt *passign(char *sym)
{
    stmt *s = mkst(S_ASSIGN);
    int c = peek();
    s->sym = sym;
    if (c == '=') { sp++; s->aop = '='; }
    else if (strchr("+-*/&|", c) && peek2() == '=') { s->aop = c; sp += 2; }
    else if ((c == '<' || c == '>') && peek2() == c) { s->aop = c; sp += 3; }
    else serr("expected an assignment");
    s->e = pexpr();
    accept(';');
    return s;
}

static stmt *pprovide(const char *w)
{
    stmt *s;
    char *nm;
    expect('(');
    nm = word("(){};,=:");
    s = passign(nm);
    expect(')');
    accept(';');
    s->provide = strcmp(w, "HIDDEN") != 0;
    s->hidden = strcmp(w, "PROVIDE") != 0;
    return s;
}

static stmt *passert(void)
{
    stmt *s = mkst(S_ASSERT);
    expect('(');
    s->e = pexpr();
    expect(',');
    s->msg = word(")");
    expect(')');
    accept(';');
    return s;
}

static void add_spat(stmt *s, char *w, int sort, char **excl, int nexcl)
{
    s->pats = xrealloc(s->pats, (s->npats + 1) * sizeof *s->pats);
    s->pats[s->npats].pat = w;
    s->pats[s->npats].sort = sort;
    s->pats[s->npats].excl = excl;
    s->pats[s->npats].nexcl = nexcl;
    s->npats++;
}

static char **pexclude(int *n)
{
    char **l = NULL;
    *n = 0;
    expect('(');
    while (peek() != ')') {
        if (!peek()) serr("unexpected end of script");
        l = xrealloc(l, (*n + 1) * sizeof *l);
        l[(*n)++] = word("()");
    }
    sp++;
    return l;
}

static void pinput(stmt *s, char *filepat)
{
    char **excl = NULL;
    int nexcl = 0;
    if (!strcmp(filepat, "EXCLUDE_FILE")) {
        s->fexcl = pexclude(&s->nfexcl);
        filepat = word("(){};,");
    }
    s->filepat = filepat;
    if (peek() != '(') return;
    sp++;
    while (peek() != ')') {
        char *w;
        int sort = 0, depth = 0;
        if (!peek()) serr("unexpected end of script");
        if (accept(',')) continue;
        w = word("(),");
        if (!strcmp(w, "EXCLUDE_FILE")) { excl = pexclude(&nexcl); continue; }
        while (!strncmp(w, "SORT", 4)) {
            if (!strcmp(w, "SORT_BY_ALIGNMENT")) sort = 2;
            else if (!strcmp(w, "SORT_BY_INIT_PRIORITY")) sort = 3;
            else if (strcmp(w, "SORT_NONE") != 0 && !sort) sort = 1;
            expect('(');
            depth++;
            w = word("(),");
        }
        if (!*w) serr("expected a section pattern");
        add_spat(s, w, sort, excl, nexcl);
        if (depth) {
            while (peek() != ')') {
                if (accept(',')) continue;
                add_spat(s, word("(),"), sort, excl, nexcl);
            }
            while (depth--) expect(')');
        }
        excl = NULL;
        nexcl = 0;
    }
    sp++;
}

static void pitems(stmt *o)
{
    while (peek() != '}') {
        char *w;
        stmt *s;
        if (!peek()) serr("unexpected end of script");
        if (accept(';')) continue;
        w = stword();
        if (!*w) serr("unexpected character");
        if (!strcmp(w, "PROVIDE") || !strcmp(w, "PROVIDE_HIDDEN") || !strcmp(w, "HIDDEN")) s = pprovide(w);
        else if (!strcmp(w, "ASSERT")) s = passert();
        else if (!strcmp(w, "KEEP")) {
            expect('(');
            s = mkst(S_INPUT);
            pinput(s, word("(){};,"));
            expect(')');
        }
        else if (!strcmp(w, "CONSTRUCTORS") || !strcmp(w, "CREATE_OBJECT_SYMBOLS")) continue;
        else if (!strcmp(w, "BYTE") || !strcmp(w, "SHORT") || !strcmp(w, "LONG") || !strcmp(w, "QUAD") || !strcmp(w, "SQUAD")) {
            s = mkst(S_DATA);
            s->width = w[0] == 'B' ? 1 : w[0] == 'S' && w[1] == 'H' ? 2 : w[0] == 'L' ? 4 : 8;
            expect('(');
            s->e = pexpr();
            expect(')');
            accept(';');
        }
        else if (!strcmp(w, "FILL")) {
            s = mkst(S_FILL);
            expect('(');
            s->e = pexpr();
            expect(')');
            accept(';');
        }
        else if (assign_ahead()) s = passign(w);
        else { s = mkst(S_INPUT); pinput(s, w); }
        add_st(&o->items, &o->nitems, s);
    }
}

static int type_ahead(void)
{
    long save = sp;
    char *w;
    int r = 0;
    if (peek() != '(') return 0;
    sp++;
    w = word("()");
    if (!strcmp(w, "NOLOAD") || !strcmp(w, "INFO") || !strcmp(w, "COPY") || !strcmp(w, "DSECT") ||
        !strcmp(w, "OVERLAY") || !strcmp(w, "READONLY")) r = peek() == ')';
    sp = save;
    return r;
}

static void ptype(stmt *s)
{
    char *w;
    expect('(');
    w = word("()");
    if (!strcmp(w, "NOLOAD")) s->noload = 1;
    else if (strcmp(w, "READONLY") != 0) s->info = 1;
    expect(')');
}

static stmt *posec(char *name)
{
    stmt *s = mkst(S_OSEC);
    s->name = name;
    s->discard = !strcmp(name, "/DISCARD/");
    if (peek() != ':') {
        if (type_ahead()) ptype(s);
        else {
            s->addr = pexpr();
            if (type_ahead()) ptype(s);
        }
    }
    expect(':');
    while (peek() != '{') {
        char *w = word("(){};,=:");
        if (!strcmp(w, "AT")) { expect('('); s->at = pexpr(); expect(')'); }
        else if (!strcmp(w, "ALIGN")) { expect('('); s->align = pexpr(); expect(')'); }
        else if (!strcmp(w, "SUBALIGN")) { expect('('); s->subalign = pexpr(); expect(')'); }
        else if (!strcmp(w, "ONLY_IF_RO") || !strcmp(w, "ONLY_IF_RW") || !strcmp(w, "ALIGN_WITH_INPUT")) ;
        else serr("unknown output section attribute");
    }
    expect('{');
    pitems(s);
    expect('}');
    for (;;) {
        int c = peek();
        if (c == '>') { sp++; word("(){};,=:"); continue; }
        if (c == 'A' && sp + 2 < sclen && !strncmp(sc + sp, "AT>", 3)) { sp += 3; word("(){};,=:"); continue; }
        if (c == ':' ) {
            sp++;
            s->phdrs = xrealloc(s->phdrs, (s->nphdrs + 1) * sizeof *s->phdrs);
            s->phdrs[s->nphdrs++] = word("(){};,=:");
            continue;
        }
        if (c == '=' && peek2() != '=') { sp++; s->fill = pexpr(); continue; }
        if (c == ',') { sp++; continue; }
        break;
    }
    return s;
}

static void pphdrs(void)
{
    expect('{');
    while (peek() != '}') {
        phdr_t p;
        char *t;
        if (!peek()) serr("unexpected end of script");
        memset(&p, 0, sizeof p);
        p.name = word("(){};,=:");
        t = word("(){};,=:");
        if (!strcmp(t, "PT_LOAD")) p.type = 1;
        else if (!strcmp(t, "PT_DYNAMIC")) p.type = 2;
        else if (!strcmp(t, "PT_INTERP")) p.type = 3;
        else if (!strcmp(t, "PT_NOTE")) p.type = 4;
        else if (!strcmp(t, "PT_PHDR")) p.type = 6;
        else if (!strcmp(t, "PT_TLS")) p.type = 7;
        else if (!strcmp(t, "PT_GNU_STACK")) p.type = 0x6474e551;
        else if (t[0] >= '0' && t[0] <= '9') p.type = (unsigned)strtoul(t, NULL, 0);
        else serr("unknown program header type");
        while (peek() != ';') {
            char *w = word("(){};,=:");
            if (!strcmp(w, "FLAGS")) { expect('('); p.flags = pexpr(); expect(')'); }
            else if (!strcmp(w, "FILEHDR")) p.filehdr = 1;
            else if (!strcmp(w, "PHDRS")) ;
            else if (!strcmp(w, "AT")) { expect('('); pexpr(); expect(')'); }
            else serr("unknown program header attribute");
        }
        sp++;
        phs = xrealloc(phs, (nphs + 1) * sizeof *phs);
        phs[nphs++] = p;
    }
    sp++;
}

static void skip_parens(void)
{
    int depth = 1;
    expect('(');
    while (sp < sclen && depth) {
        if (sc[sp] == '(') depth++;
        else if (sc[sp] == ')') depth--;
        sp++;
    }
}

static void pstatements(int insections)
{
    while (peek() && (!insections || peek() != '}')) {
        char *w;
        if (accept(';')) continue;
        w = stword();
        if (!*w) serr("unexpected character");
        if (!insections && !strcmp(w, "SECTIONS")) { expect('{'); pstatements(1); expect('}'); continue; }
        if (!insections && !strcmp(w, "PHDRS")) { pphdrs(); continue; }
        if (!strcmp(w, "ENTRY")) { expect('('); entry_name = word("()"); expect(')'); continue; }
        if (!strcmp(w, "OUTPUT_FORMAT")) {
            long save;
            expect('(');
            save = sp;
            w = word("(),");
            if (!outcls) {
                if (!strcmp(w, "elf32-i386")) outcls = 32;
                else if (!strcmp(w, "elf64-x86-64")) outcls = 64;
                else serr("only elf64-x86-64 and elf32-i386");
            }
            sp = save - 1;
            skip_parens();
            continue;
        }
        if (!strcmp(w, "OUTPUT_ARCH") || !strcmp(w, "TARGET") || !strcmp(w, "SEARCH_DIR") ||
            !strcmp(w, "OUTPUT") || !strcmp(w, "NOCROSSREFS") || !strcmp(w, "EXTERN") ||
            !strcmp(w, "FORCE_COMMON_ALLOCATION") || !strcmp(w, "INHIBIT_COMMON_ALLOCATION")) {
            if (peek() == '(') skip_parens();
            continue;
        }
        if (!insections && !strcmp(w, "VERSION")) {
            expect('{');
            while (peek() != '}') {
                int global = 1;
                char *vn = NULL;
                if (!peek()) serr("unexpected end of script");
                if (peek() != '{') vn = word("{};:");
                if (vn && !vername) vername = vn;
                expect('{');
                while (peek() != '}') {
                    char *x;
                    if (!peek()) serr("unexpected end of script");
                    if (accept(';')) continue;
                    x = word("{};:");
                    if (peek() == ':' && (!strcmp(x, "global") || !strcmp(x, "local"))) { sp++; global = x[0] == 'g'; continue; }
                    if (!strcmp(x, "extern")) serr("extern in a version script is not supported");
                    if (global) { vglob = xrealloc(vglob, (nvglob + 1) * sizeof *vglob); vglob[nvglob++] = x; }
                }
                sp++;
                while (peek() != ';' && peek() != '}') { if (!peek()) serr("unexpected end of script"); word("{};"); }
                accept(';');
            }
            sp++;
            continue;
        }
        if (!strcmp(w, "INCLUDE") || !strcmp(w, "INPUT") || !strcmp(w, "GROUP") || !strcmp(w, "MEMORY") ||
            !strcmp(w, "OVERLAY") || !strcmp(w, "INSERT")) serr("not supported in a script yet");
        if (!strcmp(w, "PROVIDE") || !strcmp(w, "PROVIDE_HIDDEN") || !strcmp(w, "HIDDEN")) { add_st(&top, &ntop, pprovide(w)); continue; }
        if (!strcmp(w, "ASSERT")) { add_st(&top, &ntop, passert()); continue; }
        if (assign_ahead()) { add_st(&top, &ntop, passign(w)); continue; }
        if (insections) { add_st(&top, &ntop, posec(w)); continue; }
        serr("unknown statement");
    }
}

static void read_script(const char *path)
{
    long len;
    unsigned char *b = read_file(path, &len);
    if (!b) die("cannot read the linker script", path);
    sc = (char *)b;
    sclen = len;
    sp = 0;
    scpath = path;
    pstatements(0);
}

/* ---- matching ---- */
static int glob1(const char *p, const char *s)
{
    while (*p) {
        if (*p == '*') {
            p++;
            if (!*p) return 1;
            for (; *s; s++) if (glob1(p, s)) return 1;
            return glob1(p, s);
        }
        if (!*s) return 0;
        if (*p == '?') { p++; s++; continue; }
        if (*p == '[') {
            const char *q = p + 1;
            int neg = 0, ok = 0;
            if (*q == '!' || *q == '^') { neg = 1; q++; }
            if (*q == ']') { if (*s == ']') ok = 1; q++; }
            while (*q && *q != ']') {
                if (q[1] == '-' && q[2] && q[2] != ']') { if (*s >= q[0] && *s <= q[2]) ok = 1; q += 3; }
                else { if (*s == *q) ok = 1; q++; }
            }
            if (*q != ']') { if (*s != '[') return 0; p++; s++; continue; }
            if (ok == neg) return 0;
            p = q + 1;
            s++;
            continue;
        }
        if (*p != *s) return 0;
        p++;
        s++;
    }
    return *s == 0;
}

static int file_match(const char *pat, const char *path)
{
    const char *b, *m;
    if (!strcmp(pat, "*")) return 1;
    if (glob1(pat, path)) return 1;
    b = strrchr(path, '/');
    if (b && glob1(pat, b + 1)) return 1;
    m = strrchr(path, '(');
    if (m) {
        char t[512];
        long n = strlen(m + 1);
        if (n > 0 && n < 512) {
            memcpy(t, m + 1, n);
            t[n - 1] = 0;
            if (glob1(pat, t)) return 1;
        }
    }
    return 0;
}

static int special_section(isec *s)
{
    return s->type == SHT_NULL || s->type == SHT_SYMTAB || (s->type == SHT_STRTAB && strcmp(s->name, ".dynstr") != 0) || s->type == SHT_RELA ||
           s->type == SHT_REL || s->type == SHT_GROUP || s->type == SHT_SYMTAB_SHNDX ||
           (s->type == 11 && strcmp(s->name, ".dynsym") != 0) ||
           !strcmp(s->name, ".note.GNU-stack");
}

static void take_into(stmt *it, int oi, int si)
{
    it->in_obj = xrealloc(it->in_obj, (it->nin + 1) * sizeof *it->in_obj);
    it->in_sec = xrealloc(it->in_sec, (it->nin + 1) * sizeof *it->in_sec);
    it->in_obj[it->nin] = oi;
    it->in_sec[it->nin] = si;
    it->nin++;
}

static void match_input(stmt *o, stmt *it)
{
    int oi, i, k, start = it->nin, sorted = 0;
    for (k = 0; k < it->npats; k++) if (it->pats[k].sort) sorted = it->pats[k].sort;
    for (oi = 0; oi < nobjs; oi++) {
        iobj *ob_ = &objs[oi];
        int ex_ = 0;
        if (!file_match(it->filepat, ob_->path)) continue;
        for (k = 0; k < it->nfexcl; k++) if (file_match(it->fexcl[k], ob_->path)) ex_ = 1;
        if (ex_) continue;
        for (i = 1; i < ob_->nsec; i++) {
            isec *s = &ob_->sec[i];
            int hit = 0;
            if (s->ost || s->out == -2 || special_section(s)) continue;
            if (it->npats == 0) hit = 1;
            for (k = 0; k < it->npats && !hit; k++) {
                int j, x = 0;
                if (!glob1(it->pats[k].pat, s->name)) continue;
                for (j = 0; j < it->pats[k].nexcl; j++) if (file_match(it->pats[k].excl[j], ob_->path)) x = 1;
                if (!x) hit = 1;
            }
            if (!hit) continue;
            s->ost = o;
            take_into(it, oi, i);
        }
    }
    if (sorted) {
        /* a stable insertion sort: by name, or by alignment, largest first */
        for (i = start + 1; i < it->nin; i++) {
            int a = it->in_obj[i], b = it->in_sec[i];
            isec *x = &objs[a].sec[b];
            k = i - 1;
            while (k >= start) {
                isec *y = &objs[it->in_obj[k]].sec[it->in_sec[k]];
                int after = sorted == 2 ? y->align < x->align : strcmp(y->name, x->name) > 0;
                if (!after) break;
                it->in_obj[k + 1] = it->in_obj[k];
                it->in_sec[k + 1] = it->in_sec[k];
                k--;
            }
            it->in_obj[k + 1] = a;
            it->in_sec[k + 1] = b;
        }
    }
}

static int sec_class(unsigned long long flags, unsigned type)
{
    if (!(flags & 2)) return 0;               /* not allocated */
    if (flags & 4) return 1;                  /* code */
    if (!(flags & 1)) return 2;               /* read-only */
    return type == SHT_NOBITS ? 4 : 3;        /* bss, data */
}

static int osec_class(stmt *s)
{
    int k, j;
    for (k = 0; k < s->nitems; k++) {
        stmt *it = s->items[k];
        if (it->kind != S_INPUT) continue;
        for (j = 0; j < it->nin; j++) {
            isec *x = &objs[it->in_obj[j]].sec[it->in_sec[j]];
            return sec_class(x->flags, x->type);
        }
    }
    return -1;
}

/* GNU ld's orphan places (ldelf_place_orphan): code after .text,
   read-only after .rodata, data after .data, bss after .bss, each later
   orphan of the kind right after the one before it, so they keep input
   order. "After the last output section of the kind" put Linux's
   .data.<name> orphans past .init.begin: into the init memory the kernel
   frees and poisons (0xcc) once it has booted. */
static const char *orphan_anchor[5] = { NULL, ".text", ".rodata", ".data", ".bss" };

static void place_orphans(void)
{
    int oi, i, k;
    stmt *after[5] = { NULL, NULL, NULL, NULL, NULL };
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsec; i++) {
            isec *s = &o->sec[i];
            stmt *st = NULL, *it;
            int cls, at;
            if (s->ost || s->out == -2 || special_section(s)) continue;
            if (s->size == 0 && !(s->flags & 2)) continue;
            if (strip_debug && !strncmp(s->name, ".debug", 6)) continue;
            for (k = 0; k < ntop; k++)
                if (top[k]->kind == S_OSEC && !top[k]->discard && !strcmp(top[k]->name, s->name)) { st = top[k]; break; }
            if (!st) {
                st = mkst(S_OSEC);
                st->name = s->name;
                it = mkst(S_INPUT);
                add_st(&st->items, &st->nitems, it);
                cls = sec_class(s->flags, s->type);
                at = ntop;
                if (cls && !after[cls])
                    for (k = 0; k < ntop; k++)
                        if (top[k]->kind == S_OSEC && !top[k]->discard && !strcmp(top[k]->name, orphan_anchor[cls])) {
                            after[cls] = top[k]; break;
                        }
                if (cls && after[cls]) {
                    for (k = 0; k < ntop; k++) if (top[k] == after[cls]) { at = k + 1; break; }
                } else if (cls) {
                    int last = -1, lastalloc = -1;
                    for (k = 0; k < ntop; k++) {
                        int c;
                        if (top[k]->kind != S_OSEC || top[k]->discard) continue;
                        c = osec_class(top[k]);
                        if (c == cls) last = k;
                        if (c > 0) lastalloc = k;
                    }
                    if (last < 0) last = lastalloc;
                    if (last >= 0) at = last + 1;
                }
                top = xrealloc(top, (ntop + 1) * sizeof *top);
                memmove(top + at + 1, top + at, (ntop - at) * sizeof *top);
                top[at] = st;
                ntop++;
                if (cls) after[cls] = st;
            }
            for (k = 0; k < st->nitems; k++) if (st->items[k]->kind == S_INPUT) break;
            if (k == st->nitems) { it = mkst(S_INPUT); add_st(&st->items, &st->nitems, it); }
            s->ost = st;
            take_into(st->items[k == st->nitems ? st->nitems - 1 : k], oi, i);
        }
    }
}

/* ---- evaluation and layout ---- */
static lsec *ls;
static int nls;

typedef struct { long long v; int s; } val;

static unsigned long long cdot;
static int cur_q = -1, last_q = -1, final_pass, unstable;
static char why_unstable[300];

static void moved(const char *what, const char *name)
{
    if (!unstable) snprintf(why_unstable, sizeof why_unstable, "%s %s", what, name);
    unstable = 1;
}

static val V(long long v, int s) { val r; r.v = v; r.s = s; return r; }

static unsigned long long alignup(unsigned long long v, unsigned long long a)
{
    if (a <= 1) return v;
    return (v + a - 1) / a * a;
}

static int lsec_by_name(const char *n)
{
    int i;
    for (i = 0; i < nls; i++) if (!strcmp(ls[i].name, n)) return i;
    return -1;
}

/* an input symbol's address; *sec its output section, -1 absolute, -2 in a discarded section */
static long long sym_addr(iobj *o, isym *y, int *sec)
{
    isec *s;
    if (y->shndx == SHN_ABS) { *sec = -1; return (long long)y->value; }
    if (y->shndx == SHN_UNDEF || y->shndx >= 0xff00) { *sec = -1; return 0; }
    s = &o->sec[y->shndx];
    if (s->out < 0) { *sec = -2; return 0; }
    *sec = s->out;
    return (long long)(ls[s->out].vma + s->off + y->value);
}

/* the script's own symbols live in gs as well */
static long long *g_sval;
static int *g_ssec, *g_script, *g_hidden, *g_sref;
static int g_cap;

static void gs_extra(void)
{
    if (g_cap >= ngs) return;
    g_sval = xrealloc(g_sval, capgs * sizeof *g_sval);
    g_ssec = xrealloc(g_ssec, capgs * sizeof *g_ssec);
    g_script = xrealloc(g_script, capgs * sizeof *g_script);
    g_hidden = xrealloc(g_hidden, capgs * sizeof *g_hidden);
    g_sref = xrealloc(g_sref, capgs * sizeof *g_sref);
    while (g_cap < capgs) { g_sval[g_cap] = 0; g_ssec[g_cap] = -1; g_script[g_cap] = 0; g_hidden[g_cap] = 0; g_sref[g_cap] = 0; g_cap++; }
}

static int gval(int g, val *r)
{
    gs_extra();
    if (g_script[g]) { *r = V(g_sval[g], g_ssec[g]); return 1; }
    if (gs[g].obj < 0 || gs[g].defined == 0) return 0;
    {
        int sec;
        long long a = sym_addr(&objs[gs[g].obj], &objs[gs[g].obj].sym[gs[g].sym], &sec);
        if (sec == -2) return 0;
        *r = V(a, sec);
        return 1;
    }
}

static val eval(ex *e);

static val efn(ex *e)
{
    const char *n = e->name;
    val a;
    if (!strcmp(n, "ALIGN") || !strcmp(n, "NEXT")) {
        if (e->b) { a = eval(e->a); return V((long long)alignup(a.v, eval(e->b).v), a.s); }
        return V((long long)alignup(cdot, eval(e->a).v), cur_q >= 0 ? cur_q : last_q);
    }
    if (!strcmp(n, "ABSOLUTE")) { a = eval(e->a); return V(a.v, -1); }
    if (!strcmp(n, "ADDR") || !strcmp(n, "LOADADDR") || !strcmp(n, "SIZEOF") || !strcmp(n, "ALIGNOF")) {
        int q = lsec_by_name(e->a->name);
        if (q < 0) {
            if (final_pass && strcmp(n, "SIZEOF") != 0) {
                fprintf(stderr, "%s: %s of an unknown section %s\n", prog, n, e->a->name);
                exit(1);
            }
            return V(0, -1);
        }
        if (n[0] == 'A' && n[1] == 'D') return V((long long)ls[q].vma, q);
        if (n[0] == 'L') return V((long long)ls[q].lma, -1);
        if (n[0] == 'S') return V(ls[q].keep ? (long long)ls[q].size : 0, -1);
        return V((long long)ls[q].align, -1);
    }
    if (!strcmp(n, "DEFINED")) {
        int g = gfind(e->a->name, 0);
        val r;
        return V(g >= 0 && gval(g, &r), -1);
    }
    if (!strcmp(n, "MAX") || !strcmp(n, "MIN")) {
        val b;
        a = eval(e->a);
        b = eval(e->b);
        if (n[1] == 'A') return (unsigned long long)a.v > (unsigned long long)b.v ? a : b;
        return (unsigned long long)a.v < (unsigned long long)b.v ? a : b;
    }
    if (!strcmp(n, "LOG2CEIL")) {
        unsigned long long v = eval(e->a).v, p = 1;
        int k = 0;
        while (p < v) { p <<= 1; k++; }
        return V(k, -1);
    }
    if (!strcmp(n, "CONSTANT")) {
        if (!strcmp(e->a->name, "MAXPAGESIZE")) return V((long long)maxpage, -1);
        return V(0x1000, -1);
    }
    if (!strcmp(n, "ASSERT")) {
        a = eval(e->a);
        if (final_pass && !a.v) { fprintf(stderr, "%s: %s\n", prog, e->b ? e->b->name : "assertion failed"); exit(1); }
        return a;
    }
    if (!strcmp(n, "SEGMENT_START")) return eval(e->b);
    if (!strcmp(n, "DATA_SEGMENT_ALIGN")) {
        unsigned long long m = eval(e->a).v;
        return V((long long)(alignup(cdot, m) + (cdot & (m - 1))), last_q);
    }
    if (!strcmp(n, "DATA_SEGMENT_END")) return eval(e->a);
    if (!strcmp(n, "DATA_SEGMENT_RELRO_END")) return V((long long)cdot, last_q);
    fprintf(stderr, "%s: %s: unknown function %s()\n", prog, scpath, n);
    exit(1);
    return V(0, -1);
}

static long long headers_size(void);

static val eval(ex *e)
{
    val a, b;
    unsigned long long x, y;
    switch (e->op) {
    case E_NUM: return V(e->num, -1);
    case E_DOT: return V((long long)cdot, cur_q >= 0 ? cur_q : last_q);
    case E_SYM: {
        int g;
        if (!strcmp(e->name, "SIZEOF_HEADERS") || !strcmp(e->name, "sizeof_headers")) return V(headers_size(), -1);
        g = gfind(e->name, 0);
        if (g >= 0 && gval(g, &a)) return a;
        if (final_pass) { fprintf(stderr, "%s: %s: undefined symbol `%s' referenced in an expression\n", prog, scpath, e->name); exit(1); }
        moved("undefined symbol", e->name);
        return V(0, -1);
    }
    case E_NEG: return V(-eval(e->a).v, -1);
    case E_NOT: return V(!eval(e->a).v, -1);
    case E_BNOT: return V(~eval(e->a).v, -1);
    case E_COND: return eval(e->a).v ? eval(e->b) : eval(e->c);
    case E_FN: return efn(e);
    case E_BIN:
        a = eval(e->a);
        b = eval(e->b);
        x = (unsigned long long)a.v;
        y = (unsigned long long)b.v;
        switch ((int)e->num) {
        case B_ADD: return V(a.v + b.v, a.s >= 0 ? a.s : b.s);
        case B_SUB: return V(a.v - b.v, a.s >= 0 && b.s < 0 ? a.s : -1);
        case B_MUL: return V((long long)(x * y), -1);
        case B_DIV: if (!y) { if (final_pass) die("division by zero in the script", NULL); return V(0, -1); } return V((long long)(x / y), -1);
        case B_MOD: if (!y) { if (final_pass) die("division by zero in the script", NULL); return V(0, -1); } return V((long long)(x % y), -1);
        case B_SHL: return V((long long)(x << (y & 63)), -1);
        case B_SHR: return V((long long)(x >> (y & 63)), -1);
        case B_LT: return V(x < y, -1);
        case B_GT: return V(x > y, -1);
        case B_LE: return V(x <= y, -1);
        case B_GE: return V(x >= y, -1);
        case B_EQ: return V(x == y, -1);
        case B_NE: return V(x != y, -1);
        case B_BAND: return V((long long)(x & y), -1);
        case B_XOR: return V((long long)(x ^ y), -1);
        case B_BOR: return V((long long)(x | y), -1);
        case B_LAND: return V(x && y, -1);
        case B_LOR: return V(x || y, -1);
        }
    }
    die("bad expression", NULL);
    return V(0, -1);
}

/* a PROVIDE defines its symbol only for a reference (an object's or the
   script's) nothing else defines; otherwise it is not even evaluated */
static int provide_wanted(stmt *s)
{
    int g = gfind(s->sym, 0);
    if (g < 0) return 0;
    gs_extra();
    if (!g_script[g] && gs[g].obj >= 0 && gs[g].defined != 0) return 0;
    if (!g_script[g] && gs[g].obj < 0 && !g_sref[g]) return 0;
    return 1;
}

static void setsym(stmt *s, val v)
{
    int g = gfind(s->sym, 0);
    if (s->provide && !provide_wanted(s)) return;
    if (g < 0) g = gfind(s->sym, 1);
    gs_extra();
    if (!g_script[g] || g_sval[g] != v.v || g_ssec[g] != v.s) moved("symbol", s->sym);
    g_script[g] = 1;
    g_sval[g] = v.v;
    g_ssec[g] = v.s;
    g_hidden[g] = s->hidden;
}

static long long combine(int aop, long long old, long long v)
{
    switch (aop) {
    case '+': return old + v;
    case '-': return old - v;
    case '*': return old * v;
    case '/': return v ? old / v : 0;
    case '&': return old & v;
    case '|': return old | v;
    case '<': return old << v;
    case '>': return (long long)((unsigned long long)old >> v);
    }
    return v;
}

static void do_assign(stmt *s)
{
    val v;
    if (s->provide && !provide_wanted(s)) return;
    v = eval(s->e);
    if (!strcmp(s->sym, ".")) {
        unsigned long long nv = (unsigned long long)combine(s->aop, (long long)cdot, v.v);
        if (cur_q >= 0 && nv < cdot && final_pass) {
            fprintf(stderr, "%s: %s: the location counter moves backwards in %s\n", prog, scpath, ls[cur_q].name);
            exit(1);
        }
        cdot = nv;
        return;
    }
    if (s->aop != '=') {
        val old;
        int g = gfind(s->sym, 0);
        if (g < 0 || !gval(g, &old)) old = V(0, -1);
        v = V(combine(s->aop, old.v, v.v), old.s);
    }
    setsym(s, v);
}

static void layout(void)
{
    int i, k, j;
    long long lmaoff = 0;
    cdot = 0;
    cur_q = -1;
    last_q = -1;
    unstable = 0;
    for (i = 0; i < ntop; i++) {
        stmt *s = top[i];
        lsec *q;
        unsigned long long start, saved = cdot, ov, ol, osz;
        if (s->kind == S_ASSIGN) { do_assign(s); continue; }
        if (s->kind == S_ASSERT) {
            if (!eval(s->e).v && final_pass) { fprintf(stderr, "%s: %s\n", prog, s->msg); exit(1); }
            continue;
        }
        if (s->kind != S_OSEC || s->discard) continue;
        q = &ls[s->q];
        ov = q->vma; ol = q->lma; osz = q->size;
        if (!q->keep) { q->vma = cdot; q->lma = cdot + lmaoff; q->size = 0; continue; }
        if (s->addr) start = (unsigned long long)eval(s->addr).v;
        else start = q->alloc ? cdot : 0;
        if (s->align) start = alignup(start, eval(s->align).v);
        if (!s->addr) start = alignup(start, q->align);
        q->vma = start;
        if (s->at) q->lma = (unsigned long long)eval(s->at).v;
        else if (s->addr || !q->alloc) q->lma = start;
        else q->lma = start + lmaoff;
        if (q->alloc) lmaoff = (long long)(q->lma - q->vma);
        cur_q = s->q;
        cdot = start;
        for (k = 0; k < s->nitems; k++) {
            stmt *it = s->items[k];
            switch (it->kind) {
            case S_ASSIGN: do_assign(it); break;
            case S_ASSERT:
                if (!eval(it->e).v && final_pass) { fprintf(stderr, "%s: %s\n", prog, it->msg); exit(1); }
                break;
            case S_INPUT:
                for (j = 0; j < it->nin; j++) {
                    isec *x = &objs[it->in_obj[j]].sec[it->in_sec[j]];
                    unsigned long long al = x->align ? x->align : 1;
                    if (s->subalign) al = eval(s->subalign).v;
                    cdot = alignup(cdot, al);
                    x->off = cdot - start;
                    cdot += x->size;
                }
                break;
            case S_DATA:
                it->dataoff = cdot - start;
                it->dataval = eval(it->e).v;
                cdot += it->width;
                break;
            }
        }
        q->size = cdot - start;
        cur_q = -1;
        if (q->alloc) last_q = s->q;
        else cdot = saved;
        if (q->vma != ov || q->lma != ol || q->size != osz) moved("section", q->name);
    }
}

/* ---- the output file ---- */
typedef struct { unsigned type, flags; unsigned long long vaddr, paddr, off, filesz, memsz, align; int first, last; } seg_t;
static seg_t *segs;
static int nsegs;

static int W(void) { return outcls == 32 ? 4 : 8; }
static int EHS(void) { return outcls == 32 ? 52 : 64; }
static int PHS(void) { return outcls == 32 ? 32 : 56; }
static int SHS(void) { return outcls == 32 ? 40 : 64; }
static int SYS(void) { return outcls == 32 ? 16 : 24; }

static long long headers_size(void)
{
    return EHS() + (long long)PHS() * (nphs ? nphs : 4);
}

static void put_sym(unsigned char *e, unsigned name, unsigned long long value, unsigned long long size,
                    int info, int other, unsigned shndx)
{
    memset(e, 0, SYS());
    wr(e, name, 4);
    if (outcls == 64) { e[4] = (unsigned char)info; e[5] = (unsigned char)other; wr(e + 6, shndx, 2); wr(e + 8, value, 8); wr(e + 16, size, 8); }
    else { wr(e + 4, value, 4); wr(e + 8, size, 4); e[12] = (unsigned char)info; e[13] = (unsigned char)other; wr(e + 14, shndx, 2); }
}

static void put_shdr(unsigned char *h, unsigned name, unsigned type, unsigned long long flags, unsigned long long addr,
                     unsigned long long off, unsigned long long size, unsigned link, unsigned info,
                     unsigned long long align, unsigned long long entsize)
{
    memset(h, 0, SHS());
    wr(h, name, 4);
    wr(h + 4, type, 4);
    if (outcls == 64) {
        wr(h + 8, flags, 8); wr(h + 16, addr, 8); wr(h + 24, off, 8); wr(h + 32, size, 8);
        wr(h + 40, link, 4); wr(h + 44, info, 4); wr(h + 48, align, 8); wr(h + 56, entsize, 8);
    } else {
        wr(h + 8, flags, 4); wr(h + 12, addr, 4); wr(h + 16, off, 4); wr(h + 20, size, 4);
        wr(h + 24, link, 4); wr(h + 28, info, 4); wr(h + 32, align, 4); wr(h + 36, entsize, 4);
    }
}

static void put_phdr(unsigned char *h, seg_t *g)
{
    memset(h, 0, PHS());
    wr(h, g->type, 4);
    if (outcls == 64) {
        wr(h + 4, g->flags, 4); wr(h + 8, g->off, 8); wr(h + 16, g->vaddr, 8); wr(h + 24, g->paddr, 8);
        wr(h + 32, g->filesz, 8); wr(h + 40, g->memsz, 8); wr(h + 48, g->align, 8);
    } else {
        wr(h + 4, g->off, 4); wr(h + 8, g->vaddr, 4); wr(h + 12, g->paddr, 4); wr(h + 16, g->filesz, 4);
        wr(h + 20, g->memsz, 4); wr(h + 24, g->flags, 4); wr(h + 28, g->align, 4);
    }
}

typedef struct { unsigned long long off; unsigned type, sym; long long add; } irel;

static int rel32_width(unsigned t)
{
    switch (t) { case 1: case 2: case 9: case 10: return 4; case 20: case 21: return 2; case 22: case 23: return 1; }
    return 0;
}

/* where _GLOBAL_OFFSET_TABLE_ is: the GOTOFF and GOTPC base */
static unsigned long long got_vma(iobj *o)
{
    int g = gfind("_GLOBAL_OFFSET_TABLE_", 0);
    val gv;
    if (g >= 0 && gval(g, &gv)) return (unsigned long long)gv.v;
    fprintf(stderr, "%s: %s: a GOT-relative relocation, but no _GLOBAL_OFFSET_TABLE_\n", prog, o->path);
    exit(1);
}

static long rel_count(iobj *o, isec *r)
{
    if (o->cls == 64) return (long)(r->size / 24);
    return (long)(r->size / (r->type == SHT_RELA ? 12 : 8));
}

static long long sext(unsigned long long v, int w)
{
    if (w == 8) return (long long)v;
    if (v & (1ULL << (w * 8 - 1))) v |= ~0ULL << (w * 8);
    return (long long)v;
}

static void get_rel(iobj *o, isec *r, long k, irel *e)
{
    if (o->cls == 64) {
        const unsigned char *p = r->data + 24 * k;
        unsigned long long info = rd(p + 8, 8);
        e->off = rd(p, 8);
        e->sym = (unsigned)(info >> 32);
        e->type = (unsigned)info;
        e->add = (long long)rd(p + 16, 8);
    } else {
        int es = r->type == SHT_RELA ? 12 : 8;
        const unsigned char *p = r->data + (long)es * k;
        unsigned info = (unsigned)rd(p + 4, 4);
        e->off = rd(p, 4);
        e->sym = info >> 8;
        e->type = info & 255;
        if (r->type == SHT_RELA) e->add = sext(rd(p + 8, 4), 4);
        else {
            isec *t = &o->sec[r->info];
            int w = rel32_width(e->type);
            if (!w) { fprintf(stderr, "%s: %s: i386 relocation type %u is not supported\n", prog, o->path, e->type); exit(1); }
            e->add = sext(rd(t->data + e->off, w), w);
        }
    }
}

static void add_out_rel(lsec *q, unsigned long long off, unsigned type, unsigned sym, long long add)
{
    int es = outcls == 64 ? 24 : 8;
    unsigned char *e;
    if ((q->nrel + 1) * es > q->caprel) { q->caprel = (q->nrel + 1) * es * 2 + 256; q->rel = xrealloc(q->rel, q->caprel); }
    e = q->rel + q->nrel * es;
    if (outcls == 64) { wr(e, off, 8); wr(e + 8, ((unsigned long long)sym << 32) | type, 8); wr(e + 16, (unsigned long long)add, 8); }
    else { wr(e, off, 4); wr(e + 4, ((unsigned long long)sym << 8) | type, 4); }
    q->nrel++;
}

static void reloc_err(iobj *o, const char *what, const char *name)
{
    fprintf(stderr, "%s: %s: %s `%s'\n", prog, o->path, what, name);
    exit(1);
}

static void apply_relocs(void)
{
    int oi, i;
    long k;
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsec; i++) {
            isec *r = &o->sec[i], *t;
            lsec *q;
            if ((r->type != SHT_RELA && r->type != SHT_REL) || r->info >= (unsigned)o->nsec) continue;
            t = &o->sec[r->info];
            if (t->out < 0) continue;
            q = &ls[t->out];
            if (!q->data) continue;
            for (k = 0; k < rel_count(o, r); k++) {
                irel e;
                isym *y;
                unsigned long long S = 0, P, Z = 0, v;
                long long A;
                unsigned osym = 0;
                long long oadd;
                unsigned char *p;
                int w = 0, chk = 0;   /* chk: 1 unsigned, 2 signed, 3 either */
                get_rel(o, r, k, &e);
                P = q->vma + t->off + e.off;
                A = e.add;
                oadd = A;
                p = q->data + t->off + e.off;
                y = e.sym ? &o->sym[e.sym] : NULL;
                if (y && (y->info >> 4) == STB_LOCAL) {
                    if (y->shndx == SHN_ABS) S = y->value;
                    else if (y->shndx != SHN_UNDEF && y->shndx < (unsigned)o->nsec) {
                        isec *ts = &o->sec[y->shndx];
                        if (ts->out < 0) {
                            if (q->flags & 2) {
                                fprintf(stderr, "%s: %s: a relocation in %s against %s, which is discarded\n", prog, o->path, t->name, ts->name);
                                exit(1);
                            }
                            S = 0;
                        } else {
                            S = ls[ts->out].vma + ts->off + y->value;
                            if ((y->info & 15) == STT_SECTION) { osym = ls[ts->out].symidx; oadd = A + (long long)ts->off; }
                            else osym = y->out > 0 ? (unsigned)y->out : (unsigned)ls[ts->out].symidx;
                        }
                    }
                    Z = y->size;
                } else if (y) {
                    int g = gfind(y->name, 0);
                    val gv;
                    if (g >= 0 && gval(g, &gv)) {
                        S = (unsigned long long)gv.v;
                        osym = gs[g].out > 0 ? (unsigned)gs[g].out : 0;
                        if (gs[g].obj >= 0) Z = objs[gs[g].obj].sym[gs[g].sym].size;
                    } else if (g >= 0 && gs[g].obj >= 0 && gs[g].defined != 0) {
                        reloc_err(o, "a reference to a symbol in a discarded section:", y->name);
                    } else if ((y->info >> 4) == STB_WEAK || (g >= 0 && gs[g].obj >= 0 &&
                               (objs[gs[g].obj].sym[gs[g].sym].info >> 4) == STB_WEAK)) {
                        S = 0;
                        osym = g >= 0 && gs[g].out > 0 ? (unsigned)gs[g].out : 0;
                    } else if (q->flags & 2) {
                        reloc_err(o, "undefined reference to", y->name);
                    }
                }
                if (o->cls == 64) {
                    switch (e.type) {
                    case 0: continue;
                    case 1: v = S + A; w = 8; break;                        /* 64 */
                    case 2: case 4: v = S + A - P; w = 4; chk = 2; break;   /* PC32, PLT32 */
                    case 10: v = S + A; w = 4; chk = 1; break;              /* 32 */
                    case 11: v = S + A; w = 4; chk = 2; break;              /* 32S */
                    case 12: v = S + A; w = 2; chk = 3; break;              /* 16 */
                    case 13: v = S + A - P; w = 2; chk = 2; break;          /* PC16 */
                    case 14: v = S + A; w = 1; chk = 3; break;              /* 8 */
                    case 15: v = S + A - P; w = 1; chk = 2; break;          /* PC8 */
                    case 24: v = S + A - P; w = 8; break;                   /* PC64 */
                    case 32: v = Z + A; w = 4; chk = 1; break;              /* SIZE32 */
                    case 33: v = Z + A; w = 8; break;                       /* SIZE64 */
                    case 41: case 42:                                       /* GOTPCRELX: mov to lea */
                        if (e.off >= 2 && p[-2] == 0x8b) { p[-2] = 0x8d; v = S + A - P; w = 4; chk = 2; e.type = 2; break; }
                        /* fall through */
                    default:
                        fprintf(stderr, "%s: %s: x86-64 relocation type %u in %s is not supported\n", prog, o->path, e.type, t->name);
                        exit(1);
                    }
                } else {
                    switch (e.type) {
                    case 0: continue;
                    case 1: v = S + A; w = 4; break;
                    case 2: v = S + A - P; w = 4; break;
                    case 9: v = S + A - got_vma(o); w = 4; break;           /* GOTOFF */
                    case 10: v = got_vma(o) + A - P; w = 4; break;          /* GOTPC */
                    case 20: v = S + A; w = 2; chk = 3; break;
                    case 21: v = S + A - P; w = 2; chk = 3; break;
                    case 22: v = S + A; w = 1; chk = 3; break;
                    case 23: v = S + A - P; w = 1; chk = 3; break;
                    default:
                        fprintf(stderr, "%s: %s: i386 relocation type %u in %s is not supported\n", prog, o->path, e.type, t->name);
                        exit(1);
                    }
                }
                if (chk && w < 8) {
                    long long sv = (long long)v;
                    unsigned long long lim = 1ULL << (w * 8);
                    int ok_u = v < lim, ok_s = sv >= -(long long)(lim / 2) && sv < (long long)(lim / 2);
                    if (o->cls == 32 && w == 4) ok_u = 1;
                    if ((chk == 1 && !ok_u) || (chk == 2 && !ok_s) || (chk == 3 && !ok_u && !ok_s)) {
                        fprintf(stderr, "%s: %s: relocation type %u against `%s' in %s overflows (0x%llx)\n",
                                prog, o->path, e.type, y ? y->name : "", t->name, v);
                        exit(1);
                    }
                }
                wr(p, v, w);
                if (emit_relocs) add_out_rel(q, P, e.type, osym, oadd);
            }
        }
    }
}

/* a 160-bit hash of the output, for --build-id (not SHA-1; a unique id is what it is for) */
static void hash160(const unsigned char *b, long n, unsigned char *out)
{
    unsigned long long h[3] = { 0xcbf29ce484222325ULL, 0x84222325cbf29ce4ULL, 0x9e3779b97f4a7c15ULL };
    long i;
    int k;
    for (i = 0; i < n; i++)
        for (k = 0; k < 3; k++) { h[k] ^= b[i] + k; h[k] *= 0x100000001b3ULL + 2 * k; }
    for (k = 0; k < 20; k++) out[k] = (unsigned char)(h[k % 3] >> (8 * (k / 3)));
}

static int synth = -1;    /* the linker's own object: COMMON, .note.gnu.build-id, the dynamic sections */

static unsigned long elf_hash(const char *s)
{
    unsigned long h = 0, g;
    while (*s) {
        h = (h << 4) + (unsigned char)*s++;
        g = h & 0xf0000000UL;
        if (g) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

static void synth_sec(iobj *o, int i, const char *name, unsigned type, unsigned long long size, unsigned long long align, unsigned long long entsize)
{
    isec *s = &o->sec[i];
    s->name = (char *)name;
    s->type = type;
    s->flags = 2;
    s->size = size;
    s->align = align;
    s->entsize = entsize;
    s->data = xmalloc((long)size);
    memset((unsigned char *)s->data, 0, (long)size);
}

/* which globals the shared object exports: those the version script's
   global: names (all defined ones without one), default visibility */
static void make_dyn(iobj *o)
{
    int g, k, ndt;
    unsigned long n;
    ndyn = 0;
    dyn_g = xmalloc((ngs + 1) * sizeof *dyn_g);
    for (g = 0; g < ngs; g++) {
        isym *y;
        int hit = nvglob == 0;
        if (gs[g].obj < 0 || gs[g].defined == 0 || gs[g].obj == synth) continue;
        y = &objs[gs[g].obj].sym[gs[g].sym];
        if (y->other & 3) continue;
        for (k = 0; k < nvglob && !hit; k++) if (glob1(vglob[k], gs[g].name)) hit = 1;
        if (hit) dyn_g[ndyn++] = g;
    }
    n = 1 + (soname ? strlen(soname) + 1 : 0) + (vername ? strlen(vername) + 1 : 0);
    for (k = 0; k < ndyn; k++) n += strlen(gs[dyn_g[k]].name) + 1;
    dynstr_size = n;
    hash_nbucket = ndyn < 3 ? 1 : ndyn < 17 ? 3 : ndyn < 37 ? 17 : 37;
    ndt = 6 + (soname ? 1 : 0) + (vername ? 3 : 0);
    synth_sec(o, 3, ".hash", 5, 4 * (2 + hash_nbucket + ndyn + 1), 8, 4);
    synth_sec(o, 4, ".dynsym", 11, (unsigned long long)SYS() * (ndyn + 1), 8, SYS());
    synth_sec(o, 5, ".dynstr", SHT_STRTAB, n, 1, 0);
    synth_sec(o, 6, ".dynamic", 6, (unsigned long long)2 * W() * ndt, 8, 2 * W());
    o->sec[6].flags = 3;
    if (vername) {
        synth_sec(o, 7, ".gnu.version", 0x6fffffff, 2 * (ndyn + 1), 2, 2);
        synth_sec(o, 8, ".gnu.version_d", 0x6ffffffd, 56, 8, 0);
    }
}

static unsigned long long synth_addr(int i)
{
    isec *s = &objs[synth].sec[i];
    return s->out >= 0 ? ls[s->out].vma + s->off : 0;
}

/* the dynamic sections' contents, once addresses and indices are known */
static void fill_dyn(void)
{
    iobj *o = &objs[synth];
    unsigned char *hs = (unsigned char *)o->sec[3].data, *ds = (unsigned char *)o->sec[4].data;
    char *str = (char *)o->sec[5].data;
    unsigned char *dy = (unsigned char *)o->sec[6].data, *vs = (unsigned char *)o->sec[7].data, *vd = (unsigned char *)o->sec[8].data;
    unsigned long n = 1, so = 0, vo = 0;
    unsigned *chain = xmalloc((ndyn + 1) * sizeof *chain), *bucket = xmalloc(hash_nbucket * sizeof *bucket);
    int k, w = W();
    long d = 0;
    memset(chain, 0, (ndyn + 1) * sizeof *chain);
    memset(bucket, 0, hash_nbucket * sizeof *bucket);
    str[0] = 0;
    if (soname) { so = n; strcpy(str + n, soname); n += strlen(soname) + 1; }
    if (vername) { vo = n; strcpy(str + n, vername); n += strlen(vername) + 1; }
    for (k = 0; k < ndyn; k++) {
        int g = dyn_g[k];
        isym *y = &objs[gs[g].obj].sym[gs[g].sym];
        int sec;
        long long a = sym_addr(&objs[gs[g].obj], y, &sec);
        unsigned long h = elf_hash(gs[g].name) % hash_nbucket;
        put_sym(ds + (long)SYS() * (k + 1), (unsigned)n, (unsigned long long)a, y->size, y->info, y->other,
                sec >= 0 ? (unsigned)ls[sec].index : SHN_ABS);
        strcpy(str + n, gs[g].name);
        n += strlen(gs[g].name) + 1;
        chain[k + 1] = bucket[h];
        bucket[h] = k + 1;
        if (vs) wr(vs + 2 * (k + 1), 2, 2);
    }
    wr(hs, hash_nbucket, 4);
    wr(hs + 4, ndyn + 1, 4);
    for (k = 0; k < (int)hash_nbucket; k++) wr(hs + 8 + 4 * k, bucket[k], 4);
    for (k = 0; k <= ndyn; k++) wr(hs + 8 + 4 * (hash_nbucket + k), chain[k], 4);
#define DT(tag, v) do { wr(dy + d, (tag), w); wr(dy + d + w, (v), w); d += 2 * w; } while (0)
    DT(4, synth_addr(3));
    DT(5, synth_addr(5));
    DT(6, synth_addr(4));
    DT(10, dynstr_size);
    DT(11, SYS());
    if (soname) DT(14, so);
    if (vername) {
        DT(0x6ffffff0, synth_addr(7));
        DT(0x6ffffffc, synth_addr(8));
        DT(0x6ffffffd, 2);
    }
    DT(0, 0);
    if (vd) {
        /* the base version (the soname) and the script's */
        wr(vd, 1, 2); wr(vd + 2, 1, 2); wr(vd + 4, 1, 2); wr(vd + 6, 1, 2);
        wr(vd + 8, elf_hash(soname ? soname : ""), 4); wr(vd + 12, 20, 4); wr(vd + 16, 28, 4);
        wr(vd + 20, so, 4); wr(vd + 24, 0, 4);
        wr(vd + 28, 1, 2); wr(vd + 30, 0, 2); wr(vd + 32, 2, 2); wr(vd + 34, 1, 2);
        wr(vd + 36, elf_hash(vername), 4); wr(vd + 40, 20, 4); wr(vd + 44, 0, 4);
        wr(vd + 48, vo, 4); wr(vd + 52, 0, 4);
    }
}

static void make_synth(void)
{
    iobj *o;
    int g, n = 0;
    unsigned long long off = 0, al = 1;
    if (nobjs == capobjs) { capobjs = capobjs * 2 + 16; objs = xrealloc(objs, capobjs * sizeof *objs); }
    synth = nobjs++;
    o = &objs[synth];
    memset(o, 0, sizeof *o);
    o->path = "(linker)";
    o->cls = outcls;
    o->nsec = 10;
    o->sec = xmalloc(10 * sizeof *o->sec);
    memset(o->sec, 0, 10 * sizeof *o->sec);
    for (g = 3; g < 10; g++) o->sec[g].name = "";
    o->sec[0].type = SHT_NULL;
    o->sec[0].name = "";
    o->sec[1].name = "COMMON";
    o->sec[1].type = SHT_NOBITS;
    o->sec[1].flags = 3;
    o->sec[2].name = build_id ? ".note.gnu.build-id" : "";
    o->sec[2].type = build_id ? 7 : SHT_NULL;
    o->sec[2].flags = 2;
    o->sec[2].align = 4;
    if (build_id) {
        unsigned char *d = xmalloc(36);
        memset(d, 0, 36);
        wr(d, 4, 4); wr(d + 4, 20, 4); wr(d + 8, 3, 4);
        memcpy(d + 12, "GNU", 4);
        o->sec[2].data = d;
        o->sec[2].size = 36;
    }
    for (g = 0; g < ngs; g++) if (gs[g].defined == 3) n++;
    o->nsym = n + 1;
    o->sym = xmalloc((n + 2) * sizeof *o->sym);
    memset(o->sym, 0, (n + 2) * sizeof *o->sym);
    n = 1;
    for (g = 0; g < ngs; g++) {
        isym *y;
        unsigned long long a;
        if (gs[g].defined != 3) continue;
        a = gs[g].calign ? gs[g].calign : 1;
        off = alignup(off, a);
        if (a > al) al = a;
        y = &o->sym[n];
        y->name = gs[g].name;
        y->info = (STB_GLOBAL << 4) | 1;
        y->shndx = 1;
        y->value = off;
        y->size = gs[g].csize;
        y->out = -1;
        off += gs[g].csize;
        gs[g].obj = synth;
        gs[g].sym = n;
        gs[g].defined = 2;
        n++;
    }
    o->sec[1].size = off;
    o->sec[1].align = al;
    /* _GLOBAL_OFFSET_TABLE_ referenced and nobody's: a .got.plt of its
       three reserved words, the symbol at its start, as GNU ld makes it
       (i386 PIC code: Linux's 32-bit vDSO, R_386_GOTPC and GOTOFF against
       it). The first word is _DYNAMIC's address in a shared object.
       feature-nodisx-linux-recipe */
    g = gfind("_GLOBAL_OFFSET_TABLE_", 0);
    if (g >= 0 && gs[g].defined == 0) {
        isym *y = &o->sym[o->nsym];
        synth_sec(o, 9, ".got.plt", 1, (unsigned long long)3 * W(), W(), W());
        o->sec[9].flags = 3;
        y->name = gs[g].name;
        y->info = (STB_GLOBAL << 4) | 1;
        y->other = 2;               /* hidden: not exported */
        y->shndx = 9;
        y->value = 0;
        y->out = -1;
        gs[g].obj = synth;
        gs[g].sym = o->nsym;
        gs[g].defined = 2;
        o->nsym++;
    }
    if (shared) make_dyn(o);
    for (g = 0; g < 10; g++) o->sec[g].out = -1;
}

/* the symbols the script's expressions name */
static void mark_refs(ex *e)
{
    int g;
    if (!e) return;
    if (e->op == E_SYM) {
        g = gfind(e->name, 1);
        gs_extra();
        g_sref[g] = 1;
    }
    if (e->op == E_FN && (!strcmp(e->name, "ADDR") || !strcmp(e->name, "LOADADDR") || !strcmp(e->name, "SIZEOF") ||
                          !strcmp(e->name, "ALIGNOF") || !strcmp(e->name, "DEFINED") || !strcmp(e->name, "CONSTANT") ||
                          !strcmp(e->name, "ASSERT") || !strcmp(e->name, "SEGMENT_START"))) {
        if (!strcmp(e->name, "ASSERT")) mark_refs(e->a);
        if (!strcmp(e->name, "SEGMENT_START")) mark_refs(e->b);
        return;
    }
    mark_refs(e->a);
    mark_refs(e->b);
    mark_refs(e->c);
}

static void mark_stmt_refs(stmt *s)
{
    int k;
    mark_refs(s->e);
    mark_refs(s->addr);
    mark_refs(s->at);
    mark_refs(s->align);
    mark_refs(s->subalign);
    mark_refs(s->fill);
    for (k = 0; k < s->nitems; k++) mark_stmt_refs(s->items[k]);
}

/* The padding of an output section, gap by gap, as GNU ld fills it: the
   `= FILL` pattern, or in a code section x86 NOPs (nop_fill), or zeros. */
static void fill_one(lsec *q, unsigned long long a, unsigned long long b, int hasfill, unsigned long long fv)
{
    unsigned long long m;
    if (b <= a) return;
    if (hasfill) {
        int fw = fv > 0xffffff ? 4 : fv > 0xffff ? 3 : fv > 0xff ? 2 : 1;
        for (m = a; m < b; m++) q->data[m] = (unsigned char)(fv >> (8 * (fw - 1 - (int)((m - a) % fw))));
    } else if (q->flags & 4)
        nop_fill(q->data + a, b - a, outcls);
}

static void fill_gaps(lsec *q)
{
    stmt *s = q->st;
    unsigned long long at = 0, fv = 0;
    int k, j, hasfill = s->fill != NULL;
    if (hasfill) fv = (unsigned long long)eval(s->fill).v;
    for (k = 0; k < s->nitems; k++) {
        stmt *it = s->items[k];
        if (it->kind == S_DATA) { fill_one(q, at, it->dataoff, hasfill, fv); at = it->dataoff + it->width; }
        if (it->kind != S_INPUT) continue;
        for (j = 0; j < it->nin; j++) {
            isec *x = &objs[it->in_obj[j]].sec[it->in_sec[j]];
            fill_one(q, at, x->off, hasfill, fv);
            if (x->off + x->size > at) at = x->off + x->size;
        }
    }
    fill_one(q, at, q->size, hasfill, fv);
}

static int link_script(const char *outpath)
{
    int i, k, j, oi, pass;
    unsigned char *syms = NULL;
    long nsy = 0, capsy = 0;
    int nlocal = 0, shnum, symtabndx, strtabndx, shstrndx, nrelsec = 0;
    long bid_off = -1;
    unsigned long long entry = 0;
    FILE *f;

    for (oi = 0; oi < nobjs; oi++) {
        if (!outcls) outcls = objs[oi].cls;
        if (objs[oi].cls != outcls) die("32-bit and 64-bit objects in one link", objs[oi].path);
    }
    if (!outcls) outcls = 64;
    for (i = 0; i < ntop; i++) mark_stmt_refs(top[i]);
    make_synth();
    /* COMDAT groups: the first of a signature stays */
    {
        char **seen = NULL;
        int nseen = 0;
        for (oi = 0; oi < nobjs; oi++) {
            iobj *o = &objs[oi];
            for (i = 1; i < o->nsec; i++) {
                isec *s = &o->sec[i];
                const char *sig;
                int dup = 0, m;
                if (s->type != SHT_GROUP) continue;
                sig = o->sym[s->info].name;
                if (!(rd(s->data, 4) & GRP_COMDAT)) continue;
                for (m = 0; m < nseen; m++) if (!strcmp(seen[m], sig)) dup = 1;
                if (!dup) { seen = xrealloc(seen, (nseen + 1) * sizeof *seen); seen[nseen++] = (char *)sig; continue; }
                {
                    unsigned long long w;
                    for (w = 4; w < s->size; w += 4) o->sec[rd(s->data + w, 4)].out = -2;
                }
            }
        }
    }
    /* input sections to the statements, in script order; then the orphans */
    for (i = 0; i < ntop; i++) {
        if (top[i]->kind != S_OSEC) continue;
        for (k = 0; k < top[i]->nitems; k++)
            if (top[i]->items[k]->kind == S_INPUT) match_input(top[i], top[i]->items[k]);
    }
    place_orphans();
    /* the output sections */
    for (i = 0; i < ntop; i++) {
        stmt *s = top[i];
        lsec *q;
        int any = 0, same = 1, nob = 1, data = 0;
        unsigned type0 = 0;
        if (s->kind != S_OSEC || s->discard) continue;
        ls = xrealloc(ls, (nls + 1) * sizeof *ls);
        q = &ls[nls];
        memset(q, 0, sizeof *q);
        q->name = s->name;
        q->st = s;
        q->align = 1;
        s->q = nls;
        for (k = 0; k < s->nitems; k++) {
            stmt *it = s->items[k];
            if (it->kind == S_ASSIGN || it->kind == S_DATA) q->keep = 1;
            if (it->kind == S_DATA) data = 1;
            if (it->kind != S_INPUT) continue;
            for (j = 0; j < it->nin; j++) {
                isec *x = &objs[it->in_obj[j]].sec[it->in_sec[j]];
                x->out = nls;
                if (!any) { type0 = x->type; q->entsize = x->entsize; }
                else if (x->type != type0) same = 0;
                if (x->entsize != q->entsize) q->entsize = 0;
                any = 1;
                if (x->type != SHT_NOBITS) nob = 0;
                q->flags |= x->flags & (1 | 2 | 4 | 0x400);
                if (x->align > q->align) q->align = x->align;
                if (x->size) q->keep = 1;
            }
        }
        if (!any) q->flags = s->info ? 0 : 3;
        if (s->info) q->flags &= ~2ULL;
        q->type = !any ? (data ? SHT_PROGBITS : SHT_PROGBITS) : same ? type0 : nob ? SHT_NOBITS : SHT_PROGBITS;
        if (data && q->type == SHT_NOBITS) q->type = SHT_PROGBITS;
        if (s->noload) q->type = SHT_NOBITS;
        q->alloc = (q->flags & 2) != 0;
        nls++;
    }
    /* sections whose statement discards them */
    for (oi = 0; oi < nobjs; oi++)
        for (i = 1; i < objs[oi].nsec; i++) {
            isec *s = &objs[oi].sec[i];
            if (s->ost && ((stmt *)s->ost)->discard) s->out = -3;
            else if (!s->ost && s->out == -2) s->out = -3;
        }
    /* lay out until it settles */
    for (pass = 0; ; pass++) {
        layout();
        if (!unstable && pass > 0) break;
        if (pass > 30) die("the layout does not settle; still changing:", why_unstable);
    }
    final_pass = 1;
    layout();

    /* section header indices */
    shnum = 1;
    for (i = 0; i < nls; i++) if (ls[i].keep) ls[i].index = shnum++;
    if (shared) fill_dyn();
    if (objs[synth].sec[9].data && shared)
        wr((unsigned char *)objs[synth].sec[9].data, synth_addr(6), W());

    /* section data */
    for (i = 0; i < nls; i++) {
        lsec *q = &ls[i];
        stmt *s = q->st;
        if (!q->keep || q->type == SHT_NOBITS) continue;
        q->data = xmalloc((long)q->size);
        memset(q->data, 0, (long)q->size);
        for (k = 0; k < s->nitems; k++) {
            stmt *it = s->items[k];
            if (it->kind == S_DATA) wr(q->data + it->dataoff, (unsigned long long)it->dataval, it->width);
            if (it->kind != S_INPUT) continue;
            for (j = 0; j < it->nin; j++) {
                isec *x = &objs[it->in_obj[j]].sec[it->in_sec[j]];
                if (x->type == SHT_NOBITS) memset(q->data + x->off, 0, (long)x->size);
                else if (x->size) memcpy(q->data + x->off, x->data, (long)x->size);
            }
        }
        fill_gaps(q);
    }
    /* the symbol table: null, sections, locals, hidden script symbols, then globals */
    addstr(&strtab, &nstr, &capstr, "");
#define PUTS(nm_, val_, size_, info_, other_, shndx_) do { \
        if ((nsy + 1) * SYS() > capsy) { capsy = (nsy + 1) * SYS() * 2 + 4096; syms = xrealloc(syms, capsy); } \
        put_sym(syms + nsy * SYS(), (nm_), (val_), (size_), (info_), (other_), (shndx_)); nsy++; } while (0)
    PUTS(0, 0, 0, 0, 0, 0);
    for (i = 0; i < nls; i++) {
        if (!ls[i].keep) continue;
        ls[i].symidx = (int)nsy;
        PUTS(0, ls[i].vma, 0, STT_SECTION, 0, ls[i].index);
    }
    for (oi = 0; oi < nobjs; oi++) {
        iobj *o = &objs[oi];
        for (i = 1; i < o->nsym; i++) {
            isym *y = &o->sym[i];
            int sec;
            long long a;
            if ((y->info >> 4) != STB_LOCAL || (y->info & 15) == STT_SECTION) continue;
            if ((y->info & 15) == STT_FILE) { y->out = (int)nsy; PUTS(addstr(&strtab, &nstr, &capstr, y->name), 0, 0, y->info, 0, SHN_ABS); continue; }
            a = sym_addr(o, y, &sec);
            if (sec == -2) continue;
            if (y->shndx == SHN_UNDEF) continue;
            y->out = (int)nsy;
            PUTS(addstr(&strtab, &nstr, &capstr, y->name), (unsigned long long)a, y->size, y->info, y->other,
                 sec >= 0 ? (unsigned)ls[sec].index : SHN_ABS);
        }
    }
    gs_extra();
    for (i = 0; i < ngs; i++) gs[i].out = -1;
    for (k = 0; k < 2; k++) {
        if (k == 1) nlocal = (int)nsy;
        for (i = 0; i < ngs; i++) {
            gsym *g = &gs[i];
            unsigned shndx = SHN_ABS;
            unsigned long long v = 0, sz = 0;
            int info = STB_GLOBAL << 4, other = 0;
            if (g_script[i]) {
                if ((k == 0) != (g_hidden[i] != 0)) continue;
                v = (unsigned long long)g_sval[i];
                if (g_ssec[i] >= 0) {
                    int s2 = g_ssec[i];
                    while (s2 > 0 && !ls[s2].keep) s2--;
                    if (ls[s2].keep) shndx = ls[s2].index;
                }
                if (k == 0) info = STB_LOCAL << 4;
                if (g->obj >= 0 && g->defined) { isym *y = &objs[g->obj].sym[g->sym]; info = (info & 0xf0) | (y->info & 15); }
            } else {
                isym *y;
                int sec;
                long long a;
                if (k == 0) continue;
                if (g->obj < 0) continue;
                y = &objs[g->obj].sym[g->sym];
                if (g->defined == 0) {
                    int strong = 0;
                    for (oi = 0; oi < nobjs && !strong; oi++)
                        for (j = 1; j < objs[oi].nsym; j++)
                            if ((objs[oi].sym[j].info >> 4) == STB_GLOBAL && objs[oi].sym[j].shndx == SHN_UNDEF &&
                                !strcmp(objs[oi].sym[j].name, g->name)) { strong = 1; break; }
                    if (strong) continue;
                    info = (STB_WEAK << 4) | (y->info & 15);
                    shndx = SHN_UNDEF;
                } else {
                    a = sym_addr(&objs[g->obj], y, &sec);
                    if (sec == -2) continue;
                    v = (unsigned long long)a;
                    sz = y->size;
                    info = y->info;
                    other = y->other;
                    shndx = sec >= 0 ? (unsigned)ls[sec].index : SHN_ABS;
                }
            }
            g->out = (int)nsy;
            PUTS(addstr(&strtab, &nstr, &capstr, g->name), v, sz, info, other, shndx);
        }
    }
    for (oi = 0; oi < nobjs; oi++)
        for (i = 1; i < objs[oi].nsym; i++)
            if ((objs[oi].sym[i].info >> 4) != STB_LOCAL) {
                int g = gfind(objs[oi].sym[i].name, 0);
                objs[oi].sym[i].out = g >= 0 ? gs[g].out : -1;
            }

    apply_relocs();
    if (entry_name) {
        int g = gfind(entry_name, 0);
        val v;
        if (g >= 0 && gval(g, &v)) entry = (unsigned long long)v.v;
        else if (entry_name[0] >= '0' && entry_name[0] <= '9') entry = strtoull(entry_name, NULL, 0);
        else fprintf(stderr, "%s: warning: cannot find entry symbol %s; not setting start address\n", prog, entry_name);
    }

    /* segments */
    if (nphs) {
        int *cur = NULL, ncur = 0;
        segs = xmalloc(nphs * sizeof *segs);
        memset(segs, 0, nphs * sizeof *segs);
        nsegs = nphs;
        for (k = 0; k < nphs; k++) {
            segs[k].type = phs[k].type;
            segs[k].first = segs[k].last = -1;
            if (phs[k].flags) segs[k].flags = (unsigned)eval(phs[k].flags).v;
            else segs[k].flags = 4;
        }
        for (i = 0; i < nls; i++) {
            lsec *q = &ls[i];
            if (!q->keep || !q->alloc) continue;
            if (q->st->nphdrs) {
                ncur = 0;
                cur = xrealloc(cur, q->st->nphdrs * sizeof *cur);
                for (k = 0; k < q->st->nphdrs; k++) {
                    int m, found = -1;
                    if (!strcmp(q->st->phdrs[k], "NONE")) continue;
                    for (m = 0; m < nphs; m++) if (!strcmp(phs[m].name, q->st->phdrs[k])) found = m;
                    if (found < 0) die("unknown program header", q->st->phdrs[k]);
                    cur[ncur++] = found;
                }
            }
            for (k = 0; k < ncur && q->nph < 8; k++) {
                seg_t *g = &segs[cur[k]];
                q->ph[q->nph++] = cur[k];
                if (g->first < 0) g->first = i;
                g->last = i;
            }
        }
    } else {
        segs = xmalloc((nls + 2) * sizeof *segs);
        nsegs = 0;
        for (i = 0; i < nls; i++) {
            lsec *q = &ls[i];
            seg_t *g = nsegs ? &segs[nsegs - 1] : NULL;
            if (!q->keep || !q->alloc) continue;
            if (!g || ((q->flags & 1) && !(g->flags & 2)) ||
                q->vma < ls[g->last].vma + ls[g->last].size ||
                q->vma - (ls[g->last].vma + ls[g->last].size) >= maxpage ||
                q->lma - q->vma != ls[g->first].lma - ls[g->first].vma ||
                ls[g->last].type == SHT_NOBITS) {
                g = &segs[nsegs++];
                memset(g, 0, sizeof *g);
                g->type = 1;
                g->flags = 4;
                g->first = i;
            }
            g->last = i;
            if (q->flags & 1) g->flags |= 2;
            if (q->flags & 4) g->flags |= 1;
            q->ph[q->nph++] = nsegs - 1;
        }
        segs[nsegs].type = 0x6474e551;
        segs[nsegs].flags = 6;
        segs[nsegs].first = segs[nsegs].last = -1;
        segs[nsegs].align = 16;
        nsegs++;
    }
    /* a NOBITS section with file contents after it in its segment stays
       NOBITS, as GNU ld leaves it: the file offsets below follow the
       addresses, so the gap holds its zeros */
    /* file offsets */
    {
        unsigned long long cur = EHS() + (unsigned long long)PHS() * nsegs;
        for (i = 0; i < nls; i++) {
            lsec *q = &ls[i];
            int ld = -1;
            if (!q->keep) continue;
            for (k = 0; k < q->nph; k++) if (segs[q->ph[k]].type == 1) { ld = q->ph[k]; break; }
            if (ld >= 0) {
                seg_t *g = &segs[ld];
                if (g->first == i || g->filesz == 0) {
                    unsigned long long m = maxpage;
                    cur = cur + ((q->vma - cur) & (m - 1));
                    g->off = cur;
                    g->vaddr = q->vma;
                    g->paddr = q->lma;
                    g->filesz = 1;   /* placed */
                    q->off = cur;
                } else q->off = g->off + (q->vma - g->vaddr);
                if (q->off < cur && q->type != SHT_NOBITS) die("sections of a segment out of address order", q->name);
                if (q->type != SHT_NOBITS) cur = q->off + q->size;
            } else {
                cur = alignup(cur, q->align);
                q->off = cur;
                if (q->type != SHT_NOBITS) cur += q->size;
            }
        }
        for (k = 0; k < nsegs; k++) {
            seg_t *g = &segs[k];
            unsigned long long fend = 0, mend = 0;
            int m;
            if (g->first < 0) { g->off = 0; g->filesz = g->memsz = 0; continue; }
            g->vaddr = ls[g->first].vma;
            g->paddr = ls[g->first].lma;
            g->off = ls[g->first].off;
            if (nphs && phs[k].filehdr) { g->vaddr -= g->off; g->paddr -= g->off; g->off = 0; }
            for (i = g->first; i <= g->last; i++) {
                int in = 0;
                if (!ls[i].keep || !ls[i].alloc) continue;
                for (m = 0; m < ls[i].nph; m++) if (ls[i].ph[m] == k) in = 1;
                if (!in) continue;
                if (ls[i].type != SHT_NOBITS) fend = ls[i].vma + ls[i].size;
                mend = ls[i].vma + ls[i].size;
            }
            g->filesz = fend > g->vaddr ? fend - g->vaddr : 0;
            g->memsz = mend - g->vaddr;
            if (g->type == 1) g->align = maxpage;
            else {
                g->align = 1;
                for (i = g->first; i <= g->last; i++) if (ls[i].keep && ls[i].align > g->align) g->align = ls[i].align;
            }
        }
        /* the file */
        olen = 0;
        {
            unsigned char z[64];
            memset(z, 0, 64);
            oput(z, EHS());
            for (k = 0; k < nsegs; k++) { unsigned char h[56]; put_phdr(h, &segs[k]); oput(h, PHS()); }
        }
        for (i = 0; i < nls; i++) {
            lsec *q = &ls[i];
            if (!q->keep || q->type == SHT_NOBITS || !q->size) continue;
            if ((long)q->off < olen) die("overlapping sections in the file", q->name);
            while (olen < (long)q->off) { unsigned char zz = 0; oput(&zz, 1); }
            oput(q->data, (long)q->size);
        }
        if (build_id) {
            isec *b = &objs[synth].sec[2];
            if (b->out >= 0 && ls[b->out].data) bid_off = (long)(ls[b->out].off + b->off + 16);
        }
        /* relocations, symbols, strings, section names */
        {
            long *roff = xmalloc((nls + 1) * sizeof *roff);
            long symoff, stroff, shoff2, shstroff;
            unsigned *nameoff = xmalloc((nls + 1) * sizeof *nameoff);
            unsigned *rname = xmalloc((nls + 1) * sizeof *rname);
            int es = outcls == 64 ? 24 : 8;
            for (i = 0; i < nls; i++) {
                roff[i] = 0;
                if (!ls[i].keep || !ls[i].nrel) continue;
                opad(8);
                roff[i] = olen;
                oput(ls[i].rel, ls[i].nrel * es);
                nrelsec++;
            }
            opad(8);
            symoff = olen;
            oput(syms, nsy * SYS());
            stroff = olen;
            oput(strtab, nstr);
            addstr(&shstr, &nsh, &capsh, "");
            for (i = 0; i < nls; i++) {
                char *rn;
                if (!ls[i].keep) continue;
                nameoff[i] = addstr(&shstr, &nsh, &capsh, ls[i].name);
                if (ls[i].nrel) {
                    rn = xmalloc(strlen(ls[i].name) + 6);
                    sprintf(rn, outcls == 64 ? ".rela%s" : ".rel%s", ls[i].name);
                    rname[i] = addstr(&shstr, &nsh, &capsh, rn);
                }
            }
            symtabndx = shnum + nrelsec;
            strtabndx = symtabndx + 1;
            shstrndx = symtabndx + 2;
            {
                unsigned a1 = addstr(&shstr, &nsh, &capsh, ".symtab");
                unsigned a2 = addstr(&shstr, &nsh, &capsh, ".strtab");
                unsigned a3 = addstr(&shstr, &nsh, &capsh, ".shstrtab");
                unsigned char h[64];
                int ri = shnum;
                shstroff = olen;
                oput(shstr, nsh);
                opad(8);
                shoff2 = olen;
                memset(h, 0, 64);
                oput(h, SHS());
                for (i = 0; i < nls; i++) {
                    lsec *q = &ls[i];
                    if (!q->keep) continue;
                    unsigned lk = 0, inf = 0;
                    int d2 = lsec_by_name(".dynstr"), d3 = lsec_by_name(".dynsym");
                    if (q->type == 11) { lk = d2 >= 0 ? ls[d2].index : 0; inf = 1; }
                    else if (q->type == 6 || q->type == 0x6ffffffd) { lk = d2 >= 0 ? ls[d2].index : 0; if (q->type == 0x6ffffffd) inf = 2; }
                    else if (q->type == 5 || q->type == 0x6fffffff) lk = d3 >= 0 ? ls[d3].index : 0;
                    put_shdr(h, nameoff[i], q->type, q->flags, q->alloc ? q->vma : 0, q->off, q->size, lk, inf, q->align, q->entsize);
                    oput(h, SHS());
                }
                for (i = 0; i < nls; i++) {
                    if (!ls[i].keep || !ls[i].nrel) continue;
                    put_shdr(h, rname[i], outcls == 64 ? SHT_RELA : SHT_REL, 0x40, 0, roff[i], ls[i].nrel * es,
                             symtabndx, ls[i].index, outcls == 64 ? 8 : 4, es);
                    oput(h, SHS());
                    ri++;
                }
                put_shdr(h, a1, SHT_SYMTAB, 0, 0, symoff, nsy * SYS(), strtabndx, nlocal, W(), SYS());
                oput(h, SHS());
                put_shdr(h, a2, SHT_STRTAB, 0, 0, stroff, nstr, 0, 0, 1, 0);
                oput(h, SHS());
                put_shdr(h, a3, SHT_STRTAB, 0, 0, shstroff, nsh, 0, 0, 1, 0);
                oput(h, SHS());
                (void)ri;
            }
            /* the ELF header */
            memcpy(ob, "\177ELF", 4);
            ob[4] = outcls == 64 ? 2 : 1;
            ob[5] = 1;
            ob[6] = 1;
            wr(ob + 16, shared ? 3 : 2, 2);
            wr(ob + 18, outcls == 64 ? 62 : 3, 2);
            wr(ob + 20, 1, 4);
            if (outcls == 64) {
                wr(ob + 24, entry, 8); wr(ob + 32, nsegs ? 64 : 0, 8); wr(ob + 40, shoff2, 8);
                wr(ob + 52, 64, 2); wr(ob + 54, 56, 2); wr(ob + 56, nsegs, 2);
                wr(ob + 58, 64, 2); wr(ob + 60, shstrndx + 1, 2); wr(ob + 62, shstrndx, 2);
            } else {
                wr(ob + 24, entry, 4); wr(ob + 28, nsegs ? 52 : 0, 4); wr(ob + 32, shoff2, 4);
                wr(ob + 40, 52, 2); wr(ob + 42, 32, 2); wr(ob + 44, nsegs, 2);
                wr(ob + 46, 40, 2); wr(ob + 48, shstrndx + 1, 2); wr(ob + 50, shstrndx, 2);
            }
        }
    }
    if (bid_off >= 0) hash160(ob, olen, ob + bid_off);
    f = fopen(outpath, "wb");
    if (!f) die("cannot create", outpath);
    if (fwrite(ob, 1, olen, f) != (size_t)olen || fclose(f) != 0) die("write failed", outpath);
    chmod(outpath, 0755);
    return 0;
}

/* ---- the command line ---- */
typedef struct { int kind; char *path; int whole; int group; } input;   /* kind 0 object, 1 archive */

int main(int argc, char **argv)
{
    input *in = NULL;
    int nin = 0, i, whole = 0, group = 0, groupid = 0, reloc = 0;
    const char *script = NULL;
    const char *out = "a.out";
    archive *ar;
    int nar = 0;
    for (i = 0; i < GHASH; i++) ghead[i] = -1;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-r") == 0 || strcmp(a, "--relocatable") == 0 || strcmp(a, "-i") == 0) reloc = 1;
        else if (strcmp(a, "-o") == 0 && i + 1 < argc) out = argv[++i];
        else if (strncmp(a, "-o", 2) == 0 && a[2]) out = a + 2;
        else if (strcmp(a, "-m") == 0 && i + 1 < argc) {
            i++;
            if (strcmp(argv[i], "elf_x86_64") == 0) outcls = 64;
            else if (strcmp(argv[i], "elf_i386") == 0) outcls = 32;
            else die("only -m elf_x86_64 or elf_i386", argv[i]);
        }
        else if (strcmp(a, "-T") == 0 && i + 1 < argc) script = argv[++i];
        else if (strncmp(a, "-T", 2) == 0 && a[2] && strcmp(a, "-Ttext") != 0) script = a + 2;
        else if (strncmp(a, "--script=", 9) == 0) script = a + 9;
        else if ((strcmp(a, "-e") == 0 || strcmp(a, "--entry") == 0) && i + 1 < argc) entry_name = argv[++i];
        else if (strncmp(a, "--entry=", 8) == 0) entry_name = (char *)a + 8;
        /* -u SYM: SYM counts as undefined, so an archive member defining it
           is taken (the x86 decompressor's `-u efi_pe_entry` pulls the EFI
           stub out of libstub's lib.a). feature-nodisx-linux-recipe */
        else if ((strcmp(a, "-u") == 0 || strcmp(a, "--undefined") == 0) && i + 1 < argc) (void)gfind(argv[++i], 1);
        else if (strncmp(a, "--undefined=", 12) == 0) (void)gfind(a + 12, 1);
        else if (strncmp(a, "-u", 2) == 0 && a[2]) (void)gfind(a + 2, 1);
        else if (strcmp(a, "-z") == 0 && i + 1 < argc && strncmp(argv[i + 1], "max-page-size=", 14) == 0)
            maxpage = strtoull(argv[++i] + 14, NULL, 0);
        else if (strcmp(a, "--emit-relocs") == 0 || strcmp(a, "-q") == 0) emit_relocs = 1;
        else if (strcmp(a, "-shared") == 0 || strcmp(a, "-Bshareable") == 0) shared = 1;
        else if ((strcmp(a, "-soname") == 0 || strcmp(a, "-h") == 0) && i + 1 < argc) soname = argv[++i];
        else if (strncmp(a, "-soname=", 8) == 0 || strncmp(a, "--soname=", 9) == 0) soname = (char *)strchr(a, '=') + 1;
        /* -pie: Linux's compressed vmlinux; its script asserts no GOT, PLT
           or dynamic relocations, and only its objcopy -O binary image is
           used, so a static link gives the same bytes */
        else if (strcmp(a, "-pie") == 0 || strcmp(a, "--pic-executable") == 0 || strcmp(a, "-no-pie") == 0) ;
        else if (strcmp(a, "-Bsymbolic") == 0 || strcmp(a, "--eh-frame-hdr") == 0 || strcmp(a, "--no-eh-frame-hdr") == 0) ;
        else if (strcmp(a, "-S") == 0 || strcmp(a, "--strip-debug") == 0) strip_debug = 1;
        else if (strcmp(a, "--build-id") == 0 || (strncmp(a, "--build-id=", 11) == 0 && strcmp(a + 11, "none") != 0)) build_id = 1;
        else if (strncmp(a, "--build-id=", 11) == 0) ;
        else if ((strcmp(a, "-Map") == 0 || strcmp(a, "--orphan-handling") == 0) && i + 1 < argc) i++;
        else if (strncmp(a, "-Map=", 5) == 0 || strncmp(a, "--orphan-handling=", 18) == 0 ||
                 strcmp(a, "--discard-none") == 0 || strcmp(a, "-nostdlib") == 0 || strcmp(a, "-static") == 0 ||
                 strcmp(a, "--no-ld-generated-unwind-info") == 0 || strcmp(a, "--warn-common") == 0 ||
                 strcmp(a, "--no-dynamic-linker") == 0 || strcmp(a, "--no-relax") == 0) ;
        else if (strcmp(a, "--whole-archive") == 0) whole = 1;
        else if (strcmp(a, "--no-whole-archive") == 0) whole = 0;
        else if (strcmp(a, "--start-group") == 0 || strcmp(a, "-(") == 0) group = ++groupid;
        else if (strcmp(a, "--end-group") == 0 || strcmp(a, "-)") == 0) group = 0;
        else if (strcmp(a, "-z") == 0 && i + 1 < argc) i++;                    /* -z noexecstack ... */
        else if (strncmp(a, "--build-id", 10) == 0 || strncmp(a, "--hash-style", 12) == 0 ||
                 strcmp(a, "--no-warn-rwx-segments") == 0 || strcmp(a, "--no-warn-execstack") == 0 ||
                 strcmp(a, "--fatal-warnings") == 0 ||
                 strcmp(a, "--no-undefined") == 0) ;
        else if (strcmp(a, "--version") == 0 || strcmp(a, "-v") == 0) {
            printf("GNU ld (pxx nodisx ld) 2.42\n");
            return 0;
        }
        else if (a[0] == '-') die("option not supported", a);
        else {
            in = xrealloc(in, (nin + 1) * sizeof *in);
            in[nin].path = (char *)a;
            in[nin].whole = whole;
            in[nin].group = group;
            in[nin].kind = 0;
            nin++;
        }
    }
    if (!reloc && !script) die("only -r (a relocatable link) or -T SCRIPT (an executable by a linker script)", NULL);
    if (reloc && script) die("-r with a linker script is not supported", NULL);
    if (script) read_script(script);
    ar = xmalloc((nin + 1) * sizeof *ar);
    for (i = 0; i < nin; i++) {
        long len;
        unsigned char *b = read_file(in[i].path, &len);
        if (!b) die("cannot read", in[i].path);
        if (len >= 8 && (memcmp(b, "!<arch>\n", 8) == 0 || memcmp(b, "!<thin>\n", 8) == 0)) {
            int a = nar++, m;
            load_archive(&ar[a], in[i].path, b, len);
            in[i].kind = 1;
            if (in[i].whole) for (m = 0; m < ar[a].n; m++) take_member(&ar[a], m);
            else if (in[i].group) {
                /* the whole group, again until nothing is taken */
                int j, first = i, any;
                while (i + 1 < nin && in[i + 1].group == in[first].group) {
                    long l2;
                    unsigned char *b2;
                    i++;
                    b2 = read_file(in[i].path, &l2);
                    if (!b2) die("cannot read", in[i].path);
                    if (l2 >= 8 && (memcmp(b2, "!<arch>\n", 8) == 0 || memcmp(b2, "!<thin>\n", 8) == 0))
                        load_archive(&ar[nar++], in[i].path, b2, l2);
                    else { load_obj(in[i].path, b2, l2); add_globals(nobjs - 1); }
                }
                do {
                    any = 0;
                    for (j = a; j < nar; j++) any |= pull(&ar[j]);
                } while (any);
            } else while (pull(&ar[a])) ;
        } else {
            load_obj(in[i].path, b, len);
            add_globals(nobjs - 1);
        }
    }
    return script ? link_script(out) : link_r(out);
}
