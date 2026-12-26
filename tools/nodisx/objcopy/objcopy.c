/* objcopy.c -- a small `objcopy` for on-site builds without binutils: what
   Linux 6.18's x86 build asks of it. Written for pxx, no binutils code in
   it; compiled by pxx.

     objcopy [OPTION...] IN [OUT]          (no OUT: IN is rewritten)
       -O binary            the allocated contents by load address, gaps zero
       -j NAME              keep only these sections (with -O binary, which)
       -R NAME, --remove-section=NAME          (shell wildcards)
       -S, --strip-all      no symbols, relocations or debug sections
       -g, --strip-debug    no debug sections
       --set-section-flags NAME=noload        the section takes no file space
       -w --strip-unneeded-symbol=PATTERN     drop the symbols it names
       --strip-symbol=NAME, -N NAME
       --prefix-symbols=PREFIX                every named symbol (boot/startup, its .pi.o)
       -I/-B/--input-target ignored; -O elf64-x86-64/elf32-i386 = the input's

   ELF32 and ELF64 little-endian, relocatable objects and executables or
   shared objects. In a file with program headers every segment's bytes are
   kept where they are (a removed allocated section's bytes stay in its
   segment, as the loader reads segments); the sections outside the segments
   are laid out after them, with new section, symbol and string tables.

   Called `strip`: strip [-g|--strip-debug|-s|--strip-all] [-o OUT] IN
   (the EFI stub's `$(STRIP) --strip-debug -o OUT IN`). Called `objdump`:
   objdump -r FILE..., the relocations in GNU objdump's layout (the stub
   greps it for R_X86_64_64). Called `readelf`: readelf -r[W] FILE..., every
   relocation section in GNU readelf's wide layout (lib/vdso's vdso_check).
   --dump-section NAME=FILE writes a section's bytes (modules.builtin.modinfo).
   feature-nodisx-linux-recipe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned name, type, link, info;
    unsigned long long flags, addr, off, size, align, entsize;
    const char *nm;
    int keep, newidx;
    unsigned otype;
    unsigned long long oflags;    /* as read */
    unsigned char *data;          /* new contents (symtab, strtab, rela), or NULL */
    unsigned long long newsize, newoff;
} sec;

static unsigned char *f;
static unsigned long long flen;
static int is64, ehsz, shentsz, symentsz;
static sec *ss;
static int nsec;
static const char *prog = "objcopy";

static char *remove_pat[256], *only_pat[256], *noload_pat[64], *strip_pat[256], *prefix;
static char *dump_pat[16];   /* --dump-section NAME=FILE */
static int ndump;
static int nremove, nonly, nnoload, nstrip, o_binary, o_strip_all, o_strip_debug, o_wild;

static void die(const char *m, const char *a)
{
    fprintf(stderr, "%s: %s%s%s\n", prog, m, a ? " " : "", a ? a : "");
    exit(1);
}

static unsigned long long rd(const unsigned char *p, int n)
{
    unsigned long long v = 0;
    int i;
    for (i = n - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

static void wr(unsigned char *p, unsigned long long v, int n)
{
    int i;
    for (i = 0; i < n; i++) { p[i] = (unsigned char)v; v >>= 8; }
}

/* shell wildcards: * ? [set] */
static int glob1(const char *p, const char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            for (p++; ; s++) { if (glob1(p, s)) return 1; if (!*s) return 0; }
        }
        if (!*s) return 0;
        if (*p == '?') continue;
        if (*p == '[') {
            int neg = 0, ok = 0;
            p++;
            if (*p == '!' || *p == '^') { neg = 1; p++; }
            for (; *p && *p != ']'; p++)
                if (p[1] == '-' && p[2] && p[2] != ']') { if (*s >= *p && *s <= p[2]) ok = 1; p += 2; }
                else if (*p == *s) ok = 1;
            if (ok == neg) return 0;
            continue;
        }
        if (*p != *s) return 0;
    }
    return *s == 0;
}

static int matches(char **pats, int n, const char *s, int wild)
{
    int i;
    for (i = 0; i < n; i++) {
        if (pats[i][0] == '!' ) continue;
        if (wild ? glob1(pats[i], s) : strcmp(pats[i], s) == 0) {
            int j;
            for (j = 0; j < n; j++)          /* a later !PATTERN keeps it */
                if (pats[j][0] == '!' && glob1(pats[j] + 1, s)) return 0;
            return 1;
        }
    }
    return 0;
}

