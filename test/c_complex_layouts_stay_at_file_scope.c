/* pxx's _Complex layouts (crtl pxx/complex_types.h) are declared at file
   scope. They were pulled in at the first line that mentioned _Complex or
   __complex, wherever that line was: inside a struct a `double _Complex`
   member made the struct 80 bytes (gcc 24), and inside an enum an
   identifier merely containing __complex (MicroPython's MP_QSTR___complex__)
   broke the enum.
   bug-c-the-complex-layouts-were-pulled-into-the-middle-of-a-declaration */
#include <stdio.h>

#define QDEF(id, str) id,
enum {
    QDEF(MP_QSTR___bool__, "__bool__")
    QDEF(MP_QSTR___complex__, "__complex__")
    QDEF(MP_QSTR___contains__, "__contains__")
    MP_QSTR_last
};

struct holder {
    int k;
    double _Complex z;
    float _Complex w;
};

int main(void)
{
    struct holder h;
    h.k = 7;
    printf("enum %d %d %d\n", MP_QSTR___complex__, MP_QSTR___contains__, MP_QSTR_last);
    printf("sizeof %d k %d\n", (int)sizeof(struct holder), h.k);
    return 0;
}
