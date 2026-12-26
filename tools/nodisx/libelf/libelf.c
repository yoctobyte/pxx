/* libelf.c -- enough of libelf for Linux's objtool, so that an on-site
   kernel build needs no elfutils. Own code, no elfutils code in it.

   An Elf is the whole file read into memory (ELF_C_READ*, ELF_C_RDWR);
   every section has a chain of Elf_Data, the first one the section's
   bytes in that copy (NOBITS: no buffer, d_size the section's size), more
   added by elf_newdata. elf_update lays the file out again as libelf does
   when the caller leaves the layout to it: the ELF header, the program
   headers if any, each section in index order at its sh_addralign, its
   data concatenated at each d_align (d_off and sh_size computed), then
   the section headers. ELF_C_WRITE writes that to the descriptor (which
   ELF_C_RDWR opened) from offset 0 and truncates it there. Extended
   section numbering (SHN_XINDEX) is read and written. ELF64 little-endian
   only, as objtool on x86_64 needs; the data are never translated.
   feature-nodisx-linux-recipe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "libelf.h"
#include "gelf.h"

typedef struct dnode {
    Elf_Data d;
    struct dnode *next;
} dnode;

struct Elf_Scn {
    size_t index;
    Elf64_Shdr shdr;
    dnode *data;
    Elf *elf;
};

struct Elf {
    int fd;
    Elf_Cmd cmd;
    unsigned char *img;
    size_t imglen;
    Elf64_Ehdr ehdr;
    Elf64_Phdr *phdr;
    size_t phnum;
    Elf_Scn **scn;
    size_t nscn, cap;
    size_t shstrndx;
};

static int err;
static const char *errs[] = {
    "no error", "out of memory", "not an ELF64 little-endian file", "invalid argument",
    "cannot read the file", "cannot write the file", "index out of range", "invalid section",
    "unknown ELF version"
};

static void *seterr(int e) { err = e; return NULL; }

unsigned int elf_version(unsigned int v) { return v == EV_NONE ? EV_CURRENT : (v == EV_CURRENT ? EV_CURRENT : EV_NONE); }

const char *elf_errmsg(int e)
{
    if (e == -1) e = err;
    if (e == 0) return NULL;
    if (e < 0 || e >= (int)(sizeof errs / sizeof errs[0])) return "unknown error";
    return errs[e];
}

int elf_errno(void) { int e = err; err = 0; return e; }

static Elf_Scn *addscn(Elf *e)
{
    Elf_Scn *s;
    if (e->nscn == e->cap) {
        e->cap = e->cap ? 2 * e->cap : 64;
        e->scn = realloc(e->scn, e->cap * sizeof(Elf_Scn *));
        if (!e->scn) return seterr(1);
    }
    s = calloc(1, sizeof(Elf_Scn));
    if (!s) return seterr(1);
    s->index = e->nscn;
    s->elf = e;
    e->scn[e->nscn++] = s;
    return s;
}

static dnode *adddata(Elf_Scn *s)
{
    dnode *n = calloc(1, sizeof(dnode)), **pp;
    if (!n) return seterr(1);
    n->d.d_type = ELF_T_BYTE;
    n->d.d_version = EV_CURRENT;
    n->d.d_align = 1;
    for (pp = &s->data; *pp; pp = &(*pp)->next) ;
    *pp = n;
    return n;
}

static Elf_Type type_of(const Elf64_Shdr *h)
{
    switch (h->sh_type) {
    case SHT_SYMTAB: case SHT_DYNSYM: return ELF_T_SYM;
    case SHT_RELA: return ELF_T_RELA;
    case SHT_REL: return ELF_T_REL;
    case SHT_SYMTAB_SHNDX: case SHT_GROUP: case SHT_HASH: return ELF_T_WORD;
    case SHT_DYNAMIC: return ELF_T_DYN;
    default: return ELF_T_BYTE;
    }
}

Elf *elf_begin(int fd, Elf_Cmd cmd, Elf *ref)
{
    Elf *e;
    struct stat st;
    size_t got = 0, i, nsec, shstr;
    (void)ref;
    if (cmd == ELF_C_NULL) return NULL;
    e = calloc(1, sizeof(Elf));
    if (!e) return seterr(1);
    e->fd = fd;
    e->cmd = cmd;
    if (cmd == ELF_C_WRITE || cmd == ELF_C_WRITE_MMAP) return e;
    if (fstat(fd, &st) != 0) { free(e); return seterr(4); }
    e->imglen = (size_t)st.st_size;
    e->img = malloc(e->imglen + 1);
    if (!e->img) { free(e); return seterr(1); }
    if (lseek(fd, 0, SEEK_SET) < 0) { free(e->img); free(e); return seterr(4); }
    while (got < e->imglen) {
        ssize_t r = read(fd, e->img + got, e->imglen - got);
        if (r <= 0) { free(e->img); free(e); return seterr(4); }
        got += (size_t)r;
    }
    if (e->imglen < sizeof(Elf64_Ehdr) || memcmp(e->img, ELFMAG, SELFMAG) != 0 ||
        e->img[EI_CLASS] != ELFCLASS64 || e->img[EI_DATA] != ELFDATA2LSB) {
        free(e->img); free(e); return seterr(2);
    }
    memcpy(&e->ehdr, e->img, sizeof(Elf64_Ehdr));
    if (e->ehdr.e_phnum && e->ehdr.e_phoff + (size_t)e->ehdr.e_phnum * sizeof(Elf64_Phdr) <= e->imglen) {
        e->phnum = e->ehdr.e_phnum;
        e->phdr = malloc(e->phnum * sizeof(Elf64_Phdr));
        memcpy(e->phdr, e->img + e->ehdr.e_phoff, e->phnum * sizeof(Elf64_Phdr));
    }
    nsec = e->ehdr.e_shnum;
    shstr = e->ehdr.e_shstrndx;
    if (e->ehdr.e_shoff) {
        Elf64_Shdr h0;
        if (e->ehdr.e_shoff + sizeof h0 > e->imglen) { free(e->img); free(e); return seterr(2); }
        memcpy(&h0, e->img + e->ehdr.e_shoff, sizeof h0);
        if (nsec == 0) nsec = (size_t)h0.sh_size;
        if (shstr == SHN_XINDEX) shstr = h0.sh_link;
    }
    if (e->ehdr.e_shoff + nsec * sizeof(Elf64_Shdr) > e->imglen) { free(e->img); free(e); return seterr(2); }
    e->shstrndx = shstr;
    for (i = 0; i < nsec; i++) {
        Elf_Scn *s = addscn(e);
        dnode *d;
        if (!s) return NULL;
        memcpy(&s->shdr, e->img + e->ehdr.e_shoff + i * sizeof(Elf64_Shdr), sizeof(Elf64_Shdr));
        if (i == 0) continue;
        d = adddata(s);
        if (!d) return NULL;
        d->d.d_type = type_of(&s->shdr);
        d->d.d_size = (size_t)s->shdr.sh_size;
        d->d.d_align = s->shdr.sh_addralign ? (size_t)s->shdr.sh_addralign : 1;
        if (s->shdr.sh_type != SHT_NOBITS) {
            if (s->shdr.sh_offset + s->shdr.sh_size > e->imglen) { free(e->img); free(e); return seterr(2); }
            d->d.d_buf = e->img + s->shdr.sh_offset;
        }
    }
    return e;
}

int elf_end(Elf *e)
{
    size_t i;
    if (!e) return 0;
    for (i = 0; i < e->nscn; i++) {
        dnode *d = e->scn[i]->data, *n;
        for (; d; d = n) { n = d->next; free(d); }
        free(e->scn[i]);
    }
    free(e->scn);
    free(e->phdr);
    free(e->img);
    free(e);
    return 0;
}

Elf_Kind elf_kind(Elf *e) { return e ? ELF_K_ELF : ELF_K_NONE; }

Elf_Scn *elf_getscn(Elf *e, size_t idx)
{
    if (!e) return seterr(3);
    if (idx >= e->nscn) return seterr(6);
    return e->scn[idx];
}

Elf_Scn *elf_nextscn(Elf *e, Elf_Scn *s)
{
    size_t i = s ? s->index + 1 : 1;
    if (!e || i >= e->nscn) return NULL;
    return e->scn[i];
}

Elf_Scn *elf_newscn(Elf *e)
{
    if (!e) return seterr(3);
    if (e->nscn == 0 && !addscn(e)) return NULL;     /* the null section */
    return addscn(e);
}