static void load(const char *path)
{
    FILE *fp = fopen(path, "rb");
    long n;
    unsigned long long shoff, shstroff;
    int i, shstrndx;
    if (!fp) die("cannot open", path);
    fseek(fp, 0, SEEK_END); n = ftell(fp); fseek(fp, 0, SEEK_SET);
    f = malloc((size_t)n + 1);
    if (n > 0 && fread(f, 1, (size_t)n, fp) != (size_t)n) die("cannot read", path);
    fclose(fp);
    flen = (unsigned long long)n;
    if (flen < 52 || memcmp(f, "\177ELF", 4) != 0) die("file format not recognized:", path);
    if (f[5] != 1) die("only little-endian ELF:", path);
    is64 = f[4] == 2;
    ehsz = is64 ? 64 : 52;
    shentsz = is64 ? 64 : 40;
    symentsz = is64 ? 24 : 16;
    shoff = is64 ? rd(f + 40, 8) : rd(f + 32, 4);
    nsec = (int)rd(f + (is64 ? 60 : 48), 2);
    shstrndx = (int)rd(f + (is64 ? 62 : 50), 2);
    if (nsec == 0 && shoff) nsec = (int)rd(f + shoff + (is64 ? 32 : 20), is64 ? 8 : 4);
    if (shstrndx == 0xffff) shstrndx = (int)rd(f + shoff + (is64 ? 40 : 24), 4);
    if (shoff + (unsigned long long)nsec * shentsz > flen) die("truncated:", path);
    ss = calloc((size_t)nsec + 1, sizeof(sec));
    for (i = 0; i < nsec; i++) {
        const unsigned char *h = f + shoff + (unsigned long long)i * shentsz;
        sec *s = &ss[i];
        s->name = (unsigned)rd(h, 4);
        s->type = (unsigned)rd(h + 4, 4);
        if (is64) {
            s->flags = rd(h + 8, 8); s->addr = rd(h + 16, 8); s->off = rd(h + 24, 8); s->size = rd(h + 32, 8);
            s->link = (unsigned)rd(h + 40, 4); s->info = (unsigned)rd(h + 44, 4); s->align = rd(h + 48, 8); s->entsize = rd(h + 56, 8);
        } else {
            s->flags = rd(h + 8, 4); s->addr = rd(h + 12, 4); s->off = rd(h + 16, 4); s->size = rd(h + 20, 4);
            s->link = (unsigned)rd(h + 24, 4); s->info = (unsigned)rd(h + 28, 4); s->align = rd(h + 32, 4); s->entsize = rd(h + 36, 4);
        }
        s->keep = 1;
        s->otype = s->type; s->oflags = s->flags;
    }
    shstroff = ss[shstrndx].off;
    for (i = 0; i < nsec; i++) ss[i].nm = (const char *)f + shstroff + ss[i].name;
}

/* the program headers */
static int phnum;
static unsigned long long phoff;

static void ph(int k, unsigned long long *type, unsigned long long *off, unsigned long long *vaddr,
               unsigned long long *paddr, unsigned long long *filesz, unsigned long long *memsz)
{
    const unsigned char *p = f + phoff + (unsigned long long)k * (is64 ? 56 : 32);
    *type = rd(p, 4);
    if (is64) { *off = rd(p + 8, 8); *vaddr = rd(p + 16, 8); *paddr = rd(p + 24, 8); *filesz = rd(p + 32, 8); *memsz = rd(p + 40, 8); }
    else { *off = rd(p + 4, 4); *vaddr = rd(p + 8, 4); *paddr = rd(p + 12, 4); *filesz = rd(p + 16, 4); *memsz = rd(p + 20, 4); }
}

/* a section's load address: through the PT_LOAD that holds it */
static unsigned long long lma(sec *s)
{
    int k;
    for (k = 0; k < phnum; k++) {
        unsigned long long t, o, v, p, fs, ms;
        ph(k, &t, &o, &v, &p, &fs, &ms);
        if (t == 1 && s->addr >= v && s->addr + s->size <= v + ms && (s->size || s->addr < v + ms))
            return s->addr - v + p;
    }
    return s->addr;
}

static int is_debug(const sec *s)
{
    return !(s->flags & 2) && (strncmp(s->nm, ".debug", 6) == 0 || strncmp(s->nm, ".zdebug", 7) == 0 ||
                               strncmp(s->nm, ".gnu.debuglto_", 14) == 0 || strcmp(s->nm, ".stab") == 0 ||
                               strcmp(s->nm, ".stabstr") == 0 || strcmp(s->nm, ".line") == 0);
}

static void write_file(const char *path, const unsigned char *b, unsigned long long n, int exec)
{
    char tmp[4096];
    FILE *fp;
    /* a device (Linux's modinfo dump writes its output to /dev/null) is
       written in place: no temporary file beside it, no rename */
    if (!strncmp(path, "/dev/", 5)) {
        fp = fopen(path, "wb");
        if (!fp) die("cannot write", path);
        if (n && fwrite(b, 1, (size_t)n, fp) != (size_t)n) die("cannot write", path);
        fclose(fp);
        return;
    }
    snprintf(tmp, sizeof tmp, "%s.objcopy-tmp", path);
    fp = fopen(tmp, "wb");
    if (!fp) die("cannot write", tmp);
    if (n && fwrite(b, 1, (size_t)n, fp) != (size_t)n) die("cannot write", tmp);
    fclose(fp);
    if (rename(tmp, path) != 0) die("cannot rename to", path);
    (void)exec;
}

static void do_binary(const char *out)
{
    unsigned long long lo = ~0ULL, hi = 0, n;
    unsigned char *b;
    int i;
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        if (!s->keep || !(s->flags & 2) || s->type == 8 || s->size == 0) continue;
        if (lma(s) < lo) lo = lma(s);
        if (lma(s) + s->size > hi) hi = lma(s) + s->size;
    }
    if (hi <= lo) { write_file(out, (const unsigned char *)"", 0, 0); return; }
    n = hi - lo;
    b = calloc((size_t)n, 1);
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        if (!s->keep || !(s->flags & 2) || s->type == 8 || s->size == 0) continue;
        memcpy(b + (lma(s) - lo), f + s->off, (size_t)s->size);
    }
    write_file(out, b, n, 0);
}

static char *build_strtab(const char **names, int n, unsigned long long *offs, unsigned long long *len);

/* the symbol table, rebuilt: kept symbols, their sections renumbered, the
   names in a new string table laid out as bfd lays it out */
static int *symmap;          /* old symbol index -> new, -1 removed */

