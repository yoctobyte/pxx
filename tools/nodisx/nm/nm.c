/* nm.c -- a small `nm` for on-site builds without binutils: what Linux
   6.18's build asks of it (System.map's `nm -n`, kallsyms' `nm -S`,
   boot/zoffset.h and voffset.h from `nm FILE | sed`, realmode's pasyms).
   Written for pxx, no binutils code in it; compiled by pxx.

     nm [-n|-v] [-p] [-r] [-S] [-g] [-u] [--defined-only] FILE...

   ELF32 and ELF64 little-endian objects, executables and shared objects;
   archives (each member as `\nMEMBER:`). The symbol letters are GNU nm's:
   U undefined, w/v weak undefined (v an object), W/V weak defined, A
   absolute, C common, i an ifunc, u a unique global, and by the symbol's
   section B (NOBITS), T (code), D (writable), R (read-only), N (.debug*),
   n (other non-allocated), lower case for a local. Section and file
   symbols are left out, as nm leaves them. The default order is by name
   (bytes, as LC_ALL=C), -n by address then name; -p keeps the table's
   order, -r reverses. -S prints a symbol's size after its address when it
   has one. feature-nodisx-linux-recipe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    unsigned long long value, size;
    int letter, undef, seq;
} nsym;

static int o_num, o_nosort, o_rev, o_size, o_ext, o_undef, o_def;
static int is64;
static nsym *syms;
static int nsyms, capsyms;

static unsigned long long rd(const unsigned char *p, int n)
{
    unsigned long long v = 0;
    int i;
    for (i = n - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

static int cmp_name(const void *a, const void *b)
{
    const nsym *x = a, *y = b;
    int c = strcmp(x->name, y->name);
    if (c) return c;
    return x->seq - y->seq;
}

static int cmp_num(const void *a, const void *b)
{
    const nsym *x = a, *y = b;
    /* undefined symbols first, as GNU nm -n puts them */
    if (x->undef != y->undef) return y->undef - x->undef;
    if (x->value != y->value) return x->value < y->value ? -1 : 1;
    return cmp_name(a, b);
}

static int cmp_seq(const void *a, const void *b)
{
    return ((const nsym *)a)->seq - ((const nsym *)b)->seq;
}

/* the letter for a defined symbol by its section */
static int sec_letter(const unsigned char *f, unsigned long long shoff, int shentsize, int shndx,
                      const char *shstr, unsigned long long shstrsz)
{
    const unsigned char *sh = f + shoff + (unsigned long long)shndx * shentsize;
    unsigned type = (unsigned)rd(sh + 4, 4);
    unsigned long long flags = is64 ? rd(sh + 8, 8) : rd(sh + 8, 4);
    unsigned nameoff = (unsigned)rd(sh, 4);
    const char *nm = nameoff < shstrsz ? shstr + nameoff : "";
    if (flags & 2) {                               /* SHF_ALLOC */
        if (type == 8) return 'b';                 /* SHT_NOBITS */
        if (flags & 4) return 't';                 /* SHF_EXECINSTR */
        if (flags & 1) return 'd';                 /* SHF_WRITE */
        return 'r';
    }
    if (strncmp(nm, ".debug", 6) == 0) return 'N';
    return 'n';
}