size_t elf_ndxscn(Elf_Scn *s) { return s ? s->index : SHN_UNDEF; }

Elf_Data *elf_getdata(Elf_Scn *s, Elf_Data *d)
{
    dnode *n;
    if (!s) return seterr(3);
    if (!d) return s->data ? &s->data->d : NULL;
    for (n = s->data; n; n = n->next)
        if (&n->d == d) return n->next ? &n->next->d : NULL;
    return seterr(3);
}

Elf_Data *elf_rawdata(Elf_Scn *s, Elf_Data *d) { return elf_getdata(s, d); }

Elf_Data *elf_newdata(Elf_Scn *s)
{
    dnode *n;
    if (!s || s->index == 0) return seterr(3);
    n = adddata(s);
    return n ? &n->d : NULL;
}

/* the offset of each data block, as elf_update lays them out */
static size_t layout_data(Elf_Scn *s)
{
    dnode *n;
    size_t pos = 0;
    for (n = s->data; n; n = n->next) {
        size_t a = n->d.d_align ? n->d.d_align : 1;
        pos = (pos + a - 1) / a * a;
        n->d.d_off = (int64_t)pos;
        pos += n->d.d_size;
    }
    return pos;
}

char *elf_strptr(Elf *e, size_t sec, size_t off)
{
    Elf_Scn *s;
    dnode *n;
    if (!e || sec >= e->nscn) return seterr(6);
    s = e->scn[sec];
    if (s->shdr.sh_type != SHT_STRTAB) return seterr(7);
    layout_data(s);
    for (n = s->data; n; n = n->next)
        if (n->d.d_buf && off >= (size_t)n->d.d_off && off < (size_t)n->d.d_off + n->d.d_size)
            return (char *)n->d.d_buf + (off - (size_t)n->d.d_off);
    return seterr(6);
}