static void rebuild_symtab(int si)
{
    sec *s = &ss[si], *str = &ss[s->link];
    int n = (int)(s->size / symentsz), i, out = 0, firstglobal = -1, pass;
    unsigned char *nd = malloc((size_t)s->size + 1);
    char *ns;
    unsigned long long nslen;
    int *used = calloc((size_t)n + 1, sizeof(int)), exe = rd(f + 16, 2) != 1;
    const char **onames = malloc(sizeof(char *) * ((size_t)n + 1));
    unsigned long long *ooffs = malloc(sizeof(unsigned long long) * ((size_t)n + 1));
    symmap = malloc(sizeof(int) * ((size_t)n + 1));
    /* a symbol a kept relocation names is kept */
    for (i = 1; i < nsec; i++) {
        sec *r = &ss[i];
        unsigned long long k, esz;
        if (!r->keep || (r->type != 4 && r->type != 9) || (int)r->link != si) continue;
        esz = r->type == 4 ? (is64 ? 24 : 12) : (is64 ? 16 : 8);
        for (k = 0; k + esz <= r->size; k += esz) {
            unsigned long long inf = is64 ? rd(f + r->off + k + 8, 8) : rd(f + r->off + k + 4, 4);
            unsigned sym = is64 ? (unsigned)(inf >> 32) : (unsigned)(inf >> 8);
            if ((int)sym < n) used[sym] = 1;
        }
    }
    /* two passes: locals then the rest, the order ELF wants (as it was) */
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < n; i++) {
            const unsigned char *p = f + s->off + (unsigned long long)i * symentsz;
            unsigned name = (unsigned)rd(p, 4), shndx, info;
            const char *sname = (const char *)f + str->off + name;
            unsigned char *q;
            if (is64) { info = p[4]; shndx = (unsigned)rd(p + 6, 2); }
            else { info = p[12]; shndx = (unsigned)rd(p + 14, 2); }
            if ((pass == 0) != (i == 0 || (info >> 4) == 0)) continue;
            if (i > 0) {
                if (shndx > 0 && shndx < 0xff00 && (int)shndx < nsec && !ss[shndx].keep) {
                    if (used[i]) die("a kept relocation names a symbol of a removed section:", sname);
                    symmap[i] = -1; continue;
                }
                if (sname[0] && nstrip && matches(strip_pat, nstrip, sname, o_wild) && !used[i]) { symmap[i] = -1; continue; }
                /* an executable's section symbols go, as bfd leaves them out */
                if (exe && (info & 15) == 3 && !used[i]) { symmap[i] = -1; continue; }
            }
            if (pass == 1 && firstglobal < 0) firstglobal = out;
            q = nd + (unsigned long long)out * symentsz;
            memcpy(q, p, (size_t)symentsz);
            if (name && sname[0] && prefix && (info & 15) != 3) {
                char *t = malloc(strlen(prefix) + strlen(sname) + 1);
                strcpy(t, prefix); strcat(t, sname);
                onames[out] = t;
            } else onames[out] = name ? sname : "";
            if (shndx > 0 && shndx < 0xff00 && (int)shndx < nsec) {
                if (is64) wr(q + 6, (unsigned long long)ss[shndx].newidx, 2); else wr(q + 14, (unsigned long long)ss[shndx].newidx, 2);
            }
            symmap[i] = out++;
        }
    if (firstglobal < 0) firstglobal = out;
    ns = build_strtab(onames, out, ooffs, &nslen);
    for (i = 0; i < out; i++) wr(nd + (unsigned long long)i * symentsz, ooffs[i], 4);
    free(onames); free(ooffs);
    s->data = nd; s->newsize = (unsigned long long)out * symentsz;
    s->info = (unsigned)firstglobal;
    str->data = (unsigned char *)ns; str->newsize = nslen;
    free(used);
}

static void rebuild_rel(int ri)
{
    sec *r = &ss[ri];
    unsigned long long k, esz = r->type == 4 ? (is64 ? 24 : 12) : (is64 ? 16 : 8);
    unsigned char *nd = malloc((size_t)r->size + 1);
    memcpy(nd, f + r->off, (size_t)r->size);
    for (k = 0; k + esz <= r->size; k += esz) {
        if (is64) {
            unsigned long long inf = rd(nd + k + 8, 8);
            unsigned sym = (unsigned)(inf >> 32);
            if (sym) wr(nd + k + 8, ((unsigned long long)symmap[sym] << 32) | (inf & 0xffffffffULL), 8);
        } else {
            unsigned long long inf = rd(nd + k + 4, 4);
            unsigned sym = (unsigned)(inf >> 8);
            if (sym) wr(nd + k + 4, ((unsigned long long)symmap[sym] << 8) | (inf & 0xff), 4);
        }
    }
    r->data = nd; r->newsize = r->size;
}

/* A string table as bfd writes one: the strings in the order given, each
   once, a string that ends another one stored inside it (bfd's tail
   merging: the strings sorted by their reversed bytes, a string inside the
   next one in that order that ends with it). offs[i] is names[i]'s offset. */
static const char **rv_names;
static int rv_cmp(const void *a, const void *b)
{
    const char *x = rv_names[*(const int *)a], *y = rv_names[*(const int *)b];
    size_t lx = strlen(x), ly = strlen(y), l = lx < ly ? lx : ly;
    const unsigned char *p = (const unsigned char *)x + lx, *q = (const unsigned char *)y + ly;
    while (l--) { p--; q--; if (*p != *q) return (int)*p - (int)*q; }
    return (int)lx - (int)ly;
}

