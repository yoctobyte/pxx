/* gelf.h -- the class-independent interface of libelf, as far as Linux's
   objtool uses it; here every GElf type is the ELF64 one. See libelf.c.
   feature-nodisx-linux-recipe */
#ifndef NODISX_GELF_H
#define NODISX_GELF_H
#include <libelf.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef Elf64_Half GElf_Half;
typedef Elf64_Word GElf_Word;
typedef Elf64_Sword GElf_Sword;
typedef Elf64_Xword GElf_Xword;
typedef Elf64_Sxword GElf_Sxword;
typedef Elf64_Addr GElf_Addr;
typedef Elf64_Off GElf_Off;
typedef Elf64_Ehdr GElf_Ehdr;
typedef Elf64_Shdr GElf_Shdr;
typedef Elf64_Phdr GElf_Phdr;
typedef Elf64_Sym GElf_Sym;
typedef Elf64_Rel GElf_Rel;
typedef Elf64_Rela GElf_Rela;
typedef Elf64_Dyn GElf_Dyn;
typedef Elf64_Versym GElf_Versym;
typedef Elf64_Nhdr GElf_Nhdr;

#define GELF_ST_BIND(v)        ELF64_ST_BIND(v)
#define GELF_ST_TYPE(v)        ELF64_ST_TYPE(v)
#define GELF_ST_INFO(b, t)     ELF64_ST_INFO(b, t)
#define GELF_ST_VISIBILITY(o)  ELF64_ST_VISIBILITY(o)
#define GELF_R_SYM(i)          ELF64_R_SYM(i)
#define GELF_R_TYPE(i)         ELF64_R_TYPE(i)
#define GELF_R_INFO(s, t)      ELF64_R_INFO(s, t)

int gelf_getclass(Elf *elf);
GElf_Ehdr *gelf_getehdr(Elf *elf, GElf_Ehdr *dst);
int gelf_update_ehdr(Elf *elf, GElf_Ehdr *src);
GElf_Shdr *gelf_getshdr(Elf_Scn *scn, GElf_Shdr *dst);
int gelf_update_shdr(Elf_Scn *scn, GElf_Shdr *src);
GElf_Sym *gelf_getsym(Elf_Data *data, int ndx, GElf_Sym *dst);
int gelf_update_sym(Elf_Data *data, int ndx, GElf_Sym *src);
GElf_Sym *gelf_getsymshndx(Elf_Data *symdata, Elf_Data *shndxdata, int ndx, GElf_Sym *sym, Elf32_Word *xshndx);
int gelf_update_symshndx(Elf_Data *symdata, Elf_Data *shndxdata, int ndx, GElf_Sym *src, Elf32_Word srcshndx);
GElf_Rela *gelf_getrela(Elf_Data *data, int ndx, GElf_Rela *dst);
int gelf_update_rela(Elf_Data *data, int ndx, GElf_Rela *src);
GElf_Rel *gelf_getrel(Elf_Data *data, int ndx, GElf_Rel *dst);
int gelf_update_rel(Elf_Data *data, int ndx, GElf_Rel *src);
size_t gelf_fsize(Elf *elf, Elf_Type type, size_t count, unsigned int version);

#ifdef __cplusplus
}
#endif
#endif