int elf_getshdrnum(Elf *e, size_t *dst) { if (!e || !dst) return -1; *dst = e->nscn; return 0; }
int elf_getshnum(Elf *e, size_t *dst) { return elf_getshdrnum(e, dst); }
int elf_getshdrstrndx(Elf *e, size_t *dst)
{
    if (!e || !dst) return -1;
    *dst = e->ehdr.e_shstrndx == SHN_XINDEX || e->ehdr.e_shstrndx == e->shstrndx ? e->shstrndx : e->ehdr.e_shstrndx;
    return 0;
}
int elf_getshstrndx(Elf *e, size_t *dst) { return elf_getshdrstrndx(e, dst); }
int elf_getphdrnum(Elf *e, size_t *dst) { if (!e || !dst) return -1; *dst = e->phnum; return 0; }

unsigned int elf_flagelf(Elf *e, Elf_Cmd c, unsigned int f) { (void)e; (void)c; return f; }
unsigned int elf_flagdata(Elf_Data *d, Elf_Cmd c, unsigned int f) { (void)d; (void)c; return f; }
unsigned int elf_flagscn(Elf_Scn *s, Elf_Cmd c, unsigned int f) { (void)s; (void)c; return f; }
unsigned int elf_flagshdr(Elf_Scn *s, Elf_Cmd c, unsigned int f) { (void)s; (void)c; return f; }

Elf64_Ehdr *elf64_getehdr(Elf *e) { return e ? &e->ehdr : seterr(3); }
Elf64_Shdr *elf64_getshdr(Elf_Scn *s) { return s ? &s->shdr : seterr(3); }

