/* pxx --link --wrap=reg (ld's --wrap). This object DEFINES reg; its own call
   to reg (reg_twice) is not wrapped, as with ld. The caller object's
   reference to reg binds to __wrap_reg, and __wrap_reg's reference to
   __real_reg binds to this reg. feature-a-link-wrap */
int reg(int x) { return x + 1; }
int reg_twice(int x) { return reg(reg(x)); }