static char *build_strtab(const char **names, int n, unsigned long long *offs, unsigned long long *len)
{
    int *uniq = malloc(sizeof(int) * ((size_t)n + 1)), *uof = malloc(sizeof(int) * ((size_t)n + 1));
    int *sorted, *suf, *rank, nu = 0, i, j, e;
    unsigned hsz = 1;
    int *ht;
    unsigned long long pos = 1, *uoff;
    char *b;
    while (hsz < 2u * (unsigned)n + 16) hsz <<= 1;
    ht = malloc(sizeof(int) * hsz);
    for (i = 0; i < (int)hsz; i++) ht[i] = -1;
    for (i = 0; i < n; i++) {
        unsigned h = 5381;
        const unsigned char *q;
        uof[i] = -1;
        if (!names[i][0]) continue;
        for (q = (const unsigned char *)names[i]; *q; q++) h = h * 33 + *q;
        for (h &= hsz - 1; ht[h] >= 0; h = (h + 1) & (hsz - 1))
            if (strcmp(names[uniq[ht[h]]], names[i]) == 0) break;
        if (ht[h] < 0) { ht[h] = nu; uniq[nu++] = i; }
        uof[i] = ht[h];
    }
    /* sorted: unique numbers by reversed bytes */
    sorted = malloc(sizeof(int) * ((size_t)nu + 1));
    suf = malloc(sizeof(int) * ((size_t)nu + 1));
    rank = malloc(sizeof(int) * ((size_t)nu + 1));
    uoff = calloc((size_t)nu + 1, sizeof(unsigned long long));
    for (j = 0; j < nu; j++) { sorted[j] = uniq[j]; suf[j] = -1; }
    rv_names = names;
    qsort(sorted, (size_t)nu, sizeof(int), rv_cmp);
    for (j = 0; j < nu; j++) rank[j] = uof[sorted[j]];          /* sorted position -> unique number */
    if (nu) {
        e = nu - 1;
        for (j = nu - 2; j >= 0; j--) {
            const char *c = names[sorted[j]], *x = names[sorted[e]];
            size_t lc = strlen(c), lx = strlen(x);
            if (lx > lc && memcmp(x + lx - lc, c, lc) == 0) suf[rank[j]] = rank[e];
            else e = j;
        }
    }
    for (j = 0; j < nu; j++)
        if (suf[j] < 0) { uoff[j] = pos; pos += strlen(names[uniq[j]]) + 1; }
    for (j = 0; j < nu; j++)
        if (suf[j] >= 0) uoff[j] = uoff[suf[j]] + strlen(names[uniq[suf[j]]]) - strlen(names[uniq[j]]);
    b = calloc((size_t)pos + 1, 1);
    for (j = 0; j < nu; j++) if (suf[j] < 0) memcpy(b + uoff[j], names[uniq[j]], strlen(names[uniq[j]]) + 1);
    for (i = 0; i < n; i++) offs[i] = uof[i] < 0 ? 0 : uoff[uof[i]];
    *len = pos;
    free(uniq); free(uof); free(sorted); free(suf); free(rank); free(uoff); free(ht);
    return b;
}