static int writeall(int fd, const unsigned char *b, size_t n)
{
    while (n) {
        ssize_t w = write(fd, b, n);
        if (w <= 0) return -1;
        b += w; n -= (size_t)w;
    }
    return 0;
}

int64_t elf_update(Elf *e, Elf_Cmd cmd)
{
    size_t i, off, shstr;
    unsigned char *b;
    if (!e) { err = 3; return -1; }
    elf_getshdrstrndx(e, &shstr);
    off = sizeof(Elf64_Ehdr);
    if (e->phnum) { e->ehdr.e_phoff = off; off += e->phnum * sizeof(Elf64_Phdr); }
    else e->ehdr.e_phoff = 0;
    for (i = 1; i < e->nscn; i++) {
        Elf_Scn *s = e->scn[i];
        size_t a = s->shdr.sh_addralign ? (size_t)s->shdr.sh_addralign : 1, sz = layout_data(s);
        if (s->shdr.sh_type == SHT_NOBITS) {
            off = (off + a - 1) / a * a;
            s->shdr.sh_offset = off;
            continue;
        }
        s->shdr.sh_size = sz;
        off = (off + a - 1) / a * a;
        s->shdr.sh_offset = off;
        off += sz;
    }
    off = (off + 7) / 8 * 8;
    e->ehdr.e_shoff = e->nscn ? off : 0;
    e->ehdr.e_shentsize = sizeof(Elf64_Shdr);
    e->ehdr.e_phentsize = e->phnum ? sizeof(Elf64_Phdr) : 0;
    e->ehdr.e_phnum = (Elf64_Half)e->phnum;
    if (e->nscn >= SHN_LORESERVE) { e->ehdr.e_shnum = 0; if (e->nscn) e->scn[0]->shdr.sh_size = e->nscn; }
    else { e->ehdr.e_shnum = (Elf64_Half)e->nscn; if (e->nscn) e->scn[0]->shdr.sh_size = 0; }
    if (shstr >= SHN_LORESERVE) { e->ehdr.e_shstrndx = SHN_XINDEX; if (e->nscn) e->scn[0]->shdr.sh_link = (Elf64_Word)shstr; }
    else { e->ehdr.e_shstrndx = (Elf64_Half)shstr; if (e->nscn) e->scn[0]->shdr.sh_link = 0; }
    e->shstrndx = shstr;
    off += e->nscn * sizeof(Elf64_Shdr);
    if (cmd != ELF_C_WRITE && cmd != ELF_C_WRITE_MMAP) return (int64_t)off;
    b = calloc(off ? off : 1, 1);
    if (!b) { err = 1; return -1; }
    memcpy(b, &e->ehdr, sizeof(Elf64_Ehdr));
    if (e->phnum) memcpy(b + e->ehdr.e_phoff, e->phdr, e->phnum * sizeof(Elf64_Phdr));
    for (i = 1; i < e->nscn; i++) {
        Elf_Scn *s = e->scn[i];
        dnode *n;
        if (s->shdr.sh_type == SHT_NOBITS) continue;
        for (n = s->data; n; n = n->next)
            if (n->d.d_buf && n->d.d_size) memcpy(b + s->shdr.sh_offset + (size_t)n->d.d_off, n->d.d_buf, n->d.d_size);
    }
    for (i = 0; i < e->nscn; i++)
        memcpy(b + e->ehdr.e_shoff + i * sizeof(Elf64_Shdr), &e->scn[i]->shdr, sizeof(Elf64_Shdr));
    if (lseek(e->fd, 0, SEEK_SET) < 0 || writeall(e->fd, b, off) != 0 || ftruncate(e->fd, (off_t)off) != 0) {
        free(b); err = 5; return -1;
    }
    free(b);
    return (int64_t)off;
}

int gelf_getclass(Elf *e) { return e ? ELFCLASS64 : ELFCLASSNONE; }

