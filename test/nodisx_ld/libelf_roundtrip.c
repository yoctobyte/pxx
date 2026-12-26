/* libelf_roundtrip.c: tools/nodisx/libelf as objtool uses it. Opens an
   object ELF_C_RDWR, reads each section's name, adds a section `.nodisx`
   (its name appended to .shstrtab with elf_newdata, its bytes in a new
   data block), and writes the file back with elf_update. The object must
   then still link and run, with the new section in it.
   feature-nodisx-linux-recipe */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <gelf.h>

int main(int argc, char **argv)
{
    int fd, n = 0;
    Elf *e;
    Elf_Scn *s = NULL, *ns, *shs;
    Elf_Data *d;
    GElf_Shdr sh, shh;
    size_t shstrndx, nsec;
    static char name[] = ".nodisx";
    static char bytes[] = "hello from libelf";
    if (argc != 2) return 2;
    elf_version(EV_CURRENT);
    fd = open(argv[1], O_RDWR);
    e = elf_begin(fd, ELF_C_RDWR, NULL);
    if (!e) { printf("elf_begin: %s\n", elf_errmsg(-1)); return 1; }
    if (elf_getshdrnum(e, &nsec) || elf_getshdrstrndx(e, &shstrndx)) return 1;
    while ((s = elf_nextscn(e, s)) != NULL) {
        gelf_getshdr(s, &sh);
        if (elf_strptr(e, shstrndx, sh.sh_name)) n++;
    }
    printf("sections %d of %d named\n", n, (int)nsec - 1);
    /* the name, appended to .shstrtab */
    shs = elf_getscn(e, shstrndx);
    gelf_getshdr(shs, &shh);
    d = elf_newdata(shs);
    d->d_buf = name; d->d_size = sizeof name; d->d_align = 1;
    /* the section */
    ns = elf_newscn(e);
    d = elf_newdata(ns);
    d->d_buf = bytes; d->d_size = sizeof bytes; d->d_align = 1;
    gelf_getshdr(ns, &sh);
    sh.sh_name = (GElf_Word)shh.sh_size;
    sh.sh_type = SHT_PROGBITS;
    sh.sh_addralign = 1;
    sh.sh_size = sizeof bytes;
    gelf_update_shdr(ns, &sh);
    shh.sh_size += sizeof name;
    gelf_update_shdr(shs, &shh);
    printf("new name: %s\n", elf_strptr(e, shstrndx, sh.sh_name));
    elf_flagelf(e, ELF_C_SET, ELF_F_DIRTY);
    if (elf_update(e, ELF_C_WRITE) < 0) { printf("elf_update: %s\n", elf_errmsg(-1)); return 1; }
    elf_end(e);
    close(fd);
    return 0;
}