static void do_elf(const char *out)
{
    int i, k, newn = 0, symsec = -1, shstrndx;
    unsigned long long end = 0, pos, nshoff, *newph;
    unsigned char *b;
    char *shstr;
    phnum = (int)rd(f + (is64 ? 56 : 44), 2);
    phoff = is64 ? rd(f + 32, 8) : rd(f + 28, 4);
    /* which sections stay */
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        if (nonly && !matches(only_pat, nonly, s->nm, 1) && s->type != 2 && s->type != 3) s->keep = 0;
        if (matches(remove_pat, nremove, s->nm, 1)) s->keep = 0;
        /* noload: no longer allocated, as GNU objcopy makes it */
        if (matches(noload_pat, nnoload, s->nm, 1)) s->flags &= ~2ULL;
        if ((o_strip_all || o_strip_debug) && is_debug(s)) s->keep = 0;
        if (o_strip_all && (s->type == 2 || (!(s->flags & 2) && (s->type == 4 || s->type == 9)))) s->keep = 0;
    }
    /* .strtab goes with .symtab; relocations go with their section */
    for (i = 1; i < nsec; i++) if (ss[i].type == 2) { if (ss[i].keep) symsec = i; else if (ss[ss[i].link].type == 3 && (ss[ss[i].link].flags & 2) == 0) ss[ss[i].link].keep = 0; }
    for (i = 1; i < nsec; i++)
        if ((ss[i].type == 4 || ss[i].type == 9) && ss[i].info && ss[i].keep && !(ss[i].flags & 2) && !ss[ss[i].info].keep) ss[i].keep = 0;
    /* .shstrtab stays where it is, with new contents */
    shstrndx = (int)rd(f + (is64 ? 62 : 50), 2);
    if (shstrndx == 0xffff) shstrndx = (int)rd(f + (is64 ? rd(f + 40, 8) : rd(f + 32, 4)) + (is64 ? 40 : 24), 4);
    ss[shstrndx].keep = 1;
    ss[0].newidx = 0; newn = 1;
    for (i = 1; i < nsec; i++) if (ss[i].keep) ss[i].newidx = newn++;
    if (symsec >= 0) rebuild_symtab(symsec);
    for (i = 1; i < nsec; i++)
        if (ss[i].keep && (ss[i].type == 4 || ss[i].type == 9) && (int)ss[i].link == symsec && symsec >= 0) rebuild_rel(i);
    /* groups: their member indices */
    for (i = 1; i < nsec; i++)
        if (ss[i].keep && ss[i].type == 17) {
            unsigned char *nd = malloc((size_t)ss[i].size + 4);
            unsigned long long o, w = 4;
            memcpy(nd, f + ss[i].off, 4);
            for (o = 4; o + 4 <= ss[i].size; o += 4) {
                unsigned m = (unsigned)rd(f + ss[i].off + o, 4);
                if ((int)m < nsec && ss[m].keep) { wr(nd + w, (unsigned long long)ss[m].newidx, 4); w += 4; }
            }
            ss[i].data = nd; ss[i].newsize = w;
            if (symsec >= 0 && symmap[ss[i].info] >= 0) ss[i].info = (unsigned)symmap[ss[i].info];
        }
    /* a segment whose sections changed is cut to the ones left, as GNU
       objcopy recomputes it (.modinfo leaving vmlinux's RW segment) */
    newph = malloc(sizeof(unsigned long long) * 2 * ((size_t)phnum + 1));
    for (k = 0; k < phnum; k++) {
        unsigned long long t, o, v, p, fs, ms, nfs = 0, nms = 0;
        int changed = 0, any = 0;
        ph(k, &t, &o, &v, &p, &fs, &ms);
        newph[2 * k] = fs; newph[2 * k + 1] = ms;
        if (t != 1) continue;
        for (i = 1; i < nsec; i++) {
            sec *s = &ss[i];
            int wasalloc = s->oflags & 2;
            if (!wasalloc || s->addr < v || s->addr + s->size > v + ms) continue;
            if (s->otype != 8 && (s->off < o || s->off + s->size > o + fs)) continue;
            if (!s->keep || !(s->flags & 2) || s->type != s->otype) { changed = 1; continue; }
            any = 1;
            if (s->type != 8 && s->off + s->size - o > nfs) nfs = s->off + s->size - o;
            if (s->addr + s->size - v > nms) nms = s->addr + s->size - v;
        }
        if (changed && any) { newph[2 * k] = nfs; newph[2 * k + 1] = nms; }
    }
    /* the section names, as bfd orders them: .symtab, .strtab, .shstrtab,
       then the others in section order */
    {
        const char **names = malloc(sizeof(char *) * ((size_t)nsec + 3));
        int *who = malloc(sizeof(int) * ((size_t)nsec + 3)), nn = 0, strsec = symsec >= 0 ? (int)ss[symsec].link : -1;
        unsigned long long *offs = malloc(sizeof(unsigned long long) * ((size_t)nsec + 3)), slen;
        if (symsec >= 0) { names[nn] = ss[symsec].nm; who[nn++] = symsec; }
        if (strsec > 0 && ss[strsec].keep && strsec != shstrndx) { names[nn] = ss[strsec].nm; who[nn++] = strsec; }
        names[nn] = ss[shstrndx].nm; who[nn++] = shstrndx;
        for (i = 1; i < nsec; i++)
            if (ss[i].keep && i != symsec && i != strsec && i != shstrndx) { names[nn] = ss[i].nm; who[nn++] = i; }
        shstr = build_strtab(names, nn, offs, &slen);
        for (i = 0; i < nn; i++) ss[who[i]].name = (unsigned)offs[i];
        ss[shstrndx].data = (unsigned char *)shstr;
        ss[shstrndx].newsize = slen;
        free(names); free(who); free(offs);
    }
    /* the segments' bytes stay; the rest goes after them */
    end = (unsigned long long)ehsz;
    if (phnum) {
        if (phoff + (unsigned long long)phnum * (is64 ? 56 : 32) > end) end = phoff + (unsigned long long)phnum * (is64 ? 56 : 32);
        for (k = 0; k < phnum; k++) {
            unsigned long long t, o, v, p, fs, ms;
            ph(k, &t, &o, &v, &p, &fs, &ms);
            fs = newph[2 * k];
            if (o + fs > end) end = o + fs;
        }
    }
    pos = end;
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        unsigned long long a = s->align ? s->align : 1, sz = s->data ? s->newsize : s->size;
        int inseg = 0;
        if (!s->keep) continue;
        if (phnum && (s->flags & 2)) {
            for (k = 0; k < phnum; k++) {
                unsigned long long t, o, v, p, fs, ms;
                ph(k, &t, &o, &v, &p, &fs, &ms);
                if (t == 1 && s->off >= o && (s->type == 8 || s->off + s->size <= o + fs) && s->addr >= v && s->addr <= v + ms) inseg = 1;
            }
        }
        if (inseg && !s->data) {
            s->newoff = s->off;
            /* NOBITS past its segment's file data: at the segment's end
               of file, where GNU objcopy puts it */
            if (s->type == 8)
                for (k = 0; k < phnum; k++) {
                    unsigned long long t, o, v, p, fs, ms;
                    ph(k, &t, &o, &v, &p, &fs, &ms);
                    if (t == 1 && s->addr >= v && s->addr <= v + ms && s->off > o + newph[2 * k])
                        s->newoff = o + newph[2 * k];
                }
            continue;
        }
        if (s->type == 8) { s->newoff = pos; continue; }
        pos = (pos + a - 1) / a * a;
        s->newoff = pos;
        pos += sz;
    }
    pos = (pos + 7) / 8 * 8;
    nshoff = pos;
    pos += (unsigned long long)newn * shentsz;
    b = calloc((size_t)pos, 1);
    memcpy(b, f, (size_t)(end < flen ? end : flen));
    for (k = 0; k < phnum; k++) {
        unsigned char *p = b + phoff + (unsigned long long)k * (is64 ? 56 : 32);
        if (is64) { wr(p + 32, newph[2 * k], 8); wr(p + 40, newph[2 * k + 1], 8); }
        else { wr(p + 16, newph[2 * k], 4); wr(p + 20, newph[2 * k + 1], 4); }
    }
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        if (!s->keep || s->type == 8) continue;
        if (s->data) memcpy(b + s->newoff, s->data, (size_t)s->newsize);
        else if (s->newoff != s->off || s->newoff >= end) memcpy(b + s->newoff, f + s->off, (size_t)s->size);
    }
    for (i = 1; i < nsec; i++) {
        sec *s = &ss[i];
        unsigned char *h;
        unsigned link, info;
        if (!s->keep) continue;
        h = b + nshoff + (unsigned long long)s->newidx * shentsz;
        link = s->link && (int)s->link < nsec ? (unsigned)ss[s->link].newidx : s->link;
        info = s->info;
        if ((s->type == 4 || s->type == 9) && info && (int)info < nsec) info = (unsigned)ss[info].newidx;
        if ((s->flags & 0x40) && info && (int)info < nsec && s->type != 4 && s->type != 9) info = (unsigned)ss[info].newidx;
        wr(h, s->name, 4); wr(h + 4, s->type, 4);
        if (is64) {
            wr(h + 8, s->flags, 8); wr(h + 16, s->addr, 8); wr(h + 24, s->newoff, 8);
            wr(h + 32, s->data ? s->newsize : s->size, 8); wr(h + 40, link, 4); wr(h + 44, info, 4);
            wr(h + 48, s->align, 8); wr(h + 56, s->entsize, 8);
        } else {
            wr(h + 8, s->flags, 4); wr(h + 12, s->addr, 4); wr(h + 16, s->newoff, 4);
            wr(h + 20, s->data ? s->newsize : s->size, 4); wr(h + 24, link, 4); wr(h + 28, info, 4);
            wr(h + 32, s->align, 4); wr(h + 36, s->entsize, 4);
        }
    }
    if (is64) { wr(b + 40, nshoff, 8); wr(b + 58, (unsigned long long)shentsz, 2); wr(b + 60, (unsigned long long)newn, 2); wr(b + 62, (unsigned long long)ss[shstrndx].newidx, 2); }
    else { wr(b + 32, nshoff, 4); wr(b + 46, (unsigned long long)shentsz, 2); wr(b + 48, (unsigned long long)newn, 2); wr(b + 50, (unsigned long long)ss[shstrndx].newidx, 2); }
    write_file(out, b, pos, 1);
}