static int nm_elf(const char *path, const unsigned char *f, unsigned long long len, int many, const char *member)
{
    unsigned long long shoff, symoff = 0, symsz = 0, symentsz, stroff = 0, strsz = 0, shstroff, shstrsz;
    int shnum, shentsize, shstrndx, i, k, found = 0;
    const char *shstr;
    if (len < 52 || memcmp(f, "\177ELF", 4) != 0) {
        fflush(stdout);
        fprintf(stderr, "nm: %s%s%s: file format not recognized\n", path, member ? ":" : "", member ? member : "");
        return 1;
    }
    is64 = f[4] == 2;
    if (f[5] != 1) { fprintf(stderr, "nm: %s: only little-endian ELF\n", path); return 1; }
    if (is64) { shoff = rd(f + 40, 8); shentsize = (int)rd(f + 58, 2); shnum = (int)rd(f + 60, 2); shstrndx = (int)rd(f + 62, 2); }
    else { shoff = rd(f + 32, 4); shentsize = (int)rd(f + 46, 2); shnum = (int)rd(f + 48, 2); shstrndx = (int)rd(f + 50, 2); }
    if (shnum == 0 && shoff) shnum = (int)rd(f + shoff + (is64 ? 32 : 20), is64 ? 8 : 4);
    if (shstrndx == 0xffff && shoff) shstrndx = (int)rd(f + shoff + (is64 ? 40 : 24), 4);
    if (shoff + (unsigned long long)shnum * shentsize > len) { fprintf(stderr, "nm: %s: truncated\n", path); return 1; }
    { const unsigned char *s = f + shoff + (unsigned long long)shstrndx * shentsize;
      shstroff = is64 ? rd(s + 24, 8) : rd(s + 16, 4); shstrsz = is64 ? rd(s + 32, 8) : rd(s + 20, 4); }
    shstr = (const char *)f + shstroff;
    /* .symtab only: a stripped object has "no symbols", as GNU nm says */
    for (k = 0; k < 1 && !found; k++)
        for (i = 0; i < shnum; i++) {
            const unsigned char *s = f + shoff + (unsigned long long)i * shentsize;
            unsigned type = (unsigned)rd(s + 4, 4);
            if (type == (k == 0 ? 2u : 11u)) {
                const unsigned char *ls;
                int link = (int)rd(s + (is64 ? 40 : 24), 4);
                symoff = is64 ? rd(s + 24, 8) : rd(s + 16, 4);
                symsz = is64 ? rd(s + 32, 8) : rd(s + 20, 4);
                ls = f + shoff + (unsigned long long)link * shentsize;
                stroff = is64 ? rd(ls + 24, 8) : rd(ls + 16, 4);
                strsz = is64 ? rd(ls + 32, 8) : rd(ls + 20, 4);
                found = 1;
                break;
            }
        }
    if (many) printf("\n%s:\n", member ? member : path);
    if (!found) { fflush(stdout); fprintf(stderr, "nm: %s: no symbols\n", member ? member : path); return 0; }
    symentsz = is64 ? 24 : 16;
    nsyms = 0;
    for (i = 1; (unsigned long long)i * symentsz < symsz; i++) {
        const unsigned char *s = f + symoff + (unsigned long long)i * symentsz;
        unsigned name, shndx, info, bind, type;
        unsigned long long value, size;
        int letter, undef = 0;
        if (is64) { name = (unsigned)rd(s, 4); info = s[4]; shndx = (unsigned)rd(s + 6, 2); value = rd(s + 8, 8); size = rd(s + 16, 8); }
        else { name = (unsigned)rd(s, 4); value = rd(s + 4, 4); size = rd(s + 8, 4); info = s[12]; shndx = (unsigned)rd(s + 14, 2); }
        bind = info >> 4; type = info & 15;
        if (type == 3 || type == 4) continue;      /* STT_SECTION, STT_FILE */
        if (name >= strsz || ((const char *)f)[stroff + name] == 0) continue;
        if (shndx == 0) {
            undef = 1;
            letter = bind == 2 ? (type == 1 ? 'v' : 'w') : 'U';
        } else if (bind == 10) letter = 'u';     /* STB_GNU_UNIQUE */
        else if (type == 10) letter = 'i';       /* STT_GNU_IFUNC */
        else if (bind == 2) letter = type == 1 ? 'V' : 'W';
        else {
            if (shndx == 0xfff1) letter = 'a';
            else if (shndx == 0xfff2) letter = 'c';
            else if ((int)shndx < shnum) letter = sec_letter(f, shoff, shentsize, (int)shndx, shstr, shstrsz);
            else letter = '?';
            if (bind == 1 && letter != '?') letter = letter - 'a' + 'A';
        }
        if (o_undef && !undef) continue;
        if (o_def && undef) continue;
        if (o_ext && bind == 0) continue;
        if (nsyms == capsyms) { capsyms = capsyms ? 2 * capsyms : 1024; syms = realloc(syms, sizeof(nsym) * capsyms); }
        syms[nsyms].name = (const char *)f + stroff + name;
        syms[nsyms].value = value;
        syms[nsyms].size = size;
        syms[nsyms].letter = letter;
        syms[nsyms].undef = undef;
        syms[nsyms].seq = nsyms;
        nsyms++;
    }
    if (o_nosort) qsort(syms, nsyms, sizeof(nsym), cmp_seq);
    else qsort(syms, nsyms, sizeof(nsym), o_num ? cmp_num : cmp_name);
    for (k = 0; k < nsyms; k++) {
        nsym *s = &syms[o_rev ? nsyms - 1 - k : k];
        int w = is64 ? 16 : 8;
        if (s->undef) printf("%*s %c %s\n", w, "", s->letter, s->name);
        else if (o_size && s->size && s->letter != 'c' && s->letter != 'C')
            printf("%0*llx %0*llx %c %s\n", w, s->value, w, s->size, s->letter, s->name);
        else if (o_size && (s->letter == 'c' || s->letter == 'C'))
            printf("%0*llx %0*llx %c %s\n", w, s->value, w, s->size, s->letter, s->name);
        else printf("%0*llx %c %s\n", w, s->value, s->letter, s->name);
    }
    return 0;
}

