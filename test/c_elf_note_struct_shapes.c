/* Linux's ELFNOTE (include/linux/elfnote.h, init/version.c's BUILD_SALT):
   - `typeof("ab")` is char[3], not a pointer;
   - `aligned(sizeof(Elf32_Word))`: the attribute text arrives lowercased,
     the typedef is found regardless of case (it fell back to 16);
   - a typeof(array) member LAST in an anonymous struct made the variable
     after `}` an array of three structs (sizeof 24 for 8). */
#include <stdio.h>
typedef unsigned int Elf32_Word;
struct elf32_note { Elf32_Word n_namesz, n_descsz, n_type; };
static const struct {
    struct elf32_note _nhdr;
    unsigned char _name[sizeof("Linux")] __attribute__((aligned(sizeof(Elf32_Word))));
    typeof("ab") _desc __attribute__((aligned(sizeof(Elf32_Word))));
} note __attribute__((__used__)) __attribute__((section(".note.Linux"), aligned(sizeof(Elf32_Word)), unused)) = {
    { sizeof("Linux"), sizeof("ab"), 0x100 }, "Linux", "ab"
};
static char arr[3];
static struct { int h; typeof(arr) d; } v = { 1, "xy" };
struct al { char c; int x __attribute__((aligned(sizeof(Elf32_Word)))); };
int main(void)
{
    typeof("xyz") loc = "xyz";
    printf("%zu %u %u %s %s | %zu %s | %zu %zu %zu\n", sizeof(note), note._nhdr.n_namesz,
           note._nhdr.n_descsz, note._name, note._desc, sizeof(v), v.d, sizeof(loc),
           sizeof(struct al), __builtin_offsetof(struct al, x));
    return 0;
}