static char *arg_value(int argc, char **argv, int *i, const char *opt)
{
    size_t l = strlen(opt);
    if (strncmp(argv[*i], opt, l) == 0) {
        if (argv[*i][l] == '=') return argv[*i] + l + 1;
        if (argv[*i][l] == 0) { if (*i + 1 >= argc) die("missing argument to", opt); return argv[++*i]; }
    }
    return NULL;
}

static const char *reltype(unsigned m, unsigned t)
{
    static const char *x64[] = { "R_X86_64_NONE", "R_X86_64_64", "R_X86_64_PC32", "R_X86_64_GOT32",
        "R_X86_64_PLT32", "R_X86_64_COPY", "R_X86_64_GLOB_DAT", "R_X86_64_JUMP_SLOT", "R_X86_64_RELATIVE",
        "R_X86_64_GOTPCREL", "R_X86_64_32", "R_X86_64_32S", "R_X86_64_16", "R_X86_64_PC16", "R_X86_64_8",
        "R_X86_64_PC8", "R_X86_64_DTPMOD64", "R_X86_64_DTPOFF64", "R_X86_64_TPOFF64", "R_X86_64_TLSGD",
        "R_X86_64_TLSLD", "R_X86_64_DTPOFF32", "R_X86_64_GOTTPOFF", "R_X86_64_TPOFF32", "R_X86_64_PC64",
        "R_X86_64_GOTOFF64", "R_X86_64_GOTPC32", "R_X86_64_GOT64", "R_X86_64_GOTPCREL64", "R_X86_64_GOTPC64",
        "R_X86_64_GOTPLT64", "R_X86_64_PLTOFF64", "R_X86_64_SIZE32", "R_X86_64_SIZE64",
        "R_X86_64_GOTPC32_TLSDESC", "R_X86_64_TLSDESC_CALL", "R_X86_64_TLSDESC", "R_X86_64_IRELATIVE",
        "R_X86_64_RELATIVE64", "R_X86_64_39", "R_X86_64_40", "R_X86_64_GOTPCRELX", "R_X86_64_REX_GOTPCRELX" };
    static const char *x86[] = { "R_386_NONE", "R_386_32", "R_386_PC32", "R_386_GOT32", "R_386_PLT32",
        "R_386_COPY", "R_386_GLOB_DAT", "R_386_JUMP_SLOT", "R_386_RELATIVE", "R_386_GOTOFF", "R_386_GOTPC" };
    static char buf[32];
    if (m == 62 && t < sizeof x64 / sizeof x64[0]) return x64[t];
    if (m == 3 && t < sizeof x86 / sizeof x86[0]) return x86[t];
    if (m == 3 && t == 43) return "R_386_GOT32X";
    if (m == 3 && t >= 20 && t <= 23) { static const char *w[] = { "R_386_16", "R_386_PC16", "R_386_8", "R_386_PC8" }; return w[t - 20]; }
    snprintf(buf, sizeof buf, "unknown %u", t);
    return buf;
}