GElf_Ehdr *gelf_getehdr(Elf *e, GElf_Ehdr *dst)
{
    if (!e || !dst) return seterr(3);
    *dst = e->ehdr;
    return dst;
}

int gelf_update_ehdr(Elf *e, GElf_Ehdr *src) { if (!e || !src) return 0; e->ehdr = *src; return 1; }

GElf_Shdr *gelf_getshdr(Elf_Scn *s, GElf_Shdr *dst)
{
    if (!s || !dst) return seterr(3);
    *dst = s->shdr;
    return dst;
}

int gelf_update_shdr(Elf_Scn *s, GElf_Shdr *src) { if (!s || !src) return 0; s->shdr = *src; return 1; }

#define GET(T, data, ndx, dst) \
    do { if (!(data) || !(dst) || (ndx) < 0 || ((size_t)(ndx) + 1) * sizeof(T) > (data)->d_size || !(data)->d_buf) return seterr(6); \
         memcpy((dst), (char *)(data)->d_buf + (size_t)(ndx) * sizeof(T), sizeof(T)); return (dst); } while (0)
#define PUT(T, data, ndx, src) \
    do { if (!(data) || !(src) || (ndx) < 0 || ((size_t)(ndx) + 1) * sizeof(T) > (data)->d_size || !(data)->d_buf) { err = 6; return 0; } \
         memcpy((char *)(data)->d_buf + (size_t)(ndx) * sizeof(T), (src), sizeof(T)); return 1; } while (0)

GElf_Sym *gelf_getsym(Elf_Data *d, int ndx, GElf_Sym *dst) { GET(Elf64_Sym, d, ndx, dst); }
int gelf_update_sym(Elf_Data *d, int ndx, GElf_Sym *src) { PUT(Elf64_Sym, d, ndx, src); }
GElf_Rela *gelf_getrela(Elf_Data *d, int ndx, GElf_Rela *dst) { GET(Elf64_Rela, d, ndx, dst); }
int gelf_update_rela(Elf_Data *d, int ndx, GElf_Rela *src) { PUT(Elf64_Rela, d, ndx, src); }
GElf_Rel *gelf_getrel(Elf_Data *d, int ndx, GElf_Rel *dst) { GET(Elf64_Rel, d, ndx, dst); }
int gelf_update_rel(Elf_Data *d, int ndx, GElf_Rel *src) { PUT(Elf64_Rel, d, ndx, src); }

GElf_Sym *gelf_getsymshndx(Elf_Data *sd, Elf_Data *xd, int ndx, GElf_Sym *sym, Elf32_Word *xshndx)
{
    if (!gelf_getsym(sd, ndx, sym)) return NULL;
    if (xshndx) {
        *xshndx = 0;
        if (xd && xd->d_buf && ((size_t)ndx + 1) * 4 <= xd->d_size)
            memcpy(xshndx, (char *)xd->d_buf + (size_t)ndx * 4, 4);
    }
    return sym;
}

int gelf_update_symshndx(Elf_Data *sd, Elf_Data *xd, int ndx, GElf_Sym *src, Elf32_Word x)
{
    if (!gelf_update_sym(sd, ndx, src)) return 0;
    if (xd) {
        if (!xd->d_buf || ((size_t)ndx + 1) * 4 > xd->d_size) { err = 6; return 0; }
        memcpy((char *)xd->d_buf + (size_t)ndx * 4, &x, 4);
    }
    return 1;
}

size_t gelf_fsize(Elf *e, Elf_Type t, size_t count, unsigned int v)
{
    static const size_t sz[ELF_T_NUM] = {
        1, 8, sizeof(Elf64_Dyn), sizeof(Elf64_Ehdr), 2, 8, sizeof(Elf64_Phdr), sizeof(Elf64_Rela),
        sizeof(Elf64_Rel), sizeof(Elf64_Shdr), 4, sizeof(Elf64_Sym), 4, 8, 8 };
    (void)e; (void)v;
    if ((int)t < 0 || t >= ELF_T_NUM || !sz[t]) return 0;
    return sz[t] * count;
}
