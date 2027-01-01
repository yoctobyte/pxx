/* the layout differs from gcc's (13 bytes there): said, not silent */
struct s { int p; unsigned a:5; unsigned char b:2; unsigned long long c:60; } __attribute__((packed)) x;
int main(void) { x.c = 5; return (int)x.c - 5; }