static int objdump_r(const char *path)
{
    int i, m;
    load(path);
    m = (int)rd(f + 18, 2);
    printf("\n%s:     file format %s\n\n", path, is64 ? "elf64-x86-64" : "elf32-i386");
    for (i = 1; i < nsec; i++) {
        sec *r = &ss[i], *sy, *st;
        unsigned long long k, esz;
        if (r->type != 4 && r->type != 9) continue;
        if ((r->flags & 2) && r->info == 0) continue;
        sy = &ss[r->link]; st = &ss[sy->link];
        esz = r->type == 4 ? (is64 ? 24 : 12) : (is64 ? 16 : 8);
        printf("RELOCATION RECORDS FOR [%s]:\n", ss[r->info].nm);
        printf("%-*s TYPE              VALUE\n", is64 ? 16 : 8, "OFFSET");
        for (k = 0; k + esz <= r->size; k += esz) {
            const unsigned char *e = f + r->off + k;
            unsigned long long off = is64 ? rd(e, 8) : rd(e, 4), inf = is64 ? rd(e + 8, 8) : rd(e + 4, 4);
            long long add = r->type == 4 ? (long long)(is64 ? rd(e + 16, 8) : rd(e + 8, 4)) : 0;
            unsigned sym = is64 ? (unsigned)(inf >> 32) : (unsigned)(inf >> 8), t = is64 ? (unsigned)inf : (unsigned)(inf & 0xff);
            const char *name = "*ABS*";
            if (!is64 && r->type == 4) add = (long long)(int)add;
            if (sym) {
                const unsigned char *se = f + sy->off + (unsigned long long)sym * symentsz;
                unsigned nm = (unsigned)rd(se, 4), info = is64 ? se[4] : se[12];
                unsigned shn = (unsigned)rd(se + (is64 ? 6 : 14), 2);
                name = (const char *)f + st->off + nm;
                if ((info & 15) == 3 && shn < (unsigned)nsec) name = ss[shn].nm;
            }
            printf("%0*llx %-17s %s", is64 ? 16 : 8, off, reltype((unsigned)m, t), name);
            if (add > 0) printf("+0x%0*llx", is64 ? 16 : 8, (unsigned long long)add);
            else if (add < 0) printf("-0x%0*llx", is64 ? 16 : 8, (unsigned long long)-add);
            printf("\n");
        }
        printf("\n\n");
    }
    return 0;
}

/* readelf -r: every relocation section, the dynamic ones too, in GNU
   readelf's -W layout (lib/vdso's vdso_check greps it for R_ names) */
static int readelf_r(const char *path)
{
    int i, m, any = 0;
    load(path);
    m = (int)rd(f + 18, 2);
    for (i = 1; i < nsec; i++) {
        sec *r = &ss[i], *sy, *st;
        unsigned long long k, esz;
        if (r->type != 4 && r->type != 9) continue;
        any = 1;
        sy = r->link < (unsigned)nsec ? &ss[r->link] : NULL;
        st = sy && sy->link < (unsigned)nsec ? &ss[sy->link] : NULL;
        esz = r->type == 4 ? (is64 ? 24 : 12) : (is64 ? 16 : 8);
        printf("\nRelocation section '%s' at offset 0x%llx contains %llu entr%s:\n", r->nm,
               (unsigned long long)r->off, r->size / esz, r->size / esz == 1 ? "y" : "ies");
        if (is64) printf("    Offset             Info             Type               Symbol's Value  Symbol's Name%s\n", r->type == 4 ? " + Addend" : "");
        else printf(" Offset     Info    Type                Sym. Value  Symbol's Name%s\n", r->type == 4 ? " + Addend" : "");
        for (k = 0; k + esz <= r->size; k += esz) {
            const unsigned char *e = f + r->off + k;
            unsigned long long off = is64 ? rd(e, 8) : rd(e, 4), inf = is64 ? rd(e + 8, 8) : rd(e + 4, 4);
            long long add = r->type == 4 ? (long long)(is64 ? rd(e + 16, 8) : rd(e + 8, 4)) : 0;
            unsigned sym = is64 ? (unsigned)(inf >> 32) : (unsigned)(inf >> 8), t = is64 ? (unsigned)inf : (unsigned)(inf & 0xff);
            unsigned long long sv = 0;
            const char *name = "";
            if (!is64 && r->type == 4) add = (long long)(int)add;
            if (sym && sy && st) {
                const unsigned char *se = f + sy->off + (unsigned long long)sym * symentsz;
                unsigned nm = (unsigned)rd(se, 4), info = is64 ? se[4] : se[12];
                unsigned shn = (unsigned)rd(se + (is64 ? 6 : 14), 2);
                sv = is64 ? rd(se + 8, 8) : rd(se + 4, 4);
                name = (const char *)f + st->off + nm;
                if ((info & 15) == 3 && shn < (unsigned)nsec) name = ss[shn].nm;
            }
            if (!sym && r->type != 4) {   /* REL without a symbol: the type ends the line */
                printf(is64 ? "%016llx  %016llx %-22s\n" : "%08llx  %08llx %-22s\n", off, inf, reltype((unsigned)m, t));
                continue;
            }
            if (is64) printf("%016llx  %016llx %-22s ", off, inf, reltype((unsigned)m, t));
            else printf("%08llx  %08llx %-22s ", off, inf, reltype((unsigned)m, t));
            if (sym) {
                printf(is64 ? "%016llx %s" : "%08llx   %s", sv, name);
                if (r->type == 4) printf(" %c %llx", add < 0 ? '-' : '+', (unsigned long long)(add < 0 ? -add : add));
            } else if (r->type == 4) printf("%*s%llx", is64 ? 19 : 12, "", (unsigned long long)add);
            printf("\n");
        }
    }
    if (!any) printf("\nThere are no relocations in this file.\n");
    return 0;
}

