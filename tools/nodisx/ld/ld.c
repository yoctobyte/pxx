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
    if (len < 64 || memcmp(b, "\177ELF", 4) != 0) die("not an ELF file", path);
    if (b[4] != 2 || b[5] != 1) die("not ELF64 little-endian", path);
    if (rd(b + 16, 2) != 1) die("not a relocatable object", path);
    if (rd(b + 18, 2) != 62) die("not x86-64", path);
    if (nobjs == capobjs) {
        capobjs = capobjs ? capobjs * 2 : 256;
        objs = xrealloc(objs, capobjs * sizeof *objs);
    }
    o = &objs[nobjs];
    memset(o, 0, sizeof *o);
    o->path = xstrdup(path);
    o->b = b;
    o->len = len;
    shoff = rd(b + 0x28, 8);
    shentsize = (int)rd(b + 0x3A, 2);
    shnum = (int)rd(b + 0x3C, 2);
    shstrndx = (int)rd(b + 0x3E, 2);
    if (shnum == 0 && shoff) shnum = (int)rd(b + shoff + 32, 8);
    if (shstrndx == 0xffff && shoff) shstrndx = (int)rd(b + shoff + 40, 4);
    if (shoff + (unsigned long long)shnum * shentsize > (unsigned long long)len) die("truncated section headers", path);
    o->nsec = shnum;
    o->sec = xmalloc(shnum * sizeof *o->sec);
    shstr = b + rd(b + shoff + shstrndx * shentsize + 24, 8);
    for (i = 0; i < shnum; i++) {
        const unsigned char *h = b + shoff + (unsigned long long)i * shentsize;
        isec *s = &o->sec[i];
        s->name = (char *)shstr + rd(h, 4);
        s->type = (unsigned)rd(h + 4, 4);
        s->flags = rd(h + 8, 8);
        s->addr = rd(h + 16, 8);
        s->size = rd(h + 32, 8);
        s->link = (unsigned)rd(h + 40, 4);
        s->info = (unsigned)rd(h + 44, 4);
        s->align = rd(h + 48, 8);
        s->entsize = rd(h + 56, 8);
        if (s->type != SHT_NOBITS) {
            unsigned long long off = rd(h + 24, 8);
            if (off + s->size > (unsigned long long)len) die("truncated section", path);
            s->data = b + off;
        } else s->data = NULL;
        s->out = -1;
        s->off = 0;
        if (s->type == SHT_SYMTAB) o->symtab = i;
        if (s->type == SHT_REL) die("REL relocations (only RELA, as x86-64 has)", path);
    }
    if (o->symtab) {
        isec *st = &o->sec[o->symtab];
        const char *str = (const char *)o->sec[st->link].data;
        int n = (int)(st->size / 24);
        o->nsym = n;
        o->sym = xmalloc(n * sizeof *o->sym);
        for (i = 0; i < n; i++) {
            const unsigned char *e = st->data + 24L * i;
            isym *y = &o->sym[i];
            y->name = (char *)str + rd(e, 4);
            y->info = e[4];
            y->other = e[5];
            y->shndx = (unsigned)rd(e + 6, 2);
            y->value = rd(e + 8, 8);
            y->size = rd(e + 16, 8);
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
        memset(q->data + q->size, 0, at - q->size);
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

/* ---- the command line ---- */
typedef struct { int kind; char *path; int whole; int group; } input;   /* kind 0 object, 1 archive */

int main(int argc, char **argv)
{
    input *in = NULL;
    int nin = 0, i, whole = 0, group = 0, groupid = 0, reloc = 0;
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
            if (strcmp(argv[++i], "elf_x86_64") != 0) die("only -m elf_x86_64", argv[i]);
        }
        else if (strcmp(a, "--whole-archive") == 0) whole = 1;
        else if (strcmp(a, "--no-whole-archive") == 0) whole = 0;
        else if (strcmp(a, "--start-group") == 0 || strcmp(a, "-(") == 0) group = ++groupid;
        else if (strcmp(a, "--end-group") == 0 || strcmp(a, "-)") == 0) group = 0;
        else if (strcmp(a, "-z") == 0 && i + 1 < argc) i++;                    /* -z noexecstack ... */
        else if (strncmp(a, "--build-id", 10) == 0 || strncmp(a, "--hash-style", 12) == 0 ||
                 strcmp(a, "--no-warn-rwx-segments") == 0 || strcmp(a, "--no-warn-execstack") == 0 ||
                 strcmp(a, "--emit-relocs") == 0 || strcmp(a, "--fatal-warnings") == 0 ||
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
    if (!reloc) die("only -r (a relocatable link) so far; linker scripts and executables come next", NULL);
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
    return link_r(out);
}
