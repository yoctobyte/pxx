/* `sizeof ((uint32_t))` is a cast with no operand, an error. It is the
   half of autoconf's AC_CHECK_TYPE that must NOT compile; pxx accepted it,
   so configure decided uint32_t was no type and wrote clashing typedefs
   (gcc 4.7.4's libdecnumber gstdint.h). bug-c-a-cast-with-no-operand-was-accepted */
#include <stdint.h>
int main(void)
{
    if (sizeof ((uint32_t)))
        return 0;
    return 0;
}