static unsigned char *readall(const char *path, unsigned long long *len)
{
    FILE *fp = fopen(path, "rb");
    unsigned char *b;
    long n;
    if (!fp) { fprintf(stderr, "nm: '%s': No such file\n", path); return NULL; }
    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    b = malloc(n > 0 ? (size_t)n : 1);
    if (n > 0 && fread(b, 1, (size_t)n, fp) != (size_t)n) { fclose(fp); free(b); fprintf(stderr, "nm: %s: read error\n", path); return NULL; }
    fclose(fp);
    *len = (unsigned long long)n;
    return b;
}

static int nm_file(const char *path, int many)
{
    unsigned long long len, off;
    unsigned char *f = readall(path, &len);
    const char *longnames = NULL;
    int rc = 0;
    if (!f) return 1;
    if (len >= 8 && memcmp(f, "!<arch>\n", 8) == 0) {
        off = 8;
        while (off + 60 <= len) {
            char name[256];
            unsigned long long sz = strtoull((const char *)f + off + 48, NULL, 10);
            const unsigned char *h = f + off;
            int n = 0;
            if (h[0] == '/' && (h[1] == ' ' || h[1] == '/')) {
                if (h[1] == '/') longnames = (const char *)f + off + 60;
            } else {
                if (h[0] == '/' && longnames) {
                    const char *p = longnames + atoi((const char *)h + 1);
                    while (p[n] && p[n] != '/' && p[n] != '\n' && n < 255) { name[n] = p[n]; n++; }
                } else
                    while (n < 16 && h[n] != '/' && h[n] != ' ') { name[n] = (char)h[n]; n++; }
                name[n] = 0;
                rc |= nm_elf(path, f + off + 60, sz, 1, name);
            }
            off += 60 + sz + (sz & 1);
        }
        return rc;
    }
    return nm_elf(path, f, len, many, NULL);
}

int main(int argc, char **argv)
{
    int i, nfiles = 0, rc = 0;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] == '-' && a[1] == '-') {
            if (!strcmp(a, "--numeric-sort")) o_num = 1;
            else if (!strcmp(a, "--no-sort")) o_nosort = 1;
            else if (!strcmp(a, "--reverse-sort")) o_rev = 1;
            else if (!strcmp(a, "--print-size")) o_size = 1;
            else if (!strcmp(a, "--extern-only")) o_ext = 1;
            else if (!strcmp(a, "--undefined-only")) o_undef = 1;
            else if (!strcmp(a, "--defined-only")) o_def = 1;
            else if (!strcmp(a, "--")) { i++; break; }
            else { fprintf(stderr, "nm: unrecognized option '%s'\n", a); return 1; }
        } else if (a[0] == '-' && a[1]) {
            const char *p;
            for (p = a + 1; *p; p++)
                switch (*p) {
                case 'n': case 'v': o_num = 1; break;
                case 'p': o_nosort = 1; break;
                case 'r': o_rev = 1; break;
                case 'S': o_size = 1; break;
                case 'g': o_ext = 1; break;
                case 'u': o_undef = 1; break;
                case 'B': break;
                default: fprintf(stderr, "nm: invalid option -- '%c'\n", *p); return 1;
                }
        } else nfiles++;
    }
    if (nfiles == 0) return nm_file("a.out", 0);
    for (i = 1; i < argc; i++)
        if (argv[i][0] != '-' || !argv[i][1]) rc |= nm_file(argv[i], nfiles > 1);
    return rc;
}
