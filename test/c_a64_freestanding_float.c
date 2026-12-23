/* aarch64 --freestanding refuses float arithmetic (-mgeneral-regs-only). */
double half(double x) { return x / 2.0; }
