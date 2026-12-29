/* Many inline-asm statements in one function, their bytes (strings
   jumped over) adding up past 10 KB. The constant-local fold walked each
   asm node's byte offset and length as if they were child nodes: once
   those numbers named real nodes, the walk visited them over and over,
   and this file took over 30 s and 5 GB (Linux's devicetable-offsets.c with
   pxx's kbuild records, 16 GB). Fixed, it compiles in about a second.
   The 40 small functions first put the node numbers where the asm byte
   offsets land.
   bug-c-const-local-fold-walks-an-asm-nodes-byte-span-as-children */
#include <stddef.h>
#include <stdio.h>
struct rec {
    long f0;
    long f1;
    long f2;
    long f3;
    long f4;
    long f5;
    long f6;
    long f7;
    long f8;
    long f9;
    long f10;
    long f11;
    long f12;
    long f13;
    long f14;
    long f15;
    long f16;
    long f17;
    long f18;
    long f19;
    long f20;
    long f21;
    long f22;
    long f23;
    long f24;
    long f25;
    long f26;
    long f27;
    long f28;
    long f29;
    long f30;
    long f31;
    long f32;
    long f33;
    long f34;
    long f35;
    long f36;
    long f37;
    long f38;
    long f39;
    long f40;
    long f41;
    long f42;
    long f43;
    long f44;
    long f45;
    long f46;
    long f47;
    long f48;
    long f49;
    long f50;
    long f51;
    long f52;
    long f53;
    long f54;
    long f55;
    long f56;
    long f57;
    long f58;
    long f59;
    long f60;
    long f61;
    long f62;
    long f63;
};
static int pad0(int a) { int b = a * 0 + 1; if (b > 9) b -= 3; return b + (a ^ 0); }
static int pad1(int a) { int b = a * 1 + 1; if (b > 9) b -= 3; return b + (a ^ 1); }
static int pad2(int a) { int b = a * 2 + 1; if (b > 9) b -= 3; return b + (a ^ 2); }
static int pad3(int a) { int b = a * 3 + 1; if (b > 9) b -= 3; return b + (a ^ 3); }
static int pad4(int a) { int b = a * 4 + 1; if (b > 9) b -= 3; return b + (a ^ 4); }
static int pad5(int a) { int b = a * 5 + 1; if (b > 9) b -= 3; return b + (a ^ 5); }
static int pad6(int a) { int b = a * 6 + 1; if (b > 9) b -= 3; return b + (a ^ 6); }
static int pad7(int a) { int b = a * 7 + 1; if (b > 9) b -= 3; return b + (a ^ 7); }
static int pad8(int a) { int b = a * 8 + 1; if (b > 9) b -= 3; return b + (a ^ 8); }
static int pad9(int a) { int b = a * 9 + 1; if (b > 9) b -= 3; return b + (a ^ 9); }
static int pad10(int a) { int b = a * 10 + 1; if (b > 9) b -= 3; return b + (a ^ 10); }
static int pad11(int a) { int b = a * 11 + 1; if (b > 9) b -= 3; return b + (a ^ 11); }
static int pad12(int a) { int b = a * 12 + 1; if (b > 9) b -= 3; return b + (a ^ 12); }
static int pad13(int a) { int b = a * 13 + 1; if (b > 9) b -= 3; return b + (a ^ 13); }
static int pad14(int a) { int b = a * 14 + 1; if (b > 9) b -= 3; return b + (a ^ 14); }
static int pad15(int a) { int b = a * 15 + 1; if (b > 9) b -= 3; return b + (a ^ 15); }
static int pad16(int a) { int b = a * 16 + 1; if (b > 9) b -= 3; return b + (a ^ 16); }
static int pad17(int a) { int b = a * 17 + 1; if (b > 9) b -= 3; return b + (a ^ 17); }
static int pad18(int a) { int b = a * 18 + 1; if (b > 9) b -= 3; return b + (a ^ 18); }
static int pad19(int a) { int b = a * 19 + 1; if (b > 9) b -= 3; return b + (a ^ 19); }
static int pad20(int a) { int b = a * 20 + 1; if (b > 9) b -= 3; return b + (a ^ 20); }
static int pad21(int a) { int b = a * 21 + 1; if (b > 9) b -= 3; return b + (a ^ 21); }
static int pad22(int a) { int b = a * 22 + 1; if (b > 9) b -= 3; return b + (a ^ 22); }
static int pad23(int a) { int b = a * 23 + 1; if (b > 9) b -= 3; return b + (a ^ 23); }
static int pad24(int a) { int b = a * 24 + 1; if (b > 9) b -= 3; return b + (a ^ 24); }
static int pad25(int a) { int b = a * 25 + 1; if (b > 9) b -= 3; return b + (a ^ 25); }
static int pad26(int a) { int b = a * 26 + 1; if (b > 9) b -= 3; return b + (a ^ 26); }
static int pad27(int a) { int b = a * 27 + 1; if (b > 9) b -= 3; return b + (a ^ 27); }
static int pad28(int a) { int b = a * 28 + 1; if (b > 9) b -= 3; return b + (a ^ 28); }
static int pad29(int a) { int b = a * 29 + 1; if (b > 9) b -= 3; return b + (a ^ 29); }
static int pad30(int a) { int b = a * 30 + 1; if (b > 9) b -= 3; return b + (a ^ 30); }
static int pad31(int a) { int b = a * 31 + 1; if (b > 9) b -= 3; return b + (a ^ 31); }
static int pad32(int a) { int b = a * 32 + 1; if (b > 9) b -= 3; return b + (a ^ 32); }
static int pad33(int a) { int b = a * 33 + 1; if (b > 9) b -= 3; return b + (a ^ 33); }
static int pad34(int a) { int b = a * 34 + 1; if (b > 9) b -= 3; return b + (a ^ 34); }
static int pad35(int a) { int b = a * 35 + 1; if (b > 9) b -= 3; return b + (a ^ 35); }
static int pad36(int a) { int b = a * 36 + 1; if (b > 9) b -= 3; return b + (a ^ 36); }
static int pad37(int a) { int b = a * 37 + 1; if (b > 9) b -= 3; return b + (a ^ 37); }
static int pad38(int a) { int b = a * 38 + 1; if (b > 9) b -= 3; return b + (a ^ 38); }
static int pad39(int a) { int b = a * 39 + 1; if (b > 9) b -= 3; return b + (a ^ 39); }
int main(void)
{
    int x = 0;
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f0 %0 offsetof(struct rec, f0) and some more text\"\n1:" : : "i" (offsetof(struct rec, f0)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f1 %0 offsetof(struct rec, f1) and some more text\"\n1:" : : "i" (offsetof(struct rec, f1)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f2 %0 offsetof(struct rec, f2) and some more text\"\n1:" : : "i" (offsetof(struct rec, f2)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f3 %0 offsetof(struct rec, f3) and some more text\"\n1:" : : "i" (offsetof(struct rec, f3)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f4 %0 offsetof(struct rec, f4) and some more text\"\n1:" : : "i" (offsetof(struct rec, f4)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f5 %0 offsetof(struct rec, f5) and some more text\"\n1:" : : "i" (offsetof(struct rec, f5)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f6 %0 offsetof(struct rec, f6) and some more text\"\n1:" : : "i" (offsetof(struct rec, f6)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f7 %0 offsetof(struct rec, f7) and some more text\"\n1:" : : "i" (offsetof(struct rec, f7)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f8 %0 offsetof(struct rec, f8) and some more text\"\n1:" : : "i" (offsetof(struct rec, f8)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f9 %0 offsetof(struct rec, f9) and some more text\"\n1:" : : "i" (offsetof(struct rec, f9)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f10 %0 offsetof(struct rec, f10) and some more text\"\n1:" : : "i" (offsetof(struct rec, f10)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f11 %0 offsetof(struct rec, f11) and some more text\"\n1:" : : "i" (offsetof(struct rec, f11)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f12 %0 offsetof(struct rec, f12) and some more text\"\n1:" : : "i" (offsetof(struct rec, f12)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f13 %0 offsetof(struct rec, f13) and some more text\"\n1:" : : "i" (offsetof(struct rec, f13)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f14 %0 offsetof(struct rec, f14) and some more text\"\n1:" : : "i" (offsetof(struct rec, f14)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f15 %0 offsetof(struct rec, f15) and some more text\"\n1:" : : "i" (offsetof(struct rec, f15)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f16 %0 offsetof(struct rec, f16) and some more text\"\n1:" : : "i" (offsetof(struct rec, f16)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f17 %0 offsetof(struct rec, f17) and some more text\"\n1:" : : "i" (offsetof(struct rec, f17)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f18 %0 offsetof(struct rec, f18) and some more text\"\n1:" : : "i" (offsetof(struct rec, f18)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f19 %0 offsetof(struct rec, f19) and some more text\"\n1:" : : "i" (offsetof(struct rec, f19)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f20 %0 offsetof(struct rec, f20) and some more text\"\n1:" : : "i" (offsetof(struct rec, f20)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f21 %0 offsetof(struct rec, f21) and some more text\"\n1:" : : "i" (offsetof(struct rec, f21)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f22 %0 offsetof(struct rec, f22) and some more text\"\n1:" : : "i" (offsetof(struct rec, f22)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f23 %0 offsetof(struct rec, f23) and some more text\"\n1:" : : "i" (offsetof(struct rec, f23)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f24 %0 offsetof(struct rec, f24) and some more text\"\n1:" : : "i" (offsetof(struct rec, f24)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f25 %0 offsetof(struct rec, f25) and some more text\"\n1:" : : "i" (offsetof(struct rec, f25)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f26 %0 offsetof(struct rec, f26) and some more text\"\n1:" : : "i" (offsetof(struct rec, f26)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f27 %0 offsetof(struct rec, f27) and some more text\"\n1:" : : "i" (offsetof(struct rec, f27)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f28 %0 offsetof(struct rec, f28) and some more text\"\n1:" : : "i" (offsetof(struct rec, f28)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f29 %0 offsetof(struct rec, f29) and some more text\"\n1:" : : "i" (offsetof(struct rec, f29)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f30 %0 offsetof(struct rec, f30) and some more text\"\n1:" : : "i" (offsetof(struct rec, f30)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f31 %0 offsetof(struct rec, f31) and some more text\"\n1:" : : "i" (offsetof(struct rec, f31)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f32 %0 offsetof(struct rec, f32) and some more text\"\n1:" : : "i" (offsetof(struct rec, f32)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f33 %0 offsetof(struct rec, f33) and some more text\"\n1:" : : "i" (offsetof(struct rec, f33)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f34 %0 offsetof(struct rec, f34) and some more text\"\n1:" : : "i" (offsetof(struct rec, f34)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f35 %0 offsetof(struct rec, f35) and some more text\"\n1:" : : "i" (offsetof(struct rec, f35)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f36 %0 offsetof(struct rec, f36) and some more text\"\n1:" : : "i" (offsetof(struct rec, f36)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f37 %0 offsetof(struct rec, f37) and some more text\"\n1:" : : "i" (offsetof(struct rec, f37)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f38 %0 offsetof(struct rec, f38) and some more text\"\n1:" : : "i" (offsetof(struct rec, f38)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f39 %0 offsetof(struct rec, f39) and some more text\"\n1:" : : "i" (offsetof(struct rec, f39)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f40 %0 offsetof(struct rec, f40) and some more text\"\n1:" : : "i" (offsetof(struct rec, f40)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f41 %0 offsetof(struct rec, f41) and some more text\"\n1:" : : "i" (offsetof(struct rec, f41)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f42 %0 offsetof(struct rec, f42) and some more text\"\n1:" : : "i" (offsetof(struct rec, f42)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f43 %0 offsetof(struct rec, f43) and some more text\"\n1:" : : "i" (offsetof(struct rec, f43)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f44 %0 offsetof(struct rec, f44) and some more text\"\n1:" : : "i" (offsetof(struct rec, f44)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f45 %0 offsetof(struct rec, f45) and some more text\"\n1:" : : "i" (offsetof(struct rec, f45)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f46 %0 offsetof(struct rec, f46) and some more text\"\n1:" : : "i" (offsetof(struct rec, f46)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f47 %0 offsetof(struct rec, f47) and some more text\"\n1:" : : "i" (offsetof(struct rec, f47)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f48 %0 offsetof(struct rec, f48) and some more text\"\n1:" : : "i" (offsetof(struct rec, f48)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f49 %0 offsetof(struct rec, f49) and some more text\"\n1:" : : "i" (offsetof(struct rec, f49)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f50 %0 offsetof(struct rec, f50) and some more text\"\n1:" : : "i" (offsetof(struct rec, f50)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f51 %0 offsetof(struct rec, f51) and some more text\"\n1:" : : "i" (offsetof(struct rec, f51)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f52 %0 offsetof(struct rec, f52) and some more text\"\n1:" : : "i" (offsetof(struct rec, f52)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f53 %0 offsetof(struct rec, f53) and some more text\"\n1:" : : "i" (offsetof(struct rec, f53)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f54 %0 offsetof(struct rec, f54) and some more text\"\n1:" : : "i" (offsetof(struct rec, f54)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f55 %0 offsetof(struct rec, f55) and some more text\"\n1:" : : "i" (offsetof(struct rec, f55)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f56 %0 offsetof(struct rec, f56) and some more text\"\n1:" : : "i" (offsetof(struct rec, f56)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f57 %0 offsetof(struct rec, f57) and some more text\"\n1:" : : "i" (offsetof(struct rec, f57)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f58 %0 offsetof(struct rec, f58) and some more text\"\n1:" : : "i" (offsetof(struct rec, f58)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f59 %0 offsetof(struct rec, f59) and some more text\"\n1:" : : "i" (offsetof(struct rec, f59)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f60 %0 offsetof(struct rec, f60) and some more text\"\n1:" : : "i" (offsetof(struct rec, f60)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f61 %0 offsetof(struct rec, f61) and some more text\"\n1:" : : "i" (offsetof(struct rec, f61)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f62 %0 offsetof(struct rec, f62) and some more text\"\n1:" : : "i" (offsetof(struct rec, f62)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f63 %0 offsetof(struct rec, f63) and some more text\"\n1:" : : "i" (offsetof(struct rec, f63)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f64 %0 offsetof(struct rec, f0) and some more text\"\n1:" : : "i" (offsetof(struct rec, f0)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f65 %0 offsetof(struct rec, f1) and some more text\"\n1:" : : "i" (offsetof(struct rec, f1)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f66 %0 offsetof(struct rec, f2) and some more text\"\n1:" : : "i" (offsetof(struct rec, f2)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f67 %0 offsetof(struct rec, f3) and some more text\"\n1:" : : "i" (offsetof(struct rec, f3)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f68 %0 offsetof(struct rec, f4) and some more text\"\n1:" : : "i" (offsetof(struct rec, f4)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f69 %0 offsetof(struct rec, f5) and some more text\"\n1:" : : "i" (offsetof(struct rec, f5)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f70 %0 offsetof(struct rec, f6) and some more text\"\n1:" : : "i" (offsetof(struct rec, f6)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f71 %0 offsetof(struct rec, f7) and some more text\"\n1:" : : "i" (offsetof(struct rec, f7)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f72 %0 offsetof(struct rec, f8) and some more text\"\n1:" : : "i" (offsetof(struct rec, f8)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f73 %0 offsetof(struct rec, f9) and some more text\"\n1:" : : "i" (offsetof(struct rec, f9)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f74 %0 offsetof(struct rec, f10) and some more text\"\n1:" : : "i" (offsetof(struct rec, f10)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f75 %0 offsetof(struct rec, f11) and some more text\"\n1:" : : "i" (offsetof(struct rec, f11)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f76 %0 offsetof(struct rec, f12) and some more text\"\n1:" : : "i" (offsetof(struct rec, f12)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f77 %0 offsetof(struct rec, f13) and some more text\"\n1:" : : "i" (offsetof(struct rec, f13)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f78 %0 offsetof(struct rec, f14) and some more text\"\n1:" : : "i" (offsetof(struct rec, f14)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f79 %0 offsetof(struct rec, f15) and some more text\"\n1:" : : "i" (offsetof(struct rec, f15)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f80 %0 offsetof(struct rec, f16) and some more text\"\n1:" : : "i" (offsetof(struct rec, f16)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f81 %0 offsetof(struct rec, f17) and some more text\"\n1:" : : "i" (offsetof(struct rec, f17)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f82 %0 offsetof(struct rec, f18) and some more text\"\n1:" : : "i" (offsetof(struct rec, f18)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f83 %0 offsetof(struct rec, f19) and some more text\"\n1:" : : "i" (offsetof(struct rec, f19)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f84 %0 offsetof(struct rec, f20) and some more text\"\n1:" : : "i" (offsetof(struct rec, f20)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f85 %0 offsetof(struct rec, f21) and some more text\"\n1:" : : "i" (offsetof(struct rec, f21)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f86 %0 offsetof(struct rec, f22) and some more text\"\n1:" : : "i" (offsetof(struct rec, f22)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f87 %0 offsetof(struct rec, f23) and some more text\"\n1:" : : "i" (offsetof(struct rec, f23)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f88 %0 offsetof(struct rec, f24) and some more text\"\n1:" : : "i" (offsetof(struct rec, f24)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f89 %0 offsetof(struct rec, f25) and some more text\"\n1:" : : "i" (offsetof(struct rec, f25)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f90 %0 offsetof(struct rec, f26) and some more text\"\n1:" : : "i" (offsetof(struct rec, f26)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f91 %0 offsetof(struct rec, f27) and some more text\"\n1:" : : "i" (offsetof(struct rec, f27)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f92 %0 offsetof(struct rec, f28) and some more text\"\n1:" : : "i" (offsetof(struct rec, f28)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f93 %0 offsetof(struct rec, f29) and some more text\"\n1:" : : "i" (offsetof(struct rec, f29)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f94 %0 offsetof(struct rec, f30) and some more text\"\n1:" : : "i" (offsetof(struct rec, f30)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f95 %0 offsetof(struct rec, f31) and some more text\"\n1:" : : "i" (offsetof(struct rec, f31)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f96 %0 offsetof(struct rec, f32) and some more text\"\n1:" : : "i" (offsetof(struct rec, f32)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f97 %0 offsetof(struct rec, f33) and some more text\"\n1:" : : "i" (offsetof(struct rec, f33)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f98 %0 offsetof(struct rec, f34) and some more text\"\n1:" : : "i" (offsetof(struct rec, f34)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f99 %0 offsetof(struct rec, f35) and some more text\"\n1:" : : "i" (offsetof(struct rec, f35)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f100 %0 offsetof(struct rec, f36) and some more text\"\n1:" : : "i" (offsetof(struct rec, f36)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f101 %0 offsetof(struct rec, f37) and some more text\"\n1:" : : "i" (offsetof(struct rec, f37)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f102 %0 offsetof(struct rec, f38) and some more text\"\n1:" : : "i" (offsetof(struct rec, f38)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f103 %0 offsetof(struct rec, f39) and some more text\"\n1:" : : "i" (offsetof(struct rec, f39)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f104 %0 offsetof(struct rec, f40) and some more text\"\n1:" : : "i" (offsetof(struct rec, f40)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f105 %0 offsetof(struct rec, f41) and some more text\"\n1:" : : "i" (offsetof(struct rec, f41)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f106 %0 offsetof(struct rec, f42) and some more text\"\n1:" : : "i" (offsetof(struct rec, f42)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f107 %0 offsetof(struct rec, f43) and some more text\"\n1:" : : "i" (offsetof(struct rec, f43)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f108 %0 offsetof(struct rec, f44) and some more text\"\n1:" : : "i" (offsetof(struct rec, f44)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f109 %0 offsetof(struct rec, f45) and some more text\"\n1:" : : "i" (offsetof(struct rec, f45)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f110 %0 offsetof(struct rec, f46) and some more text\"\n1:" : : "i" (offsetof(struct rec, f46)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f111 %0 offsetof(struct rec, f47) and some more text\"\n1:" : : "i" (offsetof(struct rec, f47)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f112 %0 offsetof(struct rec, f48) and some more text\"\n1:" : : "i" (offsetof(struct rec, f48)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f113 %0 offsetof(struct rec, f49) and some more text\"\n1:" : : "i" (offsetof(struct rec, f49)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f114 %0 offsetof(struct rec, f50) and some more text\"\n1:" : : "i" (offsetof(struct rec, f50)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f115 %0 offsetof(struct rec, f51) and some more text\"\n1:" : : "i" (offsetof(struct rec, f51)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f116 %0 offsetof(struct rec, f52) and some more text\"\n1:" : : "i" (offsetof(struct rec, f52)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f117 %0 offsetof(struct rec, f53) and some more text\"\n1:" : : "i" (offsetof(struct rec, f53)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f118 %0 offsetof(struct rec, f54) and some more text\"\n1:" : : "i" (offsetof(struct rec, f54)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f119 %0 offsetof(struct rec, f55) and some more text\"\n1:" : : "i" (offsetof(struct rec, f55)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f120 %0 offsetof(struct rec, f56) and some more text\"\n1:" : : "i" (offsetof(struct rec, f56)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f121 %0 offsetof(struct rec, f57) and some more text\"\n1:" : : "i" (offsetof(struct rec, f57)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f122 %0 offsetof(struct rec, f58) and some more text\"\n1:" : : "i" (offsetof(struct rec, f58)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f123 %0 offsetof(struct rec, f59) and some more text\"\n1:" : : "i" (offsetof(struct rec, f59)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f124 %0 offsetof(struct rec, f60) and some more text\"\n1:" : : "i" (offsetof(struct rec, f60)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f125 %0 offsetof(struct rec, f61) and some more text\"\n1:" : : "i" (offsetof(struct rec, f61)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f126 %0 offsetof(struct rec, f62) and some more text\"\n1:" : : "i" (offsetof(struct rec, f62)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f127 %0 offsetof(struct rec, f63) and some more text\"\n1:" : : "i" (offsetof(struct rec, f63)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f128 %0 offsetof(struct rec, f0) and some more text\"\n1:" : : "i" (offsetof(struct rec, f0)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f129 %0 offsetof(struct rec, f1) and some more text\"\n1:" : : "i" (offsetof(struct rec, f1)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f130 %0 offsetof(struct rec, f2) and some more text\"\n1:" : : "i" (offsetof(struct rec, f2)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f131 %0 offsetof(struct rec, f3) and some more text\"\n1:" : : "i" (offsetof(struct rec, f3)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f132 %0 offsetof(struct rec, f4) and some more text\"\n1:" : : "i" (offsetof(struct rec, f4)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f133 %0 offsetof(struct rec, f5) and some more text\"\n1:" : : "i" (offsetof(struct rec, f5)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f134 %0 offsetof(struct rec, f6) and some more text\"\n1:" : : "i" (offsetof(struct rec, f6)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f135 %0 offsetof(struct rec, f7) and some more text\"\n1:" : : "i" (offsetof(struct rec, f7)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f136 %0 offsetof(struct rec, f8) and some more text\"\n1:" : : "i" (offsetof(struct rec, f8)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f137 %0 offsetof(struct rec, f9) and some more text\"\n1:" : : "i" (offsetof(struct rec, f9)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f138 %0 offsetof(struct rec, f10) and some more text\"\n1:" : : "i" (offsetof(struct rec, f10)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f139 %0 offsetof(struct rec, f11) and some more text\"\n1:" : : "i" (offsetof(struct rec, f11)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f140 %0 offsetof(struct rec, f12) and some more text\"\n1:" : : "i" (offsetof(struct rec, f12)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f141 %0 offsetof(struct rec, f13) and some more text\"\n1:" : : "i" (offsetof(struct rec, f13)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f142 %0 offsetof(struct rec, f14) and some more text\"\n1:" : : "i" (offsetof(struct rec, f14)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f143 %0 offsetof(struct rec, f15) and some more text\"\n1:" : : "i" (offsetof(struct rec, f15)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f144 %0 offsetof(struct rec, f16) and some more text\"\n1:" : : "i" (offsetof(struct rec, f16)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f145 %0 offsetof(struct rec, f17) and some more text\"\n1:" : : "i" (offsetof(struct rec, f17)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f146 %0 offsetof(struct rec, f18) and some more text\"\n1:" : : "i" (offsetof(struct rec, f18)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f147 %0 offsetof(struct rec, f19) and some more text\"\n1:" : : "i" (offsetof(struct rec, f19)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f148 %0 offsetof(struct rec, f20) and some more text\"\n1:" : : "i" (offsetof(struct rec, f20)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f149 %0 offsetof(struct rec, f21) and some more text\"\n1:" : : "i" (offsetof(struct rec, f21)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f150 %0 offsetof(struct rec, f22) and some more text\"\n1:" : : "i" (offsetof(struct rec, f22)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f151 %0 offsetof(struct rec, f23) and some more text\"\n1:" : : "i" (offsetof(struct rec, f23)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f152 %0 offsetof(struct rec, f24) and some more text\"\n1:" : : "i" (offsetof(struct rec, f24)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f153 %0 offsetof(struct rec, f25) and some more text\"\n1:" : : "i" (offsetof(struct rec, f25)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f154 %0 offsetof(struct rec, f26) and some more text\"\n1:" : : "i" (offsetof(struct rec, f26)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f155 %0 offsetof(struct rec, f27) and some more text\"\n1:" : : "i" (offsetof(struct rec, f27)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f156 %0 offsetof(struct rec, f28) and some more text\"\n1:" : : "i" (offsetof(struct rec, f28)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f157 %0 offsetof(struct rec, f29) and some more text\"\n1:" : : "i" (offsetof(struct rec, f29)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f158 %0 offsetof(struct rec, f30) and some more text\"\n1:" : : "i" (offsetof(struct rec, f30)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f159 %0 offsetof(struct rec, f31) and some more text\"\n1:" : : "i" (offsetof(struct rec, f31)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f160 %0 offsetof(struct rec, f32) and some more text\"\n1:" : : "i" (offsetof(struct rec, f32)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f161 %0 offsetof(struct rec, f33) and some more text\"\n1:" : : "i" (offsetof(struct rec, f33)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f162 %0 offsetof(struct rec, f34) and some more text\"\n1:" : : "i" (offsetof(struct rec, f34)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f163 %0 offsetof(struct rec, f35) and some more text\"\n1:" : : "i" (offsetof(struct rec, f35)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f164 %0 offsetof(struct rec, f36) and some more text\"\n1:" : : "i" (offsetof(struct rec, f36)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f165 %0 offsetof(struct rec, f37) and some more text\"\n1:" : : "i" (offsetof(struct rec, f37)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f166 %0 offsetof(struct rec, f38) and some more text\"\n1:" : : "i" (offsetof(struct rec, f38)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f167 %0 offsetof(struct rec, f39) and some more text\"\n1:" : : "i" (offsetof(struct rec, f39)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f168 %0 offsetof(struct rec, f40) and some more text\"\n1:" : : "i" (offsetof(struct rec, f40)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f169 %0 offsetof(struct rec, f41) and some more text\"\n1:" : : "i" (offsetof(struct rec, f41)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f170 %0 offsetof(struct rec, f42) and some more text\"\n1:" : : "i" (offsetof(struct rec, f42)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f171 %0 offsetof(struct rec, f43) and some more text\"\n1:" : : "i" (offsetof(struct rec, f43)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f172 %0 offsetof(struct rec, f44) and some more text\"\n1:" : : "i" (offsetof(struct rec, f44)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f173 %0 offsetof(struct rec, f45) and some more text\"\n1:" : : "i" (offsetof(struct rec, f45)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f174 %0 offsetof(struct rec, f46) and some more text\"\n1:" : : "i" (offsetof(struct rec, f46)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f175 %0 offsetof(struct rec, f47) and some more text\"\n1:" : : "i" (offsetof(struct rec, f47)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f176 %0 offsetof(struct rec, f48) and some more text\"\n1:" : : "i" (offsetof(struct rec, f48)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f177 %0 offsetof(struct rec, f49) and some more text\"\n1:" : : "i" (offsetof(struct rec, f49)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f178 %0 offsetof(struct rec, f50) and some more text\"\n1:" : : "i" (offsetof(struct rec, f50)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f179 %0 offsetof(struct rec, f51) and some more text\"\n1:" : : "i" (offsetof(struct rec, f51)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f180 %0 offsetof(struct rec, f52) and some more text\"\n1:" : : "i" (offsetof(struct rec, f52)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f181 %0 offsetof(struct rec, f53) and some more text\"\n1:" : : "i" (offsetof(struct rec, f53)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f182 %0 offsetof(struct rec, f54) and some more text\"\n1:" : : "i" (offsetof(struct rec, f54)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f183 %0 offsetof(struct rec, f55) and some more text\"\n1:" : : "i" (offsetof(struct rec, f55)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f184 %0 offsetof(struct rec, f56) and some more text\"\n1:" : : "i" (offsetof(struct rec, f56)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f185 %0 offsetof(struct rec, f57) and some more text\"\n1:" : : "i" (offsetof(struct rec, f57)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f186 %0 offsetof(struct rec, f58) and some more text\"\n1:" : : "i" (offsetof(struct rec, f58)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f187 %0 offsetof(struct rec, f59) and some more text\"\n1:" : : "i" (offsetof(struct rec, f59)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f188 %0 offsetof(struct rec, f60) and some more text\"\n1:" : : "i" (offsetof(struct rec, f60)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f189 %0 offsetof(struct rec, f61) and some more text\"\n1:" : : "i" (offsetof(struct rec, f61)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f190 %0 offsetof(struct rec, f62) and some more text\"\n1:" : : "i" (offsetof(struct rec, f62)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f191 %0 offsetof(struct rec, f63) and some more text\"\n1:" : : "i" (offsetof(struct rec, f63)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f192 %0 offsetof(struct rec, f0) and some more text\"\n1:" : : "i" (offsetof(struct rec, f0)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f193 %0 offsetof(struct rec, f1) and some more text\"\n1:" : : "i" (offsetof(struct rec, f1)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f194 %0 offsetof(struct rec, f2) and some more text\"\n1:" : : "i" (offsetof(struct rec, f2)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f195 %0 offsetof(struct rec, f3) and some more text\"\n1:" : : "i" (offsetof(struct rec, f3)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f196 %0 offsetof(struct rec, f4) and some more text\"\n1:" : : "i" (offsetof(struct rec, f4)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f197 %0 offsetof(struct rec, f5) and some more text\"\n1:" : : "i" (offsetof(struct rec, f5)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f198 %0 offsetof(struct rec, f6) and some more text\"\n1:" : : "i" (offsetof(struct rec, f6)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f199 %0 offsetof(struct rec, f7) and some more text\"\n1:" : : "i" (offsetof(struct rec, f7)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f200 %0 offsetof(struct rec, f8) and some more text\"\n1:" : : "i" (offsetof(struct rec, f8)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f201 %0 offsetof(struct rec, f9) and some more text\"\n1:" : : "i" (offsetof(struct rec, f9)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f202 %0 offsetof(struct rec, f10) and some more text\"\n1:" : : "i" (offsetof(struct rec, f10)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f203 %0 offsetof(struct rec, f11) and some more text\"\n1:" : : "i" (offsetof(struct rec, f11)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f204 %0 offsetof(struct rec, f12) and some more text\"\n1:" : : "i" (offsetof(struct rec, f12)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f205 %0 offsetof(struct rec, f13) and some more text\"\n1:" : : "i" (offsetof(struct rec, f13)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f206 %0 offsetof(struct rec, f14) and some more text\"\n1:" : : "i" (offsetof(struct rec, f14)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f207 %0 offsetof(struct rec, f15) and some more text\"\n1:" : : "i" (offsetof(struct rec, f15)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f208 %0 offsetof(struct rec, f16) and some more text\"\n1:" : : "i" (offsetof(struct rec, f16)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f209 %0 offsetof(struct rec, f17) and some more text\"\n1:" : : "i" (offsetof(struct rec, f17)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f210 %0 offsetof(struct rec, f18) and some more text\"\n1:" : : "i" (offsetof(struct rec, f18)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f211 %0 offsetof(struct rec, f19) and some more text\"\n1:" : : "i" (offsetof(struct rec, f19)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f212 %0 offsetof(struct rec, f20) and some more text\"\n1:" : : "i" (offsetof(struct rec, f20)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f213 %0 offsetof(struct rec, f21) and some more text\"\n1:" : : "i" (offsetof(struct rec, f21)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f214 %0 offsetof(struct rec, f22) and some more text\"\n1:" : : "i" (offsetof(struct rec, f22)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f215 %0 offsetof(struct rec, f23) and some more text\"\n1:" : : "i" (offsetof(struct rec, f23)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f216 %0 offsetof(struct rec, f24) and some more text\"\n1:" : : "i" (offsetof(struct rec, f24)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f217 %0 offsetof(struct rec, f25) and some more text\"\n1:" : : "i" (offsetof(struct rec, f25)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f218 %0 offsetof(struct rec, f26) and some more text\"\n1:" : : "i" (offsetof(struct rec, f26)));
    asm volatile("jmp 1f\n.ascii \"->OFF_rec_f219 %0 offsetof(struct rec, f27) and some more text\"\n1:" : : "i" (offsetof(struct rec, f27)));
    printf("%d\n", x);
    return x;
}
