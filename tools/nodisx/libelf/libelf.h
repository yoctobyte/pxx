/* libelf.h -- the part of the libelf interface (elfutils' names and
   types) that Linux's objtool uses, for an on-site kernel build without
   elfutils. Own code, no elfutils code in it. ELF64 little-endian only;
   the data are the file's bytes, never translated. See libelf.c.
   feature-nodisx-linux-recipe */
#ifndef NODISX_LIBELF_H
#define NODISX_LIBELF_H
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <elf.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ELF_T_BYTE, ELF_T_ADDR, ELF_T_DYN, ELF_T_EHDR, ELF_T_HALF, ELF_T_OFF,
    ELF_T_PHDR, ELF_T_RELA, ELF_T_REL, ELF_T_SHDR, ELF_T_SWORD, ELF_T_SYM,
    ELF_T_WORD, ELF_T_XWORD, ELF_T_SXWORD, ELF_T_VDEF, ELF_T_VDAUX,
    ELF_T_VNEED, ELF_T_VNAUX, ELF_T_NHDR, ELF_T_SYMINFO, ELF_T_MOVE,
    ELF_T_LIB, ELF_T_GNUHASH, ELF_T_AUXV, ELF_T_CHDR, ELF_T_NHDR8,
    ELF_T_NUM
} Elf_Type;

typedef enum {
    ELF_C_NULL, ELF_C_READ, ELF_C_RDWR, ELF_C_WRITE, ELF_C_CLR, ELF_C_SET,
    ELF_C_FDDONE, ELF_C_FDREAD, ELF_C_READ_MMAP, ELF_C_RDWR_MMAP,
    ELF_C_WRITE_MMAP, ELF_C_READ_MMAP_PRIVATE, ELF_C_EMPTY, ELF_C_NUM
} Elf_Cmd;

typedef enum { ELF_K_NONE, ELF_K_AR, ELF_K_COFF, ELF_K_ELF, ELF_K_NUM } Elf_Kind;

#define ELF_F_DIRTY      0x1
#define ELF_F_LAYOUT     0x4
#define ELF_F_PERMISSIVE 0x8

typedef struct {
    void *d_buf;
    Elf_Type d_type;
    unsigned int d_version;
    size_t d_size;
    int64_t d_off;
    size_t d_align;
} Elf_Data;

typedef struct Elf Elf;
typedef struct Elf_Scn Elf_Scn;

unsigned int elf_version(unsigned int version);
Elf *elf_begin(int fd, Elf_Cmd cmd, Elf *ref);
int elf_end(Elf *elf);
Elf_Kind elf_kind(Elf *elf);
const char *elf_errmsg(int error);
int elf_errno(void);
Elf_Scn *elf_getscn(Elf *elf, size_t index);
Elf_Scn *elf_nextscn(Elf *elf, Elf_Scn *scn);
Elf_Scn *elf_newscn(Elf *elf);
size_t elf_ndxscn(Elf_Scn *scn);
Elf_Data *elf_getdata(Elf_Scn *scn, Elf_Data *data);
Elf_Data *elf_rawdata(Elf_Scn *scn, Elf_Data *data);
Elf_Data *elf_newdata(Elf_Scn *scn);
char *elf_strptr(Elf *elf, size_t section, size_t offset);
int elf_getshdrnum(Elf *elf, size_t *dst);
int elf_getshdrstrndx(Elf *elf, size_t *dst);
int elf_getshnum(Elf *elf, size_t *dst);
int elf_getshstrndx(Elf *elf, size_t *dst);
unsigned int elf_flagelf(Elf *elf, Elf_Cmd cmd, unsigned int flags);
unsigned int elf_flagdata(Elf_Data *data, Elf_Cmd cmd, unsigned int flags);
unsigned int elf_flagscn(Elf_Scn *scn, Elf_Cmd cmd, unsigned int flags);
unsigned int elf_flagshdr(Elf_Scn *scn, Elf_Cmd cmd, unsigned int flags);
int64_t elf_update(Elf *elf, Elf_Cmd cmd);
Elf64_Ehdr *elf64_getehdr(Elf *elf);
Elf64_Shdr *elf64_getshdr(Elf_Scn *scn);
int elf_getphdrnum(Elf *elf, size_t *dst);

#ifdef __cplusplus
}
#endif
#endif