int main(int argc, char **argv)
{
    const char *in = NULL, *out = NULL, *base = strrchr(argv[0], '/');
    char *v;
    int i, as_strip;
    base = base ? base + 1 : argv[0];
    if (strstr(base, "objdump")) {
        int any = 0;
        prog = "objdump";
        for (i = 1; i < argc; i++) {
            if (!strcmp(argv[i], "-r") || !strcmp(argv[i], "--reloc")) any = 1;
            else if (argv[i][0] == '-') die("only -r:", argv[i]);
        }
        if (!any) die("only -r is there", NULL);
        for (i = 1; i < argc; i++) if (argv[i][0] != '-') objdump_r(argv[i]);
        return 0;
    }
    if (strstr(base, "readelf")) {
        int any = 0;
        prog = "readelf";
        for (i = 1; i < argc; i++) {
            if (!strcmp(argv[i], "-r") || !strcmp(argv[i], "--relocs") || !strcmp(argv[i], "-rW") || !strcmp(argv[i], "-Wr")) any = 1;
            else if (!strcmp(argv[i], "-W") || !strcmp(argv[i], "--wide")) ;
            else if (argv[i][0] == '-') die("only -r (and -W):", argv[i]);
        }
        if (!any) die("only -r is there", NULL);
        for (i = 1; i < argc; i++) if (argv[i][0] != '-') readelf_r(argv[i]);
        return 0;
    }
    as_strip = strstr(base, "strip") != NULL;
    if (as_strip) { prog = "strip"; o_strip_all = 1; }
    for (i = 1; i < argc; i++) {
        if (as_strip && (!strcmp(argv[i], "-g") || !strcmp(argv[i], "--strip-debug") || !strcmp(argv[i], "-d") || !strcmp(argv[i], "-S"))) { o_strip_all = 0; o_strip_debug = 1; continue; }
        if (as_strip && (!strcmp(argv[i], "-s") || !strcmp(argv[i], "--strip-all"))) { o_strip_all = 1; continue; }
        if (as_strip && (v = arg_value(argc, argv, &i, "-o"))) { out = v; continue; }
        char *a = argv[i];
        if ((v = arg_value(argc, argv, &i, "--remove-section")) || (v = arg_value(argc, argv, &i, "-R"))) remove_pat[nremove++] = v;
        else if ((v = arg_value(argc, argv, &i, "--only-section")) || (v = arg_value(argc, argv, &i, "-j"))) only_pat[nonly++] = v;
        else if ((v = arg_value(argc, argv, &i, "--output-target")) || (v = arg_value(argc, argv, &i, "-O"))) {
            if (!strcmp(v, "binary")) o_binary = 1;
            else if (strcmp(v, "elf64-x86-64") && strcmp(v, "elf32-i386")) die("unsupported output format", v);
        }
        else if ((v = arg_value(argc, argv, &i, "--input-target")) || (v = arg_value(argc, argv, &i, "-I")) ||
                 (v = arg_value(argc, argv, &i, "--binary-architecture")) || (v = arg_value(argc, argv, &i, "-B"))) ;
        else if ((v = arg_value(argc, argv, &i, "--set-section-flags"))) {
            char *eq = strchr(v, '=');
            if (eq && strstr(eq, "noload")) { *eq = 0; noload_pat[nnoload++] = v; }
        }
        else if ((v = arg_value(argc, argv, &i, "--strip-unneeded-symbol")) || (v = arg_value(argc, argv, &i, "--strip-symbol")) ||
                 (v = arg_value(argc, argv, &i, "-N"))) strip_pat[nstrip++] = v;
        else if ((v = arg_value(argc, argv, &i, "--prefix-symbols"))) prefix = v;
        else if ((v = arg_value(argc, argv, &i, "--dump-section"))) {
            if (!strchr(v, '=') || ndump >= 16) die("--dump-section wants NAME=FILE:", v);
            dump_pat[ndump++] = v;
        }
        else if (!strcmp(a, "-S") || !strcmp(a, "--strip-all")) o_strip_all = 1;
        else if (!strcmp(a, "-g") || !strcmp(a, "--strip-debug")) o_strip_debug = 1;
        else if (!strcmp(a, "-w") || !strcmp(a, "--wildcard")) o_wild = 1;
        else if (!strcmp(a, "-D") || !strcmp(a, "--enable-deterministic-archives") || !strcmp(a, "-p")) ;
        else if (a[0] == '-' && a[1]) die("unrecognized option", a);
        else if (!in) in = a;
        else if (!out) out = a;
        else die("too many file names:", a);
    }
    if (!in) die("usage: objcopy [OPTION...] IN [OUT]", NULL);
    if (!out) out = in;
    load(in);
    phnum = (int)rd(f + (is64 ? 56 : 44), 2);
    phoff = is64 ? rd(f + 32, 8) : rd(f + 28, 4);
    /* --dump-section NAME=FILE: the section's bytes as the input has them
       (Linux's modules.builtin.modinfo), before anything else is done */
    for (i = 0; i < ndump; i++) {
        char *eq = strchr(dump_pat[i], '='), *fn = eq + 1;
        int k, hit = 0;
        *eq = 0;
        for (k = 1; k < nsec; k++) {
            FILE *o;
            if (strcmp(ss[k].nm, dump_pat[i])) continue;
            hit = 1;
            if (ss[k].type == 8) die("can't dump section - it has no contents:", dump_pat[i]);
            o = fopen(fn, "wb");
            if (!o) die("cannot write", fn);
            if (ss[k].size && fwrite(f + ss[k].off, 1, (size_t)ss[k].size, o) != (size_t)ss[k].size) die("cannot write", fn);
            fclose(o);
            break;
        }
        if (!hit) die("can't dump section - it does not exist:", dump_pat[i]);
    }
    if (o_binary) {
        for (i = 1; i < nsec; i++) {
            if (nonly && !matches(only_pat, nonly, ss[i].nm, 1)) ss[i].keep = 0;
            if (matches(remove_pat, nremove, ss[i].nm, 1)) ss[i].keep = 0;
        }
        do_binary(out);
    } else do_elf(out);
    return 0;
}
