/* C integer constant folding (IROptConstFoldC) against gcc: 1,500 random
 * constant expressions over every integer width and signedness -- + - * & | ^,
 * compares, << >> with in-range counts, ~ and unary minus -- printed one per
 * line. The folded result must be what the unfolded code computes, which is
 * what gcc computes. Signed-overflow cases (undefined) are left out. Also
 * -(unsigned) wraps to 32 bits (bug-c-unary-minus-on-unsigned-int-is-not-wrapped).
 * feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
int main(void){
unsigned long long h=0; int n=0;
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) < ((short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 0, (unsigned long long)((((unsigned)(65535)) < ((short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1, (unsigned long long)((-((unsigned char)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) & ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 2, (unsigned long long)((((unsigned short)(2)) & ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 3, (unsigned long long)((~((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) + ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 4, (unsigned long long)((((unsigned char)(~0UL)) + ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 5, (unsigned long long)((-((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) < ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 6, (unsigned long long)((((signed char)(31)) < ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 7, (unsigned long long)((~((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((short)(~0)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 8, (unsigned long long)((((short)(~0)) << 15)));
 { unsigned long long v = (unsigned long long)((((long long)(~0)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 9, (unsigned long long)((((long long)(~0)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0)) & ((unsigned long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 10, (unsigned long long)((((unsigned)(~0)) & ((unsigned long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((short)(2)) != ((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 11, (unsigned long long)((((short)(2)) != ((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 12, (unsigned long long)((-((unsigned)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 13, (unsigned long long)((((unsigned char)(0x7fffffff)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long)(2)) ^ ((signed char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 14, (unsigned long long)((((long)(2)) ^ ((signed char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0u)) != ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 15, (unsigned long long)((((unsigned)(~0u)) != ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 16, (unsigned long long)((((unsigned char)(128)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(0x80000000u)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 17, (unsigned long long)((((int)(0x80000000u)) << 15)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-1)) + ((unsigned)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 18, (unsigned long long)((((unsigned long)(-1)) + ((unsigned)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) != ((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 19, (unsigned long long)((((unsigned short)(31)) != ((int)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) * ((short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 20, (unsigned long long)((((unsigned char)(0x80000000u)) * ((short)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 21, (unsigned long long)((-((long)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) & ((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 22, (unsigned long long)((((long)(31)) & ((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) | ((signed char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 23, (unsigned long long)((((unsigned short)(0xffffffffu)) | ((signed char)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) <= ((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 24, (unsigned long long)((((signed char)(0x7fffffff)) <= ((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 25, (unsigned long long)((((unsigned)(-2147483647-1)) >> 0)));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) != ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 26, (unsigned long long)((((long long)(65535)) != ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 27, (unsigned long long)((-((long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 28, (unsigned long long)((((unsigned long)(7)) << 1)));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 29, (unsigned long long)((-((unsigned long long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(2)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 30, (unsigned long long)((((unsigned long long)(2)) >> 3)));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) != ((unsigned long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 31, (unsigned long long)((((unsigned)(32767)) != ((unsigned long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) - ((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 32, (unsigned long long)((((unsigned long)(0xffffffffu)) - ((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0xffffffffu)) & ((int)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 33, (unsigned long long)((((unsigned)(0xffffffffu)) & ((int)(-1)))));
 { unsigned long long v = (unsigned long long)((-((long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 34, (unsigned long long)((-((long long)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 35, (unsigned long long)((((long long)(~0UL)) >> 8)));
 { unsigned long long v = (unsigned long long)((((short)(127)) < ((unsigned)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 36, (unsigned long long)((((short)(127)) < ((unsigned)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 37, (unsigned long long)((~((unsigned)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long)(-2)) >= ((unsigned short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 38, (unsigned long long)((((long)(-2)) >= ((unsigned short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(128)) >= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 39, (unsigned long long)((((signed char)(128)) >= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 40, (unsigned long long)((-((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(127)) & ((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 41, (unsigned long long)((((unsigned)(127)) & ((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 42, (unsigned long long)((-((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) > ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 43, (unsigned long long)((((unsigned long long)(0xffffffffu)) > ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) * ((unsigned char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 44, (unsigned long long)((((unsigned char)(65535)) * ((unsigned char)(-2)))));
 { unsigned long long v = (unsigned long long)((((long)(2)) >= ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 45, (unsigned long long)((((long)(2)) >= ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) <= ((short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 46, (unsigned long long)((((unsigned char)(-1)) <= ((short)(31)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 47, (unsigned long long)((-((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) + ((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 48, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) + ((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 49, (unsigned long long)((-((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) < ((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 50, (unsigned long long)((((unsigned short)(0)) < ((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) * ((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 51, (unsigned long long)((((unsigned short)(-128)) * ((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 52, (unsigned long long)((~((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long long)(-2147483647-1)) < ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 53, (unsigned long long)((((long long)(-2147483647-1)) < ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 54, (unsigned long long)((((long long)(0x80000000u)) << 3)));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) ^ ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 55, (unsigned long long)((((short)(~0u)) ^ ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffffffffffffL)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 56, (unsigned long long)((((long long)(0x7fffffffffffffffL)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 57, (unsigned long long)((((unsigned short)(128)) >> 31)));
 { unsigned long long v = (unsigned long long)((((long long)(2)) < ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 58, (unsigned long long)((((long long)(2)) < ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) < ((long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 59, (unsigned long long)((((unsigned long long)(-2)) < ((long long)(128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 60, (unsigned long long)((~((unsigned long)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(-2)) - ((long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 61, (unsigned long long)((((int)(-2)) - ((long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(-128)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 62, (unsigned long long)((((long)(-128)) << 16)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 63, (unsigned long long)((-((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 64, (unsigned long long)((-((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(65535)) > ((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 65, (unsigned long long)((((unsigned short)(65535)) > ((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffff)) == ((short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 66, (unsigned long long)((((unsigned short)(0x7fffffff)) == ((short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 67, (unsigned long long)((((unsigned short)(-128)) >> 0)));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) < ((unsigned long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 68, (unsigned long long)((((long long)(0x80000000u)) < ((unsigned long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2147483647-1)) & ((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 69, (unsigned long long)((((unsigned long long)(-2147483647-1)) & ((int)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) * ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 70, (unsigned long long)((((unsigned char)(128)) * ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffff)) < ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 71, (unsigned long long)((((int)(0x7fffffff)) < ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) + ((unsigned long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 72, (unsigned long long)((((long long)(0xffffffffu)) + ((unsigned long long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 73, (unsigned long long)((-((short)(2)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 74, (unsigned long long)((~((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) < ((int)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 75, (unsigned long long)((((unsigned char)(7)) < ((int)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) >= ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 76, (unsigned long long)((((long)(~0u)) >= ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-1)) & ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 77, (unsigned long long)((((unsigned short)(-1)) & ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) < ((int)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 78, (unsigned long long)((((int)(-2147483647-1)) < ((int)(-2)))));
 { unsigned long long v = (unsigned long long)((-((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 79, (unsigned long long)((-((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) & ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 80, (unsigned long long)((((signed char)(0)) & ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(127)) > ((unsigned long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 81, (unsigned long long)((((long long)(127)) > ((unsigned long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((-((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 82, (unsigned long long)((-((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) >= ((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 83, (unsigned long long)((((int)(127)) >= ((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((~((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 84, (unsigned long long)((~((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0UL)) + ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 85, (unsigned long long)((((signed char)(~0UL)) + ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2147483647-1)) >= ((long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 86, (unsigned long long)((((unsigned char)(-2147483647-1)) >= ((long)(255)))));
 { unsigned long long v = (unsigned long long)((((int)(0x80000000u)) != ((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 87, (unsigned long long)((((int)(0x80000000u)) != ((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 88, (unsigned long long)((-((signed char)(32767)))));
 { unsigned long long v = (unsigned long long)((-((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 89, (unsigned long long)((-((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) == ((unsigned short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 90, (unsigned long long)((((int)(32767)) == ((unsigned short)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 91, (unsigned long long)((((unsigned char)(128)) << 7)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(2)) + ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 92, (unsigned long long)((((unsigned char)(2)) + ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 93, (unsigned long long)((((long)(255)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-128)) >= ((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 94, (unsigned long long)((((unsigned long long)(-128)) >= ((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(1)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 95, (unsigned long long)((((unsigned long long)(1)) << 31)));
 { unsigned long long v = (unsigned long long)((~((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 96, (unsigned long long)((~((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(2)) > ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 97, (unsigned long long)((((unsigned long long)(2)) > ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) > ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 98, (unsigned long long)((((unsigned)(65535)) > ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) != ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 99, (unsigned long long)((((signed char)(127)) != ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 100, (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) >> 1)));
 { unsigned long long v = (unsigned long long)((((int)(128)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 101, (unsigned long long)((((int)(128)) << 7)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(65535)) > ((unsigned long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 102, (unsigned long long)((((unsigned long)(65535)) > ((unsigned long)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(~0u)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 103, (unsigned long long)((((int)(~0u)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 104, (unsigned long long)((((unsigned)(~0UL)) << 3)));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 105, (unsigned long long)((-((unsigned long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0xffffffffu)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 106, (unsigned long long)((((unsigned char)(0xffffffffu)) >> 8)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) - ((unsigned long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 107, (unsigned long long)((((unsigned long)(7)) - ((unsigned long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) < ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 108, (unsigned long long)((((unsigned long)(255)) < ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 109, (unsigned long long)((-((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) < ((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 110, (unsigned long long)((((unsigned short)(~0)) < ((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((~((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 111, (unsigned long long)((~((int)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) != ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 112, (unsigned long long)((((long long)(7)) != ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((-((long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 113, (unsigned long long)((-((long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) == ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 114, (unsigned long long)((((unsigned long)(255)) == ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) ^ ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 115, (unsigned long long)((((unsigned)(-128)) ^ ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((-((long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 116, (unsigned long long)((-((long)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) <= ((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 117, (unsigned long long)((((int)(32767)) <= ((int)(2)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 118, (unsigned long long)((~((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 119, (unsigned long long)((((int)(1)) << 3)));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) ^ ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 120, (unsigned long long)((((int)(-2147483647-1)) ^ ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 121, (unsigned long long)((-((long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long long)(-2)) >= ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 122, (unsigned long long)((((long long)(-2)) >= ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 123, (unsigned long long)((((long)(~0u)) >> 8)));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) ^ ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 124, (unsigned long long)((((signed char)(31)) ^ ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) > ((int)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 125, (unsigned long long)((((int)(128)) > ((int)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 126, (unsigned long long)((((unsigned short)(0xffffffffu)) << 1)));
 { unsigned long long v = (unsigned long long)((-((short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 127, (unsigned long long)((-((short)(-2)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 128, (unsigned long long)((-((unsigned long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(31)) - ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 129, (unsigned long long)((((unsigned long)(31)) - ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffffffffffffL)) ^ ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 130, (unsigned long long)((((short)(0x7fffffffffffffffL)) ^ ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(-2)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 131, (unsigned long long)((((int)(-2)) >> 16)));
 { unsigned long long v = (unsigned long long)((((long)(-2)) + ((long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 132, (unsigned long long)((((long)(-2)) + ((long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) < ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 133, (unsigned long long)((((unsigned long)(~0)) < ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((~((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 134, (unsigned long long)((~((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) | ((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 135, (unsigned long long)((((long)(~0UL)) | ((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 136, (unsigned long long)((((signed char)(1)) >> 30)));
 { unsigned long long v = (unsigned long long)((~((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 137, (unsigned long long)((~((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) < ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 138, (unsigned long long)((((unsigned long)(7)) < ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(2)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 139, (unsigned long long)((((unsigned char)(2)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 140, (unsigned long long)((((unsigned short)(1)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long long)(7)) < ((long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 141, (unsigned long long)((((long long)(7)) < ((long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) <= ((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 142, (unsigned long long)((((unsigned long long)(65535)) <= ((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 143, (unsigned long long)((-((signed char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) & ((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 144, (unsigned long long)((((int)(~0UL)) & ((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((((long long)(0)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 145, (unsigned long long)((((long long)(0)) << 8)));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) | ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 146, (unsigned long long)((((signed char)(0xffffffffu)) | ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) >= ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 147, (unsigned long long)((((unsigned short)(32767)) >= ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) | ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 148, (unsigned long long)((((unsigned)(32767)) | ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 149, (unsigned long long)((-((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) | ((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 150, (unsigned long long)((((int)(127)) | ((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0xffffffffu)) & ((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 151, (unsigned long long)((((unsigned char)(0xffffffffu)) & ((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(1)) == ((long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 152, (unsigned long long)((((unsigned long)(1)) == ((long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) + ((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 153, (unsigned long long)((((signed char)(0)) + ((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 154, (unsigned long long)((~((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(2)) * ((unsigned char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 155, (unsigned long long)((((unsigned)(2)) * ((unsigned char)(-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 156, (unsigned long long)((((long long)(1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) | ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 157, (unsigned long long)((((unsigned)(-1)) | ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 158, (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) >= ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 159, (unsigned long long)((((long)(255)) >= ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 160, (unsigned long long)((-((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) == ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 161, (unsigned long long)((((unsigned short)(32767)) == ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) - ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 162, (unsigned long long)((((unsigned short)(1)) - ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 163, (unsigned long long)((~((signed char)(-2)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 164, (unsigned long long)((-((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 165, (unsigned long long)((-((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((-((int)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 166, (unsigned long long)((-((int)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) != ((signed char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 167, (unsigned long long)((((unsigned char)(127)) != ((signed char)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) != ((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 168, (unsigned long long)((((long)(0x7fffffff)) != ((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 169, (unsigned long long)((((short)(255)) >> 15)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0u)) == ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 170, (unsigned long long)((((unsigned long)(~0u)) == ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 171, (unsigned long long)((((short)(0x7fffffff)) >> 30)));
 { unsigned long long v = (unsigned long long)((((short)(7)) - ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 172, (unsigned long long)((((short)(7)) - ((long)(2)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 173, (unsigned long long)((-((unsigned short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) <= ((short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 174, (unsigned long long)((((unsigned long)(127)) <= ((short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(7)) <= ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 175, (unsigned long long)((((unsigned short)(7)) <= ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) & ((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 176, (unsigned long long)((((int)(128)) & ((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) <= ((unsigned short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 177, (unsigned long long)((((short)(127)) <= ((unsigned short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) & ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 178, (unsigned long long)((((unsigned short)(2)) & ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((~((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 179, (unsigned long long)((~((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) & ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 180, (unsigned long long)((((unsigned long)(7)) & ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(1)) + ((unsigned)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 181, (unsigned long long)((((unsigned long)(1)) + ((unsigned)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 182, (unsigned long long)((-((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 183, (unsigned long long)((((unsigned)(-1)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(32767)) ^ ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 184, (unsigned long long)((((unsigned long long)(32767)) ^ ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(-2)) >= ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 185, (unsigned long long)((((short)(-2)) >= ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 186, (unsigned long long)((((unsigned short)(-128)) >> 3)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) - ((unsigned short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 187, (unsigned long long)((((unsigned char)(1)) - ((unsigned short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(65535)) < ((unsigned char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 188, (unsigned long long)((((long)(65535)) < ((unsigned char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) | ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 189, (unsigned long long)((((unsigned char)(65535)) | ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 190, (unsigned long long)((((int)(1)) >> 15)));
 { unsigned long long v = (unsigned long long)((((long)(32767)) >= ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 191, (unsigned long long)((((long)(32767)) >= ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 192, (unsigned long long)((-((long)(0)))));
 { unsigned long long v = (unsigned long long)((((long)(2)) ^ ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 193, (unsigned long long)((((long)(2)) ^ ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(31)) * ((short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 194, (unsigned long long)((((unsigned long)(31)) * ((short)(0)))));
 { unsigned long long v = (unsigned long long)((-((long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 195, (unsigned long long)((-((long)(~0)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) < ((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 196, (unsigned long long)((((long long)(31)) < ((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) & ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 197, (unsigned long long)((((short)(7)) & ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) <= ((short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 198, (unsigned long long)((((int)(1)) <= ((short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 199, (unsigned long long)((((long)(~0u)) >> 7)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) + ((unsigned short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 200, (unsigned long long)((((unsigned long long)(0xffffffffu)) + ((unsigned short)(-1)))));
 { unsigned long long v = (unsigned long long)((((long)(-1)) * ((long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 201, (unsigned long long)((((long)(-1)) * ((long long)(65535)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 202, (unsigned long long)((~((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) < ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 203, (unsigned long long)((((signed char)(7)) < ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) == ((long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 204, (unsigned long long)((((int)(255)) == ((long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) + ((unsigned long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 205, (unsigned long long)((((unsigned)(-2147483647-1)) + ((unsigned long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x80000000u)) <= ((unsigned long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 206, (unsigned long long)((((unsigned long long)(0x80000000u)) <= ((unsigned long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) * ((short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 207, (unsigned long long)((((unsigned long)(0xffffffffu)) * ((short)(65535)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 208, (unsigned long long)((~((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((long long)(1)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 209, (unsigned long long)((((long long)(1)) >> 1)));
 { unsigned long long v = (unsigned long long)((~((long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 210, (unsigned long long)((~((long long)(1)))));
 { unsigned long long v = (unsigned long long)((((short)(2)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 211, (unsigned long long)((((short)(2)) << 1)));
 { unsigned long long v = (unsigned long long)((((short)(255)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 212, (unsigned long long)((((short)(255)) << 7)));
 { unsigned long long v = (unsigned long long)((((unsigned)(128)) <= ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 213, (unsigned long long)((((unsigned)(128)) <= ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) != ((unsigned long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 214, (unsigned long long)((((int)(31)) != ((unsigned long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) ^ ((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 215, (unsigned long long)((((unsigned short)(128)) ^ ((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2)) > ((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 216, (unsigned long long)((((unsigned)(-2)) > ((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(65535)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 217, (unsigned long long)((((int)(65535)) << 8)));
 { unsigned long long v = (unsigned long long)((-((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 218, (unsigned long long)((-((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2147483647-1)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 219, (unsigned long long)((((unsigned long)(-2147483647-1)) >> 1)));
 { unsigned long long v = (unsigned long long)((((long long)(32767)) ^ ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 220, (unsigned long long)((((long long)(32767)) ^ ((long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(32767)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 221, (unsigned long long)((((unsigned long long)(32767)) << 30)));
 { unsigned long long v = (unsigned long long)((~((short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 222, (unsigned long long)((~((short)(1)))));
 { unsigned long long v = (unsigned long long)((-((int)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 223, (unsigned long long)((-((int)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) <= ((signed char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 224, (unsigned long long)((((unsigned)(1)) <= ((signed char)(127)))));
 { unsigned long long v = (unsigned long long)((~((long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 225, (unsigned long long)((~((long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 226, (unsigned long long)((((short)(127)) << 0)));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) ^ ((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 227, (unsigned long long)((((signed char)(32767)) ^ ((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) * ((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 228, (unsigned long long)((((long long)(0x7fffffff)) * ((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0u)) + ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 229, (unsigned long long)((((unsigned short)(~0u)) + ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) * ((short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 230, (unsigned long long)((((unsigned short)(0x80000000u)) * ((short)(7)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) < ((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 231, (unsigned long long)((((int)(128)) < ((long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) < ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 232, (unsigned long long)((((unsigned)(~0UL)) < ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-1)) < ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 233, (unsigned long long)((((unsigned long)(-1)) < ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-1)) - ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 234, (unsigned long long)((((signed char)(-1)) - ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) & ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 235, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) & ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 236, (unsigned long long)((((long long)(~0UL)) << 16)));
 { unsigned long long v = (unsigned long long)((((long long)(2)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 237, (unsigned long long)((((long long)(2)) << 30)));
 { unsigned long long v = (unsigned long long)((((long)(0x80000000u)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 238, (unsigned long long)((((long)(0x80000000u)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 239, (unsigned long long)((((unsigned short)(128)) >> 1)));
 { unsigned long long v = (unsigned long long)((((int)(128)) == ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 240, (unsigned long long)((((int)(128)) == ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 241, (unsigned long long)((-((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) & ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 242, (unsigned long long)((((unsigned short)(-2147483647-1)) & ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 243, (unsigned long long)((~((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 244, (unsigned long long)((-((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 245, (unsigned long long)((((long long)(0xffffffffu)) >> 0)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(255)) <= ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 246, (unsigned long long)((((unsigned short)(255)) <= ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) - ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 247, (unsigned long long)((((unsigned char)(-1)) - ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 248, (unsigned long long)((-((unsigned char)(-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 249, (unsigned long long)((((signed char)(1)) << 0)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) < ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 250, (unsigned long long)((((signed char)(~0)) < ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) - ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 251, (unsigned long long)((((unsigned char)(7)) - ((long)(127)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 252, (unsigned long long)((~((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) > ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 253, (unsigned long long)((((int)(7)) > ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) + ((int)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 254, (unsigned long long)((((unsigned short)(-128)) + ((int)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(255)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 255, (unsigned long long)((((unsigned)(255)) >> 15)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 256, (unsigned long long)((((unsigned long long)(0xffffffffu)) >> 0)));
 { unsigned long long v = (unsigned long long)((((signed char)(-2147483647-1)) >= ((long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 257, (unsigned long long)((((signed char)(-2147483647-1)) >= ((long)(7)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 258, (unsigned long long)((((signed char)(~0)) >> 1)));
 { unsigned long long v = (unsigned long long)((((short)(0)) + ((long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 259, (unsigned long long)((((short)(0)) + ((long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) * ((unsigned)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 260, (unsigned long long)((((signed char)(0xffffffffu)) * ((unsigned)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(32767)) * ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 261, (unsigned long long)((((unsigned long)(32767)) * ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) > ((unsigned short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 262, (unsigned long long)((((int)(127)) > ((unsigned short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 263, (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) << 15)));
 { unsigned long long v = (unsigned long long)((~((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 264, (unsigned long long)((~((long)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) < ((unsigned)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 265, (unsigned long long)((((signed char)(-2)) < ((unsigned)(255)))));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) != ((short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 266, (unsigned long long)((((long long)(65535)) != ((short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 267, (unsigned long long)((((short)(~0u)) >> 15)));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 268, (unsigned long long)((((long long)(0x80000000u)) >> 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) != ((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 269, (unsigned long long)((((unsigned long)(~0)) != ((int)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2)) >= ((long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 270, (unsigned long long)((((unsigned short)(-2)) >= ((long long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(31)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 271, (unsigned long long)((((unsigned long long)(31)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(-128)) >= ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 272, (unsigned long long)((((short)(-128)) >= ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) * ((short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 273, (unsigned long long)((((unsigned char)(7)) * ((short)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffff)) > ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 274, (unsigned long long)((((int)(0x7fffffff)) > ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2)) + ((int)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 275, (unsigned long long)((((unsigned char)(-2)) + ((int)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 276, (unsigned long long)((-((long)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(0)) >= ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 277, (unsigned long long)((((int)(0)) >= ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 278, (unsigned long long)((((long)(127)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) == ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 279, (unsigned long long)((((unsigned long long)(-1)) == ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 280, (unsigned long long)((~((unsigned)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0UL)) == ((long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 281, (unsigned long long)((((unsigned short)(~0UL)) == ((long)(-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 282, (unsigned long long)((~((unsigned long)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 283, (unsigned long long)((((long long)(~0UL)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) >= ((signed char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 284, (unsigned long long)((((unsigned char)(128)) >= ((signed char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 285, (unsigned long long)((~((unsigned short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) > ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 286, (unsigned long long)((((unsigned long)(-2)) > ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 287, (unsigned long long)((((unsigned)(-128)) << 30)));
 { unsigned long long v = (unsigned long long)((((short)(-2147483647-1)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 288, (unsigned long long)((((short)(-2147483647-1)) << 15)));
 { unsigned long long v = (unsigned long long)((((int)(65535)) - ((int)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 289, (unsigned long long)((((int)(65535)) - ((int)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) - ((long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 290, (unsigned long long)((((long)(~0UL)) - ((long)(32767)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 291, (unsigned long long)((-((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(-2)) - ((unsigned long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 292, (unsigned long long)((((long)(-2)) - ((unsigned long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0UL)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 293, (unsigned long long)((((unsigned short)(~0UL)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long)(255)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 294, (unsigned long long)((((long)(255)) >> 30)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 295, (unsigned long long)((-((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) > ((unsigned long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 296, (unsigned long long)((((short)(0)) > ((unsigned long)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(0xffffffffu)) > ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 297, (unsigned long long)((((int)(0xffffffffu)) > ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 298, (unsigned long long)((~((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 299, (unsigned long long)((((signed char)(~0)) >> 3)));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 300, (unsigned long long)((-((unsigned long long)(0)))));
 { unsigned long long v = (unsigned long long)((((int)(~0u)) & ((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 301, (unsigned long long)((((int)(~0u)) & ((int)(7)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) == ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 302, (unsigned long long)((((short)(32767)) == ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((-((long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 303, (unsigned long long)((-((long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) >= ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 304, (unsigned long long)((((unsigned char)(~0UL)) >= ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 305, (unsigned long long)((((unsigned short)(2)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(127)) < ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 306, (unsigned long long)((((int)(127)) < ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 307, (unsigned long long)((((signed char)(0x80000000u)) >> 7)));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) ^ ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 308, (unsigned long long)((((short)(~0u)) ^ ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 309, (unsigned long long)((~((unsigned long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffff)) ^ ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 310, (unsigned long long)((((unsigned)(0x7fffffff)) ^ ((long)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 311, (unsigned long long)((((signed char)(~0u)) << 15)));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) >= ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 312, (unsigned long long)((((long long)(0xffffffffu)) >= ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((~((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 313, (unsigned long long)((~((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0xffffffffu)) & ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 314, (unsigned long long)((((unsigned)(0xffffffffu)) & ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) + ((long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 315, (unsigned long long)((((int)(-128)) + ((long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) < ((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 316, (unsigned long long)((((int)(32767)) < ((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 317, (unsigned long long)((((int)(32767)) >> 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(255)) > ((unsigned)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 318, (unsigned long long)((((unsigned short)(255)) > ((unsigned)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 319, (unsigned long long)((~((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((long long)(1)) + ((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 320, (unsigned long long)((((long long)(1)) + ((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 321, (unsigned long long)((((signed char)(0xffffffffu)) >> 0)));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 322, (unsigned long long)((~((unsigned long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) * ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 323, (unsigned long long)((((unsigned char)(1)) * ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 324, (unsigned long long)((((unsigned char)(1)) >> 0)));
 { unsigned long long v = (unsigned long long)((~((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 325, (unsigned long long)((~((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((short)(1)) <= ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 326, (unsigned long long)((((short)(1)) <= ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) - ((signed char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 327, (unsigned long long)((((unsigned long long)(0xffffffffu)) - ((signed char)(~0)))));
 { unsigned long long v = (unsigned long long)((((long)(65535)) > ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 328, (unsigned long long)((((long)(65535)) > ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(~0)) == ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 329, (unsigned long long)((((long)(~0)) == ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(2)) * ((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 330, (unsigned long long)((((long long)(2)) * ((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 331, (unsigned long long)((((signed char)(0)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) >= ((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 332, (unsigned long long)((((unsigned short)(31)) >= ((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 333, (unsigned long long)((-((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(2)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 334, (unsigned long long)((((unsigned)(2)) >> 30)));
 { unsigned long long v = (unsigned long long)((((int)(1)) > ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 335, (unsigned long long)((((int)(1)) > ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) <= ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 336, (unsigned long long)((((unsigned long long)(65535)) <= ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) <= ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 337, (unsigned long long)((((short)(~0u)) <= ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 338, (unsigned long long)((-((unsigned long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 339, (unsigned long long)((((unsigned char)(~0UL)) >> 16)));
 { unsigned long long v = (unsigned long long)((((long)(128)) | ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 340, (unsigned long long)((((long)(128)) | ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0UL)) <= ((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 341, (unsigned long long)((((signed char)(~0UL)) <= ((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) & ((short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 342, (unsigned long long)((((signed char)(~0u)) & ((short)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(65535)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 343, (unsigned long long)((((long)(65535)) >> 7)));
 { unsigned long long v = (unsigned long long)((((int)(-128)) * ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 344, (unsigned long long)((((int)(-128)) * ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 345, (unsigned long long)((~((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 346, (unsigned long long)((((unsigned long long)(128)) >> 30)));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffffffffffffL)) == ((unsigned char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 347, (unsigned long long)((((long long)(0x7fffffffffffffffL)) == ((unsigned char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(255)) == ((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 348, (unsigned long long)((((unsigned short)(255)) == ((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 349, (unsigned long long)((((unsigned long)(128)) >> 16)));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffffffffffffL)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 350, (unsigned long long)((((long long)(0x7fffffffffffffffL)) >> 7)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) < ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 351, (unsigned long long)((((unsigned long long)(128)) < ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) * ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 352, (unsigned long long)((((unsigned long long)(-2)) * ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(~0)) < ((unsigned)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 353, (unsigned long long)((((int)(~0)) < ((unsigned)(~0)))));
 { unsigned long long v = (unsigned long long)((((short)(1)) - ((unsigned short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 354, (unsigned long long)((((short)(1)) - ((unsigned short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(2)) + ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 355, (unsigned long long)((((unsigned)(2)) + ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) + ((int)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 356, (unsigned long long)((((unsigned)(-2147483647-1)) + ((int)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) | ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 357, (unsigned long long)((((unsigned short)(0xffffffffu)) | ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 358, (unsigned long long)((((int)(7)) >> 3)));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) + ((unsigned)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 359, (unsigned long long)((((signed char)(-2)) + ((unsigned)(-1)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 360, (unsigned long long)((~((signed char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(2)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 361, (unsigned long long)((((unsigned long)(2)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(~0)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 362, (unsigned long long)((((int)(~0)) >> 31)));
 { unsigned long long v = (unsigned long long)((-((short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 363, (unsigned long long)((-((short)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 364, (unsigned long long)((-((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) < ((long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 365, (unsigned long long)((((signed char)(0)) < ((long long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) + ((signed char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 366, (unsigned long long)((((unsigned long)(7)) + ((signed char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) > ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 367, (unsigned long long)((((unsigned short)(~0)) > ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-128)) - ((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 368, (unsigned long long)((((unsigned char)(-128)) - ((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) * ((unsigned long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 369, (unsigned long long)((((unsigned)(65535)) * ((unsigned long)(-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) & ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 370, (unsigned long long)((((signed char)(-2)) & ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(32767)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 371, (unsigned long long)((((unsigned char)(32767)) >> 1)));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) & ((unsigned char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 372, (unsigned long long)((((signed char)(0x80000000u)) & ((unsigned char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0UL)) & ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 373, (unsigned long long)((((unsigned long)(~0UL)) & ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 374, (unsigned long long)((~((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) * ((short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 375, (unsigned long long)((((unsigned long)(128)) * ((short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) * ((int)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 376, (unsigned long long)((((signed char)(~0)) * ((int)(255)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) != ((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 377, (unsigned long long)((((int)(7)) != ((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2147483647-1)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 378, (unsigned long long)((((unsigned char)(-2147483647-1)) >> 7)));
 { unsigned long long v = (unsigned long long)((-((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 379, (unsigned long long)((-((int)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) | ((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 380, (unsigned long long)((((long)(127)) | ((int)(127)))));
 { unsigned long long v = (unsigned long long)((((long)(1)) > ((short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 381, (unsigned long long)((((long)(1)) > ((short)(255)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2147483647-1)) != ((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 382, (unsigned long long)((((signed char)(-2147483647-1)) != ((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) + ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 383, (unsigned long long)((((signed char)(255)) + ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) * ((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 384, (unsigned long long)((((long)(128)) * ((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((long long)(-1)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 385, (unsigned long long)((((long long)(-1)) >> 1)));
 { unsigned long long v = (unsigned long long)((((int)(-2)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 386, (unsigned long long)((((int)(-2)) >> 7)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) >= ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 387, (unsigned long long)((((unsigned short)(2)) >= ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) > ((long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 388, (unsigned long long)((((signed char)(32767)) > ((long long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 389, (unsigned long long)((-((unsigned long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) ^ ((short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 390, (unsigned long long)((((unsigned long)(128)) ^ ((short)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) + ((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 391, (unsigned long long)((((signed char)(32767)) + ((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) ^ ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 392, (unsigned long long)((((unsigned)(0x80000000u)) ^ ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(65535)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 393, (unsigned long long)((((unsigned short)(65535)) >> 0)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) < ((unsigned long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 394, (unsigned long long)((((unsigned char)(0x80000000u)) < ((unsigned long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) * ((signed char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 395, (unsigned long long)((((short)(127)) * ((signed char)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) + ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 396, (unsigned long long)((((short)(255)) + ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) <= ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 397, (unsigned long long)((((signed char)(-2)) <= ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2147483647-1)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 398, (unsigned long long)((((unsigned long long)(-2147483647-1)) >> 1)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) != ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 399, (unsigned long long)((((unsigned char)(1)) != ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) == ((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 400, (unsigned long long)((((unsigned long long)(128)) == ((long long)(7)))));
 { unsigned long long v = (unsigned long long)((~((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 401, (unsigned long long)((~((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) + ((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 402, (unsigned long long)((((short)(0x80000000u)) + ((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) == ((long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 403, (unsigned long long)((((long)(~0u)) == ((long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-128)) ^ ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 404, (unsigned long long)((((signed char)(-128)) ^ ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((~((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 405, (unsigned long long)((~((long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 406, (unsigned long long)((-((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffff)) - ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 407, (unsigned long long)((((unsigned)(0x7fffffff)) - ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long long)(2)) < ((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 408, (unsigned long long)((((long long)(2)) < ((short)(-128)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 409, (unsigned long long)((-((signed char)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 410, (unsigned long long)((~((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0u)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 411, (unsigned long long)((((unsigned long long)(~0u)) << 0)));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) + ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 412, (unsigned long long)((((int)(-2147483647-1)) + ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 413, (unsigned long long)((((int)(255)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) < ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 414, (unsigned long long)((((unsigned long long)(128)) < ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) | ((unsigned long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 415, (unsigned long long)((((short)(7)) | ((unsigned long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) - ((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 416, (unsigned long long)((((long)(255)) - ((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 417, (unsigned long long)((((long long)(0x80000000u)) >> 7)));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 418, (unsigned long long)((~((unsigned short)(32767)))));
 { unsigned long long v = (unsigned long long)((~((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 419, (unsigned long long)((~((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-128)) < ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 420, (unsigned long long)((((signed char)(-128)) < ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((-((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 421, (unsigned long long)((-((long)(65535)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) | ((unsigned short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 422, (unsigned long long)((((short)(-128)) | ((unsigned short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 423, (unsigned long long)((((int)(255)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x80000000u)) != ((unsigned)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 424, (unsigned long long)((((unsigned long long)(0x80000000u)) != ((unsigned)(1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 425, (unsigned long long)((-((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) & ((long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 426, (unsigned long long)((((short)(-128)) & ((long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) >= ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 427, (unsigned long long)((((unsigned long long)(128)) >= ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 428, (unsigned long long)((-((unsigned long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) < ((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 429, (unsigned long long)((((short)(7)) < ((long)(0)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 430, (unsigned long long)((-((unsigned long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 431, (unsigned long long)((~((unsigned long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 432, (unsigned long long)((((unsigned long long)(65535)) >> 8)));
 { unsigned long long v = (unsigned long long)((((int)(65535)) == ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 433, (unsigned long long)((((int)(65535)) == ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0xffffffffu)) * ((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 434, (unsigned long long)((((unsigned)(0xffffffffu)) * ((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) <= ((int)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 435, (unsigned long long)((((long long)(31)) <= ((int)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 436, (unsigned long long)((-((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 437, (unsigned long long)((-((unsigned long long)(-128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) != ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 438, (unsigned long long)((((signed char)(1)) != ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 439, (unsigned long long)((((int)(255)) >> 16)));
 { unsigned long long v = (unsigned long long)((((long)(32767)) ^ ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 440, (unsigned long long)((((long)(32767)) ^ ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(2)) == ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 441, (unsigned long long)((((unsigned long)(2)) == ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) <= ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 442, (unsigned long long)((((unsigned)(65535)) <= ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) <= ((unsigned short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 443, (unsigned long long)((((short)(0x7fffffff)) <= ((unsigned short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2147483647-1)) ^ ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 444, (unsigned long long)((((unsigned long long)(-2147483647-1)) ^ ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(255)) > ((unsigned char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 445, (unsigned long long)((((unsigned)(255)) > ((unsigned char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 446, (unsigned long long)((((int)(-2147483647-1)) >> 31)));
 { unsigned long long v = (unsigned long long)((((long long)(-2147483647-1)) + ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 447, (unsigned long long)((((long long)(-2147483647-1)) + ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) > ((unsigned long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 448, (unsigned long long)((((unsigned long long)(7)) > ((unsigned long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) >= ((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 449, (unsigned long long)((((signed char)(0)) >= ((long)(0)))));
 { unsigned long long v = (unsigned long long)((~((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 450, (unsigned long long)((~((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0)) < ((signed char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 451, (unsigned long long)((((unsigned long long)(0)) < ((signed char)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0UL)) * ((int)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 452, (unsigned long long)((((unsigned long long)(~0UL)) * ((int)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffff)) * ((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 453, (unsigned long long)((((unsigned long long)(0x7fffffff)) * ((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) * ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 454, (unsigned long long)((((long long)(7)) * ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) + ((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 455, (unsigned long long)((((long long)(0x80000000u)) + ((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-128)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 456, (unsigned long long)((((signed char)(-128)) >> 15)));
 { unsigned long long v = (unsigned long long)((((short)(128)) <= ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 457, (unsigned long long)((((short)(128)) <= ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 458, (unsigned long long)((((unsigned char)(-2)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) <= ((long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 459, (unsigned long long)((((unsigned short)(~0)) <= ((long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(127)) <= ((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 460, (unsigned long long)((((unsigned short)(127)) <= ((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) <= ((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 461, (unsigned long long)((((short)(0)) <= ((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 462, (unsigned long long)((((int)(2)) >> 7)));
 { unsigned long long v = (unsigned long long)((((int)(0xffffffffu)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 463, (unsigned long long)((((int)(0xffffffffu)) << 7)));
 { unsigned long long v = (unsigned long long)((((short)(32767)) | ((short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 464, (unsigned long long)((((short)(32767)) | ((short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(32767)) == ((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 465, (unsigned long long)((((long)(32767)) == ((long long)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 466, (unsigned long long)((-((unsigned)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffffffffffffL)) != ((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 467, (unsigned long long)((((long)(0x7fffffffffffffffL)) != ((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) > ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 468, (unsigned long long)((((int)(127)) > ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 469, (unsigned long long)((((signed char)(31)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(31)) & ((long long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 470, (unsigned long long)((((int)(31)) & ((long long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 471, (unsigned long long)((((short)(32767)) << 16)));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) != ((unsigned long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 472, (unsigned long long)((((int)(-2147483647-1)) != ((unsigned long)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) ^ ((int)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 473, (unsigned long long)((((short)(~0u)) ^ ((int)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) * ((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 474, (unsigned long long)((((long long)(65535)) * ((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 475, (unsigned long long)((~((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((((long)(~0)) == ((signed char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 476, (unsigned long long)((((long)(~0)) == ((signed char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) - ((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 477, (unsigned long long)((((unsigned char)(127)) - ((short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(32767)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 478, (unsigned long long)((((unsigned char)(32767)) << 7)));
 { unsigned long long v = (unsigned long long)((((int)(127)) >= ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 479, (unsigned long long)((((int)(127)) >= ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((~((long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 480, (unsigned long long)((~((long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) > ((short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 481, (unsigned long long)((((unsigned long)(128)) > ((short)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) == ((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 482, (unsigned long long)((((unsigned)(0)) == ((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) <= ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 483, (unsigned long long)((((unsigned)(-1)) <= ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((int)(65535)) > ((short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 485, (unsigned long long)((((int)(65535)) > ((short)(1)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) < ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 486, (unsigned long long)((((short)(127)) < ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((-((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 487, (unsigned long long)((-((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 488, (unsigned long long)((((unsigned char)(1)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-128)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 489, (unsigned long long)((((unsigned char)(-128)) << 15)));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) - ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 490, (unsigned long long)((((long)(~0u)) - ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 491, (unsigned long long)((((unsigned)(0x80000000u)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) & ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 492, (unsigned long long)((((unsigned short)(-2147483647-1)) & ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((signed char)(128)) > ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 493, (unsigned long long)((((signed char)(128)) > ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 494, (unsigned long long)((-((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) > ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 495, (unsigned long long)((((short)(32767)) > ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 496, (unsigned long long)((((int)(31)) << 7)));
 { unsigned long long v = (unsigned long long)((-((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 497, (unsigned long long)((-((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(31)) & ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 498, (unsigned long long)((((unsigned)(31)) & ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 499, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) | ((unsigned long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 500, (unsigned long long)((((unsigned long long)(65535)) | ((unsigned long)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) | ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 501, (unsigned long long)((((signed char)(0xffffffffu)) | ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) - ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 502, (unsigned long long)((((int)(7)) - ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) | ((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 503, (unsigned long long)((((short)(0x80000000u)) | ((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((short)(2)) != ((long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 504, (unsigned long long)((((short)(2)) != ((long long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) != ((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 505, (unsigned long long)((((unsigned char)(~0)) != ((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(-2)) ^ ((unsigned long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 506, (unsigned long long)((((long)(-2)) ^ ((unsigned long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 507, (unsigned long long)((-((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 508, (unsigned long long)((((int)(2)) >> 0)));
 { unsigned long long v = (unsigned long long)((-((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 509, (unsigned long long)((-((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 510, (unsigned long long)((((long long)(7)) >> 15)));
 { unsigned long long v = (unsigned long long)((((short)(-128)) < ((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 511, (unsigned long long)((((short)(-128)) < ((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(127)) <= ((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 512, (unsigned long long)((((unsigned)(127)) <= ((int)(1)))));
 { unsigned long long v = (unsigned long long)((((long)(-2)) >= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 513, (unsigned long long)((((long)(-2)) >= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 514, (unsigned long long)((((short)(~0u)) << 3)));
 { unsigned long long v = (unsigned long long)((-((short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 515, (unsigned long long)((-((short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) >= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 516, (unsigned long long)((((unsigned char)(0x80000000u)) >= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 517, (unsigned long long)((~((unsigned)(1)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) + ((long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 518, (unsigned long long)((((long long)(31)) + ((long)(255)))));
 { unsigned long long v = (unsigned long long)((((long long)(-128)) > ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 519, (unsigned long long)((((long long)(-128)) > ((long)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(65535)) <= ((short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 520, (unsigned long long)((((short)(65535)) <= ((short)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2)) ^ ((unsigned long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 521, (unsigned long long)((((unsigned)(-2)) ^ ((unsigned long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((-((long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 522, (unsigned long long)((-((long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) + ((long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 523, (unsigned long long)((((short)(~0u)) + ((long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(255)) ^ ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 524, (unsigned long long)((((unsigned)(255)) ^ ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) > ((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 525, (unsigned long long)((((unsigned long)(255)) > ((short)(-128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 526, (unsigned long long)((((signed char)(127)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) <= ((unsigned long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 527, (unsigned long long)((((long long)(0x7fffffff)) <= ((unsigned long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) & ((long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 528, (unsigned long long)((((unsigned long)(128)) & ((long)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(127)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 529, (unsigned long long)((((long long)(127)) >> 7)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x7fffffffffffffffL)) <= ((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 530, (unsigned long long)((((unsigned long)(0x7fffffffffffffffL)) <= ((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) == ((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 531, (unsigned long long)((((unsigned char)(~0)) == ((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(31)) >= ((unsigned long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 532, (unsigned long long)((((unsigned char)(31)) >= ((unsigned long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 533, (unsigned long long)((~((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(-1)) - ((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 534, (unsigned long long)((((long)(-1)) - ((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(~0u)) + ((unsigned)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 535, (unsigned long long)((((short)(~0u)) + ((unsigned)(1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 536, (unsigned long long)((-((unsigned)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) - ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 537, (unsigned long long)((((unsigned long)(7)) - ((int)(31)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 538, (unsigned long long)((-((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 539, (unsigned long long)((~((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) >= ((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 540, (unsigned long long)((((signed char)(7)) >= ((int)(127)))));
 { unsigned long long v = (unsigned long long)((~((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 541, (unsigned long long)((~((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) <= ((unsigned char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 542, (unsigned long long)((((unsigned)(32767)) <= ((unsigned char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) >= ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 543, (unsigned long long)((((unsigned char)(127)) >= ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) + ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 544, (unsigned long long)((((unsigned long)(~0)) + ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(2)) < ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 545, (unsigned long long)((((unsigned long)(2)) < ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((~((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 546, (unsigned long long)((~((int)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) * ((int)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 547, (unsigned long long)((((long long)(0x80000000u)) * ((int)(0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 548, (unsigned long long)((~((unsigned long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 549, (unsigned long long)((~((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 550, (unsigned long long)((((unsigned long long)(0xffffffffu)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) < ((unsigned long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 551, (unsigned long long)((((unsigned short)(-2147483647-1)) < ((unsigned long long)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 552, (unsigned long long)((((unsigned short)(31)) << 7)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) ^ ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 553, (unsigned long long)((((unsigned)(-128)) ^ ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) & ((signed char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 554, (unsigned long long)((((unsigned)(-128)) & ((signed char)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) * ((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 555, (unsigned long long)((((signed char)(0x80000000u)) * ((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((((short)(65535)) | ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 556, (unsigned long long)((((short)(65535)) | ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0)) * ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 557, (unsigned long long)((((unsigned)(~0)) * ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 558, (unsigned long long)((((signed char)(7)) >> 1)));
 { unsigned long long v = (unsigned long long)((((int)(31)) ^ ((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 559, (unsigned long long)((((int)(31)) ^ ((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) < ((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 560, (unsigned long long)((((unsigned)(~0UL)) < ((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((long)(1)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 561, (unsigned long long)((((long)(1)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) + ((unsigned short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 562, (unsigned long long)((((unsigned short)(32767)) + ((unsigned short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x80000000u)) | ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 563, (unsigned long long)((((unsigned long)(0x80000000u)) | ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((((short)(2)) | ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 564, (unsigned long long)((((short)(2)) | ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) & ((unsigned long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 565, (unsigned long long)((((int)(0x7fffffffffffffffL)) & ((unsigned long long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0)) ^ ((unsigned char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 566, (unsigned long long)((((unsigned long long)(~0)) ^ ((unsigned char)(-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 567, (unsigned long long)((~((unsigned long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(128)) * ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 568, (unsigned long long)((((unsigned)(128)) * ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(0)) != ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 569, (unsigned long long)((((int)(0)) != ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(255)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 570, (unsigned long long)((((unsigned short)(255)) << 7)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) <= ((short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 571, (unsigned long long)((((signed char)(~0u)) <= ((short)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) > ((short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 572, (unsigned long long)((((unsigned)(0)) > ((short)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) >= ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 573, (unsigned long long)((((signed char)(0)) >= ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(65535)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 574, (unsigned long long)((((signed char)(65535)) << 15)));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 575, (unsigned long long)((((signed char)(1)) >> 15)));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 576, (unsigned long long)((~((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 577, (unsigned long long)((-((signed char)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) + ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 578, (unsigned long long)((((signed char)(~0u)) + ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((short)(31)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 579, (unsigned long long)((((short)(31)) >> 1)));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 580, (unsigned long long)((((unsigned)(32767)) << 31)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-128)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 581, (unsigned long long)((((unsigned long long)(-128)) >> 8)));
 { unsigned long long v = (unsigned long long)((-((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 582, (unsigned long long)((-((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(128)) | ((long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 583, (unsigned long long)((((unsigned long)(128)) | ((long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) > ((int)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 584, (unsigned long long)((((short)(0)) > ((int)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) - ((short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 585, (unsigned long long)((((unsigned)(~0UL)) - ((short)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) < ((unsigned long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 586, (unsigned long long)((((signed char)(31)) < ((unsigned long long)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 587, (unsigned long long)((-((unsigned short)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) ^ ((short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 588, (unsigned long long)((((unsigned)(-1)) ^ ((short)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 589, (unsigned long long)((((unsigned short)(0xffffffffu)) >> 15)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-128)) >= ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 590, (unsigned long long)((((unsigned long)(-128)) >= ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0UL)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 591, (unsigned long long)((((signed char)(~0UL)) << 15)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 592, (unsigned long long)((-((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(0)) >= ((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 593, (unsigned long long)((((long)(0)) >= ((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) == ((unsigned short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 594, (unsigned long long)((((long)(127)) == ((unsigned short)(32767)))));
 { unsigned long long v = (unsigned long long)((-((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 595, (unsigned long long)((-((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 596, (unsigned long long)((~((short)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) & ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 597, (unsigned long long)((((int)(-128)) & ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((-((short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 598, (unsigned long long)((-((short)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 599, (unsigned long long)((~((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) * ((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 600, (unsigned long long)((((unsigned)(0x80000000u)) * ((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((-((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 601, (unsigned long long)((-((int)(7)))));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) ^ ((short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 602, (unsigned long long)((((signed char)(255)) ^ ((short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) ^ ((short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 603, (unsigned long long)((((unsigned char)(0x80000000u)) ^ ((short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(1)) > ((unsigned)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 604, (unsigned long long)((((long)(1)) > ((unsigned)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) <= ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 605, (unsigned long long)((((signed char)(31)) <= ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 606, (unsigned long long)((-((long)(0)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 607, (unsigned long long)((-((unsigned)(7)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) > ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 608, (unsigned long long)((((short)(0x7fffffff)) > ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) - ((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 609, (unsigned long long)((((long long)(~0UL)) - ((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) & ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 610, (unsigned long long)((((long long)(0xffffffffu)) & ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) | ((unsigned char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 611, (unsigned long long)((((unsigned short)(128)) | ((unsigned char)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2)) < ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 612, (unsigned long long)((((unsigned char)(-2)) < ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 613, (unsigned long long)((((unsigned)(0)) >> 30)));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) ^ ((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 614, (unsigned long long)((((long long)(0x7fffffff)) ^ ((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) == ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 615, (unsigned long long)((((long long)(65535)) == ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) < ((short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 616, (unsigned long long)((((long)(~0UL)) < ((short)(0)))));
 { unsigned long long v = (unsigned long long)((~((int)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 617, (unsigned long long)((~((int)(65535)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 618, (unsigned long long)((-((unsigned char)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 619, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 620, (unsigned long long)((((unsigned long)(0)) >> 30)));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 621, (unsigned long long)((~((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 622, (unsigned long long)((-((long)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 623, (unsigned long long)((((int)(-128)) << 31)));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 624, (unsigned long long)((~((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0)) * ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 625, (unsigned long long)((((unsigned)(~0)) * ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(32767)) * ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 626, (unsigned long long)((((unsigned char)(32767)) * ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 627, (unsigned long long)((~((unsigned)(-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 628, (unsigned long long)((~((unsigned long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 629, (unsigned long long)((~((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 630, (unsigned long long)((((long)(0x7fffffff)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) > ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 631, (unsigned long long)((((unsigned)(-2147483647-1)) > ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 632, (unsigned long long)((-((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 633, (unsigned long long)((((unsigned char)(~0UL)) << 3)));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) & ((short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 634, (unsigned long long)((((signed char)(32767)) & ((short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 635, (unsigned long long)((~((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) | ((signed char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 636, (unsigned long long)((((int)(0x7fffffffffffffffL)) | ((signed char)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-1)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 637, (unsigned long long)((((signed char)(-1)) >> 8)));
 { unsigned long long v = (unsigned long long)((((int)(128)) > ((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 638, (unsigned long long)((((int)(128)) > ((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) | ((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 639, (unsigned long long)((((unsigned long)(-2)) | ((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(1)) + ((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 640, (unsigned long long)((((unsigned long long)(1)) + ((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffff)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 641, (unsigned long long)((((int)(0x7fffffff)) >> 8)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 642, (unsigned long long)((-((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 643, (unsigned long long)((((unsigned short)(32767)) << 15)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) != ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 644, (unsigned long long)((((unsigned char)(65535)) != ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) != ((unsigned char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 645, (unsigned long long)((((signed char)(~0)) != ((unsigned char)(~0)))));
 { unsigned long long v = (unsigned long long)((~((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 646, (unsigned long long)((~((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) + ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 647, (unsigned long long)((((unsigned long)(0xffffffffu)) + ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(65535)) > ((unsigned short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 648, (unsigned long long)((((unsigned short)(65535)) > ((unsigned short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 649, (unsigned long long)((((int)(-128)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) - ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 650, (unsigned long long)((((unsigned short)(~0)) - ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 651, (unsigned long long)((~((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) >= ((unsigned)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 652, (unsigned long long)((((unsigned short)(0xffffffffu)) >= ((unsigned)(1)))));
 { unsigned long long v = (unsigned long long)((~((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 653, (unsigned long long)((~((long)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) + ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 654, (unsigned long long)((((short)(-128)) + ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(128)) ^ ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 655, (unsigned long long)((((short)(128)) ^ ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) == ((int)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 656, (unsigned long long)((((long)(255)) == ((int)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 657, (unsigned long long)((~((signed char)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) + ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 658, (unsigned long long)((((long)(128)) + ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 659, (unsigned long long)((-((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 660, (unsigned long long)((-((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 661, (unsigned long long)((((unsigned)(0x80000000u)) << 15)));
 { unsigned long long v = (unsigned long long)((~((long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 662, (unsigned long long)((~((long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) >= ((int)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 663, (unsigned long long)((((signed char)(127)) >= ((int)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0u)) >= ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 664, (unsigned long long)((((unsigned short)(~0u)) >= ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) > ((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 665, (unsigned long long)((((unsigned long)(-2)) > ((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 666, (unsigned long long)((~((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 667, (unsigned long long)((((unsigned long)(0)) >> 3)));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 668, (unsigned long long)((~((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(-2147483647-1)) & ((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 669, (unsigned long long)((((short)(-2147483647-1)) & ((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 670, (unsigned long long)((((unsigned char)(0x7fffffff)) >> 8)));
 { unsigned long long v = (unsigned long long)((((long)(1)) != ((short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 671, (unsigned long long)((((long)(1)) != ((short)(31)))));
 { unsigned long long v = (unsigned long long)((((int)(~0)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 672, (unsigned long long)((((int)(~0)) >> 3)));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) > ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 673, (unsigned long long)((((int)(0x7fffffffffffffffL)) > ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) > ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 674, (unsigned long long)((((unsigned short)(1)) > ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 675, (unsigned long long)((((int)(~0UL)) >> 7)));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 676, (unsigned long long)((((short)(0x7fffffff)) << 1)));
 { unsigned long long v = (unsigned long long)((-((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 677, (unsigned long long)((-((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((long long)(255)) != ((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 678, (unsigned long long)((((long long)(255)) != ((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 679, (unsigned long long)((~((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) != ((unsigned long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 680, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) != ((unsigned long long)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(~0)) <= ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 681, (unsigned long long)((((int)(~0)) <= ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 682, (unsigned long long)((-((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((int)(-1)) != ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 683, (unsigned long long)((((int)(-1)) != ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) | ((unsigned)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 684, (unsigned long long)((((unsigned short)(32767)) | ((unsigned)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 685, (unsigned long long)((((unsigned char)(0x80000000u)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x80000000u)) < ((long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 686, (unsigned long long)((((unsigned long long)(0x80000000u)) < ((long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffff)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 687, (unsigned long long)((((unsigned long long)(0x7fffffff)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) - ((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 688, (unsigned long long)((((unsigned char)(-1)) - ((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) | ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 689, (unsigned long long)((((unsigned)(~0UL)) | ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) | ((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 690, (unsigned long long)((((unsigned char)(127)) | ((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) * ((long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 691, (unsigned long long)((((long long)(7)) * ((long long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(1)) & ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 692, (unsigned long long)((((unsigned long long)(1)) & ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((int)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 693, (unsigned long long)((-((int)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 694, (unsigned long long)((~((unsigned short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 695, (unsigned long long)((((signed char)(1)) << 7)));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 696, (unsigned long long)((-((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) <= ((long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 697, (unsigned long long)((((long)(~0u)) <= ((long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) <= ((unsigned char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 698, (unsigned long long)((((unsigned char)(~0)) <= ((unsigned char)(-2)))));
 { unsigned long long v = (unsigned long long)((((long long)(127)) - ((signed char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 699, (unsigned long long)((((long long)(127)) - ((signed char)(2)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 700, (unsigned long long)((~((signed char)(~0u)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 701, (unsigned long long)((-((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) & ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 702, (unsigned long long)((((signed char)(0x7fffffff)) & ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((short)(-1)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 703, (unsigned long long)((((short)(-1)) << 3)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 704, (unsigned long long)((-((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 705, (unsigned long long)((((unsigned long)(0xffffffffu)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) >= ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 706, (unsigned long long)((((unsigned short)(32767)) >= ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 707, (unsigned long long)((((unsigned)(-1)) << 30)));
 { unsigned long long v = (unsigned long long)((~((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 708, (unsigned long long)((~((int)(1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 709, (unsigned long long)((~((unsigned long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 710, (unsigned long long)((((long long)(~0)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(127)) < ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 711, (unsigned long long)((((int)(127)) < ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) == ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 712, (unsigned long long)((((unsigned short)(~0)) == ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) > ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 713, (unsigned long long)((((unsigned)(65535)) > ((long)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffff)) != ((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 714, (unsigned long long)((((unsigned)(0x7fffffff)) != ((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) <= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 715, (unsigned long long)((((unsigned long long)(7)) <= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) - ((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 716, (unsigned long long)((((int)(31)) - ((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) ^ ((long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 717, (unsigned long long)((((unsigned)(0x80000000u)) ^ ((long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) < ((int)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 718, (unsigned long long)((((unsigned char)(-1)) < ((int)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2)) * ((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 719, (unsigned long long)((((unsigned short)(-2)) * ((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long)(-128)) & ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 720, (unsigned long long)((((long)(-128)) & ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) < ((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 721, (unsigned long long)((((unsigned)(65535)) < ((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) + ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 722, (unsigned long long)((((unsigned long long)(-1)) + ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) > ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 723, (unsigned long long)((((short)(127)) > ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 724, (unsigned long long)((((int)(7)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) ^ ((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 725, (unsigned long long)((((short)(0x7fffffff)) ^ ((int)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) >= ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 726, (unsigned long long)((((unsigned long)(255)) >= ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((((long)(1)) ^ ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 727, (unsigned long long)((((long)(1)) ^ ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) | ((signed char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 728, (unsigned long long)((((signed char)(7)) | ((signed char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0u)) ^ ((short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 729, (unsigned long long)((((long long)(~0u)) ^ ((short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) <= ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 730, (unsigned long long)((((unsigned long)(0)) <= ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(1)) <= ((long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 731, (unsigned long long)((((unsigned long long)(1)) <= ((long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) < ((unsigned short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 732, (unsigned long long)((((int)(255)) < ((unsigned short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) >= ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 733, (unsigned long long)((((long)(~0UL)) >= ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 734, (unsigned long long)((~((unsigned)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 735, (unsigned long long)((~((unsigned long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) < ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 736, (unsigned long long)((((unsigned short)(1)) < ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((short)(1)) == ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 737, (unsigned long long)((((short)(1)) == ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 738, (unsigned long long)((~((unsigned)(128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 739, (unsigned long long)((-((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) == ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 740, (unsigned long long)((((long)(128)) == ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 741, (unsigned long long)((-((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2147483647-1)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 742, (unsigned long long)((((unsigned long long)(-2147483647-1)) << 15)));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffffffffffffL)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 743, (unsigned long long)((((short)(0x7fffffffffffffffL)) << 16)));
 { unsigned long long v = (unsigned long long)((((int)(32767)) | ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 744, (unsigned long long)((((int)(32767)) | ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) >= ((int)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 745, (unsigned long long)((((unsigned char)(0x80000000u)) >= ((int)(0)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 746, (unsigned long long)((-((unsigned long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) <= ((unsigned short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 747, (unsigned long long)((((int)(2)) <= ((unsigned short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 748, (unsigned long long)((((long)(255)) >> 1)));
 { unsigned long long v = (unsigned long long)((((long)(65535)) ^ ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 749, (unsigned long long)((((long)(65535)) ^ ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(31)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 750, (unsigned long long)((((unsigned)(31)) >> 16)));
 { unsigned long long v = (unsigned long long)((-((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 751, (unsigned long long)((-((short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 752, (unsigned long long)((((unsigned char)(0)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) > ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 753, (unsigned long long)((((unsigned short)(128)) > ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 754, (unsigned long long)((~((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 755, (unsigned long long)((((long)(31)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) & ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 756, (unsigned long long)((((unsigned char)(~0u)) & ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(7)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 757, (unsigned long long)((((unsigned short)(7)) >> 1)));
 { unsigned long long v = (unsigned long long)((~((signed char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 758, (unsigned long long)((~((signed char)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 759, (unsigned long long)((((unsigned)(0)) >> 3)));
 { unsigned long long v = (unsigned long long)((((int)(1)) <= ((long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 760, (unsigned long long)((((int)(1)) <= ((long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) & ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 761, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) & ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) & ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 762, (unsigned long long)((((int)(-128)) & ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(255)) + ((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 763, (unsigned long long)((((long long)(255)) + ((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) ^ ((short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 764, (unsigned long long)((((unsigned short)(0)) ^ ((short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(2)) == ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 765, (unsigned long long)((((unsigned char)(2)) == ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 766, (unsigned long long)((((long long)(0x7fffffff)) >> 0)));
 { unsigned long long v = (unsigned long long)((((long long)(128)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 767, (unsigned long long)((((long long)(128)) >> 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x80000000u)) & ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 768, (unsigned long long)((((unsigned long)(0x80000000u)) & ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 769, (unsigned long long)((((unsigned char)(-1)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) >= ((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 770, (unsigned long long)((((unsigned long)(-2)) >= ((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(~0u)) & ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 771, (unsigned long long)((((int)(~0u)) & ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) < ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 772, (unsigned long long)((((long)(~0UL)) < ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0)) ^ ((short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 773, (unsigned long long)((((unsigned)(~0)) ^ ((short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 774, (unsigned long long)((((int)(1)) << 16)));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 775, (unsigned long long)((~((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 776, (unsigned long long)((-((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(31)) | ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 777, (unsigned long long)((((unsigned)(31)) | ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(-2)) + ((long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 778, (unsigned long long)((((long long)(-2)) + ((long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 779, (unsigned long long)((((unsigned short)(-2147483647-1)) << 16)));
 { unsigned long long v = (unsigned long long)((((long)(31)) >= ((short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 780, (unsigned long long)((((long)(31)) >= ((short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) - ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 781, (unsigned long long)((((unsigned long long)(65535)) - ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) - ((signed char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 782, (unsigned long long)((((unsigned long)(-2)) - ((signed char)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 783, (unsigned long long)((~((unsigned)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) ^ ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 784, (unsigned long long)((((unsigned long)(0)) ^ ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((~((long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 785, (unsigned long long)((~((long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) > ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 786, (unsigned long long)((((unsigned short)(0x80000000u)) > ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 787, (unsigned long long)((~((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((short)(~0UL)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 788, (unsigned long long)((((short)(~0UL)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) - ((short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 789, (unsigned long long)((((unsigned long long)(7)) - ((short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) >= ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 790, (unsigned long long)((((unsigned short)(0)) >= ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 791, (unsigned long long)((-((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) & ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 792, (unsigned long long)((((unsigned short)(1)) & ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) == ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 793, (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) == ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) - ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 794, (unsigned long long)((((int)(31)) - ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(31)) < ((short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 795, (unsigned long long)((((unsigned char)(31)) < ((short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 796, (unsigned long long)((-((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 797, (unsigned long long)((((signed char)(0)) << 1)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) > ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 798, (unsigned long long)((((signed char)(~0u)) > ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) < ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 799, (unsigned long long)((((signed char)(-2)) < ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 800, (unsigned long long)((((unsigned long)(7)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 801, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) | ((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 802, (unsigned long long)((((unsigned char)(7)) | ((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 803, (unsigned long long)((((int)(31)) << 15)));
 { unsigned long long v = (unsigned long long)((((signed char)(2)) >= ((unsigned char)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 804, (unsigned long long)((((signed char)(2)) >= ((unsigned char)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2147483647-1)) == ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 805, (unsigned long long)((((unsigned long long)(-2147483647-1)) == ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 806, (unsigned long long)((-((unsigned long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 807, (unsigned long long)((((unsigned char)(1)) >> 3)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) >= ((short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 808, (unsigned long long)((((signed char)(~0u)) >= ((short)(255)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) == ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 809, (unsigned long long)((((short)(255)) == ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 810, (unsigned long long)((-((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 811, (unsigned long long)((~((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) < ((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 812, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) < ((long)(0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 813, (unsigned long long)((~((unsigned)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-1)) ^ ((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 814, (unsigned long long)((((unsigned char)(-1)) ^ ((long long)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(32767)) != ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 815, (unsigned long long)((((long)(32767)) != ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(-2147483647-1)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 816, (unsigned long long)((((short)(-2147483647-1)) << 31)));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 817, (unsigned long long)((((long)(~0UL)) >> 7)));
 { unsigned long long v = (unsigned long long)((-((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 818, (unsigned long long)((-((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 819, (unsigned long long)((((short)(0x80000000u)) >> 8)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) & ((unsigned)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 820, (unsigned long long)((((unsigned short)(128)) & ((unsigned)(0)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 821, (unsigned long long)((((int)(~0UL)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(65535)) >= ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 822, (unsigned long long)((((unsigned long long)(65535)) >= ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0)) * ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 823, (unsigned long long)((((unsigned char)(0)) * ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((-((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 824, (unsigned long long)((-((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((int)(-1)) == ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 825, (unsigned long long)((((int)(-1)) == ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((~((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 826, (unsigned long long)((~((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-128)) & ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 827, (unsigned long long)((((unsigned long)(-128)) & ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(32767)) + ((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 828, (unsigned long long)((((unsigned char)(32767)) + ((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 829, (unsigned long long)((((unsigned short)(2)) >> 8)));
 { unsigned long long v = (unsigned long long)((((short)(31)) + ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 830, (unsigned long long)((((short)(31)) + ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) & ((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 831, (unsigned long long)((((long)(~0UL)) & ((int)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) * ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 832, (unsigned long long)((((signed char)(255)) * ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) >= ((unsigned)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 833, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) >= ((unsigned)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) - ((unsigned)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 834, (unsigned long long)((((int)(32767)) - ((unsigned)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 835, (unsigned long long)((-((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 836, (unsigned long long)((~((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((~((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 837, (unsigned long long)((~((long)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 838, (unsigned long long)((((int)(1)) << 15)));
 { unsigned long long v = (unsigned long long)((((int)(0xffffffffu)) - ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 839, (unsigned long long)((((int)(0xffffffffu)) - ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) != ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 840, (unsigned long long)((((unsigned long)(0xffffffffu)) != ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) - ((short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 841, (unsigned long long)((((unsigned long)(127)) - ((short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) & ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 842, (unsigned long long)((((unsigned short)(128)) & ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) != ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 843, (unsigned long long)((((unsigned)(1)) != ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0u)) == ((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 844, (unsigned long long)((((unsigned short)(~0u)) == ((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((long long)(127)) ^ ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 845, (unsigned long long)((((long long)(127)) ^ ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) != ((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 846, (unsigned long long)((((unsigned short)(2)) != ((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) & ((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 847, (unsigned long long)((((short)(0x80000000u)) & ((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 848, (unsigned long long)((((int)(2)) >> 30)));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 849, (unsigned long long)((((int)(-2147483647-1)) << 31)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x7fffffffffffffffL)) != ((signed char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 850, (unsigned long long)((((unsigned long)(0x7fffffffffffffffL)) != ((signed char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0UL)) ^ ((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 851, (unsigned long long)((((unsigned long long)(~0UL)) ^ ((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0UL)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 852, (unsigned long long)((((signed char)(~0UL)) >> 0)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2)) * ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 853, (unsigned long long)((((unsigned char)(-2)) * ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) - ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 854, (unsigned long long)((((unsigned short)(-128)) - ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((long)(-1)) != ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 855, (unsigned long long)((((long)(-1)) != ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) >= ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 856, (unsigned long long)((((unsigned short)(0xffffffffu)) >= ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0u)) != ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 857, (unsigned long long)((((unsigned long)(~0u)) != ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) ^ ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 858, (unsigned long long)((((unsigned short)(0x80000000u)) ^ ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-1)) >= ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 859, (unsigned long long)((((signed char)(-1)) >= ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) + ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 860, (unsigned long long)((((signed char)(32767)) + ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((short)(128)) < ((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 861, (unsigned long long)((((short)(128)) < ((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) - ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 862, (unsigned long long)((((long long)(31)) - ((long)(128)))));
 { unsigned long long v = (unsigned long long)((-((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 863, (unsigned long long)((-((int)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) == ((unsigned long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 864, (unsigned long long)((((short)(-128)) == ((unsigned long long)(1)))));
 { unsigned long long v = (unsigned long long)((((short)(~0)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 865, (unsigned long long)((((short)(~0)) << 8)));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffff)) - ((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 866, (unsigned long long)((((short)(0x7fffffff)) - ((int)(7)))));
 { unsigned long long v = (unsigned long long)((((signed char)(2)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 867, (unsigned long long)((((signed char)(2)) << 3)));
 { unsigned long long v = (unsigned long long)((~((long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 868, (unsigned long long)((~((long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) > ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 869, (unsigned long long)((((long long)(7)) > ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((-((long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 870, (unsigned long long)((-((long long)(32767)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 871, (unsigned long long)((~((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 872, (unsigned long long)((((unsigned long long)(-1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((long long)(2)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 873, (unsigned long long)((((long long)(2)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) >= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 874, (unsigned long long)((((unsigned)(0x80000000u)) >= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((-((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 875, (unsigned long long)((-((short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) * ((unsigned short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 876, (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) * ((unsigned short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 877, (unsigned long long)((((unsigned short)(32767)) << 15)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) * ((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 878, (unsigned long long)((((unsigned short)(128)) * ((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) <= ((unsigned long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 879, (unsigned long long)((((long)(0x7fffffff)) <= ((unsigned long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) >= ((unsigned)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 880, (unsigned long long)((((unsigned long)(~0)) >= ((unsigned)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long)(-1)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 881, (unsigned long long)((((long)(-1)) >> 3)));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 882, (unsigned long long)((~((unsigned)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) | ((unsigned short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 883, (unsigned long long)((((unsigned short)(~0)) | ((unsigned short)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) > ((short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 884, (unsigned long long)((((int)(2)) > ((short)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) == ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 885, (unsigned long long)((((unsigned long long)(-2)) == ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(0)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 886, (unsigned long long)((((long long)(0)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-1)) >= ((signed char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 887, (unsigned long long)((((unsigned short)(-1)) >= ((signed char)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) - ((signed char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 888, (unsigned long long)((((unsigned short)(0)) - ((signed char)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) ^ ((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 889, (unsigned long long)((((unsigned short)(0xffffffffu)) ^ ((short)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 890, (unsigned long long)((~((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(2)) - ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 891, (unsigned long long)((((unsigned)(2)) - ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) >= ((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 892, (unsigned long long)((((unsigned char)(1)) >= ((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) <= ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 893, (unsigned long long)((((unsigned)(-2147483647-1)) <= ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) >= ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 894, (unsigned long long)((((long long)(31)) >= ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 895, (unsigned long long)((~((signed char)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) >= ((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 896, (unsigned long long)((((unsigned char)(~0)) >= ((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) > ((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 897, (unsigned long long)((((unsigned long)(127)) > ((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x7fffffff)) <= ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 898, (unsigned long long)((((unsigned long)(0x7fffffff)) <= ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0UL)) | ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 899, (unsigned long long)((((unsigned short)(~0UL)) | ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long long)(-2147483647-1)) + ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 900, (unsigned long long)((((long long)(-2147483647-1)) + ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) & ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 901, (unsigned long long)((((signed char)(0)) & ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) | ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 902, (unsigned long long)((((unsigned long)(-2)) | ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(-1)) ^ ((short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 903, (unsigned long long)((((int)(-1)) ^ ((short)(1)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 904, (unsigned long long)((((int)(-128)) >> 0)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) * ((int)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 905, (unsigned long long)((((unsigned char)(1)) * ((int)(-128)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) - ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 906, (unsigned long long)((((short)(0x80000000u)) - ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(32767)) - ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 907, (unsigned long long)((((long long)(32767)) - ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) - ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 908, (unsigned long long)((((unsigned char)(~0u)) - ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) != ((long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 909, (unsigned long long)((((int)(127)) != ((long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffffffffffffL)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 910, (unsigned long long)((((long)(0x7fffffffffffffffL)) << 15)));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 911, (unsigned long long)((-((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffffffffffffL)) > ((signed char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 912, (unsigned long long)((((short)(0x7fffffffffffffffL)) > ((signed char)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 913, (unsigned long long)((~((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) >= ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 914, (unsigned long long)((((unsigned)(-2147483647-1)) >= ((long)(2)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 915, (unsigned long long)((-((unsigned char)(1)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) < ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 916, (unsigned long long)((((short)(7)) < ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) == ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 917, (unsigned long long)((((unsigned long long)(-1)) == ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(7)) < ((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 918, (unsigned long long)((((unsigned)(7)) < ((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) * ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 919, (unsigned long long)((((unsigned char)(128)) * ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x80000000u)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 920, (unsigned long long)((((unsigned long long)(0x80000000u)) << 3)));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 921, (unsigned long long)((~((unsigned long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 922, (unsigned long long)((~((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) >= ((unsigned long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 923, (unsigned long long)((((short)(-128)) >= ((unsigned long long)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 924, (unsigned long long)((~((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 925, (unsigned long long)((((unsigned short)(32767)) << 8)));
 { unsigned long long v = (unsigned long long)((~((signed char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 926, (unsigned long long)((~((signed char)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 927, (unsigned long long)((((int)(255)) >> 16)));
 { unsigned long long v = (unsigned long long)((-((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 928, (unsigned long long)((-((int)(127)))));
 { unsigned long long v = (unsigned long long)((~((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 929, (unsigned long long)((~((long)(127)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) ^ ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 930, (unsigned long long)((((short)(255)) ^ ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) >= ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 931, (unsigned long long)((((long)(255)) >= ((long)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 932, (unsigned long long)((~((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((short)(~0UL)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 933, (unsigned long long)((((short)(~0UL)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 934, (unsigned long long)((((unsigned)(0x80000000u)) << 15)));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 935, (unsigned long long)((~((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 936, (unsigned long long)((((signed char)(32767)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0UL)) != ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 937, (unsigned long long)((((unsigned short)(~0UL)) != ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((~((long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 938, (unsigned long long)((~((long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-128)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 939, (unsigned long long)((((unsigned long long)(-128)) >> 8)));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 940, (unsigned long long)((-((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) > ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 941, (unsigned long long)((((long long)(0xffffffffu)) > ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2)) > ((unsigned short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 942, (unsigned long long)((((unsigned short)(-2)) > ((unsigned short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) == ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 943, (unsigned long long)((((unsigned char)(1)) == ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) | ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 944, (unsigned long long)((((signed char)(0x7fffffff)) | ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((long long)(7)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 945, (unsigned long long)((((long long)(7)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 946, (unsigned long long)((((unsigned)(-1)) >> 1)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(255)) * ((unsigned)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 947, (unsigned long long)((((unsigned short)(255)) * ((unsigned)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2147483647-1)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 948, (unsigned long long)((((unsigned long)(-2147483647-1)) >> 3)));
 { unsigned long long v = (unsigned long long)((-((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 949, (unsigned long long)((-((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0)) + ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 950, (unsigned long long)((((long long)(~0)) + ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 951, (unsigned long long)((~((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) * ((long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 952, (unsigned long long)((((unsigned short)(0x80000000u)) * ((long long)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) >= ((unsigned long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 953, (unsigned long long)((((short)(0)) >= ((unsigned long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) < ((unsigned long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 954, (unsigned long long)((((int)(128)) < ((unsigned long long)(127)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 955, (unsigned long long)((~((unsigned long)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffffffffffffL)) * ((unsigned short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 956, (unsigned long long)((((short)(0x7fffffffffffffffL)) * ((unsigned short)(128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 957, (unsigned long long)((-((unsigned short)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) == ((unsigned long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 958, (unsigned long long)((((unsigned char)(~0u)) == ((unsigned long)(-2)))));
 { unsigned long long v = (unsigned long long)((((long long)(0xffffffffu)) - ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 959, (unsigned long long)((((long long)(0xffffffffu)) - ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) * ((long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 960, (unsigned long long)((((unsigned char)(0x7fffffff)) * ((long long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 961, (unsigned long long)((((unsigned short)(-128)) << 7)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffff)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 962, (unsigned long long)((((unsigned short)(0x7fffffff)) >> 8)));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) <= ((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 963, (unsigned long long)((((short)(0x80000000u)) <= ((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) != ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 964, (unsigned long long)((((unsigned)(-2147483647-1)) != ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 965, (unsigned long long)((-((unsigned long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) * ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 966, (unsigned long long)((((unsigned long)(-2)) * ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long long)(127)) == ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 967, (unsigned long long)((((long long)(127)) == ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 968, (unsigned long long)((((unsigned char)(7)) >> 15)));
 { unsigned long long v = (unsigned long long)((((long)(0x80000000u)) + ((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 969, (unsigned long long)((((long)(0x80000000u)) + ((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2147483647-1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 970, (unsigned long long)((((unsigned long)(-2147483647-1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 971, (unsigned long long)((((unsigned long long)(-1)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) & ((long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 972, (unsigned long long)((((unsigned)(-128)) & ((long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) * ((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 973, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) * ((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 974, (unsigned long long)((((int)(31)) >> 30)));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 975, (unsigned long long)((~((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 976, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 977, (unsigned long long)((((unsigned)(65535)) << 8)));
 { unsigned long long v = (unsigned long long)((~((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 978, (unsigned long long)((~((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((long long)(128)) != ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 979, (unsigned long long)((((long long)(128)) != ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) + ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 980, (unsigned long long)((((short)(0)) + ((long)(2)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) == ((short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 981, (unsigned long long)((((short)(255)) == ((short)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) - ((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 982, (unsigned long long)((((int)(7)) - ((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(-2)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 983, (unsigned long long)((((short)(-2)) >> 16)));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 984, (unsigned long long)((-((unsigned char)(~0u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) + ((unsigned char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 985, (unsigned long long)((((signed char)(1)) + ((unsigned char)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(7)) * ((short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 986, (unsigned long long)((((unsigned)(7)) * ((short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) == ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 987, (unsigned long long)((((unsigned short)(32767)) == ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffff)) != ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 988, (unsigned long long)((((unsigned)(0x7fffffff)) != ((long)(128)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 989, (unsigned long long)((~((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x80000000u)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 990, (unsigned long long)((((unsigned)(0x80000000u)) >> 0)));
 { unsigned long long v = (unsigned long long)((((long long)(0)) + ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 991, (unsigned long long)((((long long)(0)) + ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 992, (unsigned long long)((-((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2147483647-1)) >= ((long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 993, (unsigned long long)((((signed char)(-2147483647-1)) >= ((long long)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) >= ((short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 994, (unsigned long long)((((long)(~0UL)) >= ((short)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(32767)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 995, (unsigned long long)((((long long)(32767)) >> 7)));
 { unsigned long long v = (unsigned long long)((-((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 996, (unsigned long long)((-((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-128)) & ((short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 997, (unsigned long long)((((unsigned long long)(-128)) & ((short)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0)) < ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 998, (unsigned long long)((((unsigned long long)(~0)) < ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) < ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 999, (unsigned long long)((((int)(-128)) < ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1000, (unsigned long long)((-((unsigned long)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) | ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1001, (unsigned long long)((((signed char)(0x7fffffff)) | ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffff)) * ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1002, (unsigned long long)((((unsigned long long)(0x7fffffff)) * ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1003, (unsigned long long)((((unsigned char)(128)) >> 16)));
 { unsigned long long v = (unsigned long long)((((int)(0x80000000u)) + ((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1004, (unsigned long long)((((int)(0x80000000u)) + ((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1005, (unsigned long long)((((unsigned long)(-2)) >> 8)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) <= ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1006, (unsigned long long)((((unsigned short)(-2147483647-1)) <= ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) >= ((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1007, (unsigned long long)((((int)(~0UL)) >= ((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1008, (unsigned long long)((~((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((int)(~0u)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1009, (unsigned long long)((((int)(~0u)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long)(128)) != ((unsigned short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1010, (unsigned long long)((((long)(128)) != ((unsigned short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(2)) <= ((unsigned char)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1011, (unsigned long long)((((signed char)(2)) <= ((unsigned char)(1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1012, (unsigned long long)((~((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1013, (unsigned long long)((~((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2147483647-1)) * ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1014, (unsigned long long)((((unsigned char)(-2147483647-1)) * ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(127)) + ((unsigned long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1015, (unsigned long long)((((unsigned short)(127)) + ((unsigned long)(128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1016, (unsigned long long)((-((unsigned short)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1017, (unsigned long long)((~((unsigned char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1018, (unsigned long long)((-((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1019, (unsigned long long)((((unsigned)(65535)) << 30)));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) == ((short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1020, (unsigned long long)((((int)(-2147483647-1)) == ((short)(7)))));
 { unsigned long long v = (unsigned long long)((((short)(0xffffffffu)) | ((short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1021, (unsigned long long)((((short)(0xffffffffu)) | ((short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) <= ((unsigned)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1022, (unsigned long long)((((unsigned long long)(7)) <= ((unsigned)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) - ((short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1023, (unsigned long long)((((unsigned)(-128)) - ((short)(7)))));
 { unsigned long long v = (unsigned long long)((-((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1024, (unsigned long long)((-((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffffffffffffL)) + ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1025, (unsigned long long)((((long)(0x7fffffffffffffffL)) + ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1026, (unsigned long long)((-((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) > ((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1027, (unsigned long long)((((unsigned long)(~0)) > ((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-1)) & ((long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1028, (unsigned long long)((((unsigned short)(-1)) & ((long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) + ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1029, (unsigned long long)((((int)(127)) + ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(2)) > ((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1030, (unsigned long long)((((unsigned short)(2)) > ((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1031, (unsigned long long)((-((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) == ((unsigned long long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1032, (unsigned long long)((((unsigned short)(0)) == ((unsigned long long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-128)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1033, (unsigned long long)((((unsigned char)(-128)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) & ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1034, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) & ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1035, (unsigned long long)((-((short)(7)))));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1036, (unsigned long long)((((int)(-2147483647-1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) >= ((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1037, (unsigned long long)((((signed char)(~0u)) >= ((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) > ((long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1038, (unsigned long long)((((int)(31)) > ((long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1039, (unsigned long long)((((signed char)(1)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) ^ ((unsigned)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1040, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) ^ ((unsigned)(31)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) * ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1041, (unsigned long long)((((int)(31)) * ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) <= ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1042, (unsigned long long)((((unsigned char)(7)) <= ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) < ((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1043, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) < ((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) + ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1044, (unsigned long long)((((signed char)(127)) + ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1045, (unsigned long long)((~((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffff)) + ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1046, (unsigned long long)((((unsigned long long)(0x7fffffff)) + ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) + ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1047, (unsigned long long)((((unsigned short)(0x80000000u)) + ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) ^ ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1048, (unsigned long long)((((unsigned long long)(-2)) ^ ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) | ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1049, (unsigned long long)((((unsigned char)(~0UL)) | ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1050, (unsigned long long)((((unsigned char)(0x80000000u)) >> 3)));
 { unsigned long long v = (unsigned long long)((((long)(7)) * ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1051, (unsigned long long)((((long)(7)) * ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1052, (unsigned long long)((-((unsigned long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((short)(255)) + ((signed char)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1053, (unsigned long long)((((short)(255)) + ((signed char)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2)) & ((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1054, (unsigned long long)((((unsigned char)(-2)) & ((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) != ((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1055, (unsigned long long)((((unsigned short)(128)) != ((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(65535)) - ((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1056, (unsigned long long)((((signed char)(65535)) - ((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(32767)) > ((int)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1057, (unsigned long long)((((long long)(32767)) > ((int)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) == ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1058, (unsigned long long)((((unsigned)(1)) == ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(2)) & ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1059, (unsigned long long)((((unsigned char)(2)) & ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(65535)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1060, (unsigned long long)((((int)(65535)) << 8)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) <= ((unsigned long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1061, (unsigned long long)((((unsigned char)(~0)) <= ((unsigned long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(31)) * ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1062, (unsigned long long)((((unsigned long)(31)) * ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1063, (unsigned long long)((((signed char)(~0)) << 1)));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) >= ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1064, (unsigned long long)((((unsigned)(1)) >= ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(-1)) | ((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1065, (unsigned long long)((((int)(-1)) | ((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((short)(0x80000000u)) - ((unsigned long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1066, (unsigned long long)((((short)(0x80000000u)) - ((unsigned long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1067, (unsigned long long)((-((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) & ((unsigned char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1068, (unsigned long long)((((int)(7)) & ((unsigned char)(65535)))));
 { unsigned long long v = (unsigned long long)((((signed char)(1)) | ((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1069, (unsigned long long)((((signed char)(1)) | ((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) > ((unsigned)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1070, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) > ((unsigned)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) != ((long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1071, (unsigned long long)((((unsigned long long)(-2)) != ((long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) <= ((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1072, (unsigned long long)((((unsigned)(32767)) <= ((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) + ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1073, (unsigned long long)((((unsigned short)(128)) + ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) | ((long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1074, (unsigned long long)((((long)(~0u)) | ((long)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1075, (unsigned long long)((((int)(~0UL)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) | ((long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1076, (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) | ((long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) > ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1077, (unsigned long long)((((long)(128)) > ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(32767)) - ((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1078, (unsigned long long)((((unsigned short)(32767)) - ((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(127)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1079, (unsigned long long)((((unsigned)(127)) >> 8)));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) == ((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1080, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) == ((int)(1)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1081, (unsigned long long)((~((signed char)(~0u)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) >= ((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1082, (unsigned long long)((((int)(-128)) >= ((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) != ((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1083, (unsigned long long)((((short)(7)) != ((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1084, (unsigned long long)((~((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x7fffffff)) > ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1085, (unsigned long long)((((unsigned long)(0x7fffffff)) > ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) > ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1086, (unsigned long long)((((short)(32767)) > ((short)(128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1087, (unsigned long long)((~((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((long)(-2)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1088, (unsigned long long)((((long)(-2)) << 15)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) <= ((int)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1089, (unsigned long long)((((unsigned char)(0x80000000u)) <= ((int)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((int)(65535)) + ((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1090, (unsigned long long)((((int)(65535)) + ((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) + ((unsigned char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1091, (unsigned long long)((((unsigned)(-128)) + ((unsigned char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-2)) <= ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1092, (unsigned long long)((((unsigned long long)(-2)) <= ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(255)) & ((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1093, (unsigned long long)((((unsigned long long)(255)) & ((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1094, (unsigned long long)((~((unsigned short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) <= ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1095, (unsigned long long)((((unsigned char)(~0)) <= ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x80000000u)) != ((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1096, (unsigned long long)((((unsigned char)(0x80000000u)) != ((long long)(7)))));
 { unsigned long long v = (unsigned long long)((-((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1097, (unsigned long long)((-((int)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1098, (unsigned long long)((((unsigned char)(65535)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned)(127)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1099, (unsigned long long)((((unsigned)(127)) >> 31)));
 { unsigned long long v = (unsigned long long)((-((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1100, (unsigned long long)((-((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) * ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1101, (unsigned long long)((((signed char)(0x80000000u)) * ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1102, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) & ((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1103, (unsigned long long)((((int)(2)) & ((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((((signed char)(2)) + ((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1104, (unsigned long long)((((signed char)(2)) + ((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((((long)(-2147483647-1)) >= ((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1105, (unsigned long long)((((long)(-2147483647-1)) >= ((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(32767)) < ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1106, (unsigned long long)((((unsigned)(32767)) < ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1107, (unsigned long long)((~((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1108, (unsigned long long)((~((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1109, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) - ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1110, (unsigned long long)((((unsigned long long)(7)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(7)) + ((unsigned)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1111, (unsigned long long)((((short)(7)) + ((unsigned)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) > ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1112, (unsigned long long)((((unsigned)(65535)) > ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) & ((long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1113, (unsigned long long)((((unsigned short)(0x80000000u)) & ((long long)(32767)))));
 { unsigned long long v = (unsigned long long)((~((short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1114, (unsigned long long)((~((short)(-1)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1115, (unsigned long long)((~((signed char)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) & ((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1116, (unsigned long long)((((unsigned)(1)) & ((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long long)(2)) * ((short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1117, (unsigned long long)((((long long)(2)) * ((short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1118, (unsigned long long)((((int)(31)) >> 31)));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1119, (unsigned long long)((((int)(0x7fffffffffffffffL)) << 1)));
 { unsigned long long v = (unsigned long long)((((int)(255)) <= ((int)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1120, (unsigned long long)((((int)(255)) <= ((int)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x80000000u)) ^ ((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1121, (unsigned long long)((((unsigned long long)(0x80000000u)) ^ ((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1122, (unsigned long long)((~((unsigned long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) >= ((unsigned char)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1123, (unsigned long long)((((unsigned char)(~0u)) >= ((unsigned char)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long long)(128)) < ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1124, (unsigned long long)((((long long)(128)) < ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) >= ((signed char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1125, (unsigned long long)((((signed char)(~0u)) >= ((signed char)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) > ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1126, (unsigned long long)((((unsigned long)(127)) > ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) - ((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1127, (unsigned long long)((((unsigned)(0)) - ((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) >= ((signed char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1128, (unsigned long long)((((unsigned char)(~0u)) >= ((signed char)(7)))));
 { unsigned long long v = (unsigned long long)((~((int)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1129, (unsigned long long)((~((int)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1130, (unsigned long long)((-((unsigned long)(128)))));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) > ((int)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1131, (unsigned long long)((((signed char)(127)) > ((int)(255)))));
 { unsigned long long v = (unsigned long long)((~((long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1132, (unsigned long long)((~((long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((short)(0x7fffffffffffffffL)) != ((long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1133, (unsigned long long)((((short)(0x7fffffffffffffffL)) != ((long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(128)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1134, (unsigned long long)((((unsigned short)(128)) << 31)));
 { unsigned long long v = (unsigned long long)((((short)(65535)) & ((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1135, (unsigned long long)((((short)(65535)) & ((int)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x80000000u)) != ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1136, (unsigned long long)((((unsigned long)(0x80000000u)) != ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(32767)) ^ ((unsigned long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1137, (unsigned long long)((((signed char)(32767)) ^ ((unsigned long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-1)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1138, (unsigned long long)((((unsigned long)(-1)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1139, (unsigned long long)((((unsigned long)(-2)) >> 7)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(128)) - ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1140, (unsigned long long)((((unsigned long long)(128)) - ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(65535)) & ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1141, (unsigned long long)((((unsigned long)(65535)) & ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) * ((long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1142, (unsigned long long)((((unsigned)(0)) * ((long)(255)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0u)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1143, (unsigned long long)((((long long)(~0u)) << 3)));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffff)) > ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1144, (unsigned long long)((((int)(0x7fffffff)) > ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(7)) < ((unsigned short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1145, (unsigned long long)((((long)(7)) < ((unsigned short)(31)))));
 { unsigned long long v = (unsigned long long)((~((short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1146, (unsigned long long)((~((short)(127)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) <= ((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1147, (unsigned long long)((((long)(31)) <= ((int)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0xffffffffu)) != ((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1148, (unsigned long long)((((unsigned short)(0xffffffffu)) != ((short)(~0)))));
 { unsigned long long v = (unsigned long long)((-((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1149, (unsigned long long)((-((long long)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) < ((unsigned long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1150, (unsigned long long)((((unsigned short)(1)) < ((unsigned long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long)(255)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1151, (unsigned long long)((((long)(255)) << 7)));
 { unsigned long long v = (unsigned long long)((~((unsigned)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1152, (unsigned long long)((~((unsigned)(7)))));
 { unsigned long long v = (unsigned long long)((((short)(31)) >= ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1153, (unsigned long long)((((short)(31)) >= ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) & ((signed char)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1154, (unsigned long long)((((unsigned char)(~0)) & ((signed char)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) * ((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1155, (unsigned long long)((((unsigned char)(128)) * ((int)(2)))));
 { unsigned long long v = (unsigned long long)((((int)(255)) & ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1156, (unsigned long long)((((int)(255)) & ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) >= ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1157, (unsigned long long)((((long)(127)) >= ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1158, (unsigned long long)((-((unsigned char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1159, (unsigned long long)((((unsigned short)(1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffff)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1160, (unsigned long long)((((unsigned short)(0x7fffffff)) >> 31)));
 { unsigned long long v = (unsigned long long)((((long)(-2147483647-1)) == ((unsigned long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1161, (unsigned long long)((((long)(-2147483647-1)) == ((unsigned long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(1)) <= ((unsigned short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1162, (unsigned long long)((((long)(1)) <= ((unsigned short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) ^ ((long long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1163, (unsigned long long)((((unsigned short)(-2147483647-1)) ^ ((long long)(7)))));
 { unsigned long long v = (unsigned long long)((((long)(0)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1164, (unsigned long long)((((long)(0)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1165, (unsigned long long)((((unsigned long)(255)) << 7)));
 { unsigned long long v = (unsigned long long)((((long)(255)) >= ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1166, (unsigned long long)((((long)(255)) >= ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0u)) * ((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1167, (unsigned long long)((((unsigned)(~0u)) * ((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1168, (unsigned long long)((((signed char)(255)) << 8)));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1169, (unsigned long long)((-((unsigned char)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1170, (unsigned long long)((((int)(32767)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2147483647-1)) != ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1171, (unsigned long long)((((unsigned char)(-2147483647-1)) != ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) & ((unsigned char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1172, (unsigned long long)((((long)(0x7fffffff)) & ((unsigned char)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) < ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1173, (unsigned long long)((((unsigned)(~0UL)) < ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(~0)) << 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1174, (unsigned long long)((((int)(~0)) << 8)));
 { unsigned long long v = (unsigned long long)((((short)(65535)) * ((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1175, (unsigned long long)((((short)(65535)) * ((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) | ((long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1176, (unsigned long long)((((unsigned long long)(-1)) | ((long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) + ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1177, (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) + ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(255)) - ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1178, (unsigned long long)((((unsigned long long)(255)) - ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) + ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1179, (unsigned long long)((((unsigned char)(65535)) + ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) + ((unsigned)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1180, (unsigned long long)((((long)(31)) + ((unsigned)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((short)(127)) - ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1181, (unsigned long long)((((short)(127)) - ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0u)) | ((unsigned short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1182, (unsigned long long)((((long long)(~0u)) | ((unsigned short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) + ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1183, (unsigned long long)((((long)(128)) + ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) + ((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1184, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) + ((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned char)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1185, (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned char)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0xffffffffu)) == ((int)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1186, (unsigned long long)((((unsigned long long)(0xffffffffu)) == ((int)(255)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) < ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1187, (unsigned long long)((((signed char)(0x80000000u)) < ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((~((int)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1188, (unsigned long long)((~((int)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) < ((unsigned)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1189, (unsigned long long)((((unsigned long)(127)) < ((unsigned)(32767)))));
 { unsigned long long v = (unsigned long long)((((long long)(255)) < ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1190, (unsigned long long)((((long long)(255)) < ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((-((int)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1191, (unsigned long long)((-((int)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0u)) < ((int)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1192, (unsigned long long)((((unsigned long)(~0u)) < ((int)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) >= ((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1193, (unsigned long long)((((short)(0)) >= ((long long)(2)))));
 { unsigned long long v = (unsigned long long)((-((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1194, (unsigned long long)((-((short)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(-1)) > ((unsigned long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1195, (unsigned long long)((((long)(-1)) > ((unsigned long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0xffffffffu)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1196, (unsigned long long)((((unsigned char)(0xffffffffu)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(65535)) > ((long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1197, (unsigned long long)((((unsigned short)(65535)) > ((long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) == ((int)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1198, (unsigned long long)((((long long)(65535)) == ((int)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1199, (unsigned long long)((((unsigned short)(31)) >> 31)));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) >> 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1200, (unsigned long long)((((signed char)(127)) >> 3)));
 { unsigned long long v = (unsigned long long)((((int)(0xffffffffu)) ^ ((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1201, (unsigned long long)((((int)(0xffffffffu)) ^ ((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((((short)(-1)) <= ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1202, (unsigned long long)((((short)(-1)) <= ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((~((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1203, (unsigned long long)((~((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) ^ ((short)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1204, (unsigned long long)((((long long)(31)) ^ ((short)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) + ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1205, (unsigned long long)((((int)(2)) + ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(65535)) > ((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1206, (unsigned long long)((((long)(65535)) > ((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((long)(7)) & ((signed char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1207, (unsigned long long)((((long)(7)) & ((signed char)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1208, (unsigned long long)((((signed char)(7)) << 31)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1209, (unsigned long long)((-((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1210, (unsigned long long)((((unsigned)(1)) >> 0)));
 { unsigned long long v = (unsigned long long)((~((long long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1211, (unsigned long long)((~((long long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(32767)) - ((int)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1212, (unsigned long long)((((unsigned long)(32767)) - ((int)(65535)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1213, (unsigned long long)((-((unsigned long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((-((int)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1214, (unsigned long long)((-((int)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(7)) >= ((long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1215, (unsigned long long)((((unsigned)(7)) >= ((long long)(1)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffff)) != ((int)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1216, (unsigned long long)((((int)(0x7fffffff)) != ((int)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-128)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1217, (unsigned long long)((((unsigned long)(-128)) << 3)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2)) > ((short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1218, (unsigned long long)((((unsigned short)(-2)) > ((short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) + ((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1219, (unsigned long long)((((unsigned)(-128)) + ((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((short)(-1)) != ((signed char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1220, (unsigned long long)((((short)(-1)) != ((signed char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) - ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1221, (unsigned long long)((((signed char)(0xffffffffu)) - ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) & ((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1222, (unsigned long long)((((long)(31)) & ((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(~0UL)) + ((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1223, (unsigned long long)((((unsigned)(~0UL)) + ((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long long)(-128)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1224, (unsigned long long)((((long long)(-128)) << 16)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) + ((unsigned)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1225, (unsigned long long)((((unsigned short)(0)) + ((unsigned)(0)))));
 { unsigned long long v = (unsigned long long)((~((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1226, (unsigned long long)((~((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0)) == ((long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1227, (unsigned long long)((((unsigned long long)(~0)) == ((long)(-128)))));
 { unsigned long long v = (unsigned long long)((((int)(~0u)) < ((long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1228, (unsigned long long)((((int)(~0u)) < ((long)(2)))));
 { unsigned long long v = (unsigned long long)((((long)(0xffffffffu)) - ((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1229, (unsigned long long)((((long)(0xffffffffu)) - ((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2147483647-1)) >= ((long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1230, (unsigned long long)((((unsigned long)(-2147483647-1)) >= ((long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(255)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1231, (unsigned long long)((((unsigned long long)(255)) >> 16)));
 { unsigned long long v = (unsigned long long)((((signed char)(127)) == ((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1232, (unsigned long long)((((signed char)(127)) == ((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0UL)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1233, (unsigned long long)((((unsigned char)(~0UL)) >> 15)));
 { unsigned long long v = (unsigned long long)((-((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1234, (unsigned long long)((-((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1235, (unsigned long long)((~((unsigned long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0u)) < ((short)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1236, (unsigned long long)((((unsigned long long)(~0u)) < ((short)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) >= ((int)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1237, (unsigned long long)((((signed char)(0)) >= ((int)(31)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) | ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1238, (unsigned long long)((((signed char)(0)) | ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1239, (unsigned long long)((-((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1240, (unsigned long long)((-((unsigned)(~0)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1241, (unsigned long long)((~((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1242, (unsigned long long)((~((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((int)(0)) != ((unsigned)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1243, (unsigned long long)((((int)(0)) != ((unsigned)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-1)) < ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1244, (unsigned long long)((((signed char)(-1)) < ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-128)) * ((unsigned)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1245, (unsigned long long)((((unsigned char)(-128)) * ((unsigned)(2)))));
 { unsigned long long v = (unsigned long long)((~((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1246, (unsigned long long)((~((int)(1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1247, (unsigned long long)((~((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(31)) + ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1248, (unsigned long long)((((unsigned char)(31)) + ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((signed char)(7)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1249, (unsigned long long)((((signed char)(7)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(-128)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1250, (unsigned long long)((((short)(-128)) >> 30)));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) ^ ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1251, (unsigned long long)((((int)(0x7fffffffffffffffL)) ^ ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((short)(0)) | ((unsigned short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1252, (unsigned long long)((((short)(0)) | ((unsigned short)(7)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-128)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1253, (unsigned long long)((((signed char)(-128)) << 30)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(2)) * ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1254, (unsigned long long)((((unsigned long)(2)) * ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((short)(2)) > ((unsigned short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1255, (unsigned long long)((((short)(2)) > ((unsigned short)(0)))));
 { unsigned long long v = (unsigned long long)((((long)(31)) + ((unsigned char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1256, (unsigned long long)((((long)(31)) + ((unsigned char)(127)))));
 { unsigned long long v = (unsigned long long)((((long)(7)) & ((unsigned long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1257, (unsigned long long)((((long)(7)) & ((unsigned long)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffff)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1258, (unsigned long long)((((unsigned short)(0x7fffffff)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(2)) | ((long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1259, (unsigned long long)((((short)(2)) | ((long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1260, (unsigned long long)((((unsigned char)(0x7fffffff)) & ((unsigned short)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1261, (unsigned long long)((-((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(2)) == ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1262, (unsigned long long)((((unsigned char)(2)) == ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) < ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1263, (unsigned long long)((((int)(128)) < ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((-((short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1264, (unsigned long long)((-((short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-128)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1265, (unsigned long long)((((unsigned long)(-128)) << 31)));
 { unsigned long long v = (unsigned long long)((((long)(255)) | ((short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1266, (unsigned long long)((((long)(255)) | ((short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1267, (unsigned long long)((-((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0u)) | ((unsigned long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1268, (unsigned long long)((((unsigned long long)(~0u)) | ((unsigned long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) < ((signed char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1269, (unsigned long long)((((long long)(0x7fffffff)) < ((signed char)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1270, (unsigned long long)((((unsigned long)(-2)) >> 30)));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1271, (unsigned long long)((-((unsigned short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(65535)) <= ((int)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1272, (unsigned long long)((((unsigned short)(65535)) <= ((int)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(32767)) - ((long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1273, (unsigned long long)((((unsigned long)(32767)) - ((long)(65535)))));
 { unsigned long long v = (unsigned long long)((((int)(7)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1274, (unsigned long long)((((int)(7)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0UL)) > ((long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1275, (unsigned long long)((((unsigned long long)(~0UL)) > ((long)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) == ((long long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1276, (unsigned long long)((((unsigned long long)(0x7fffffffffffffffL)) == ((long long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1277, (unsigned long long)((-((unsigned)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1278, (unsigned long long)((~((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((~((signed char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1279, (unsigned long long)((~((signed char)(255)))));
 { unsigned long long v = (unsigned long long)((-((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1280, (unsigned long long)((-((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(2)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1281, (unsigned long long)((((long)(2)) << 3)));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1282, (unsigned long long)((~((unsigned char)(31)))));
 { unsigned long long v = (unsigned long long)((((int)(2)) > ((unsigned)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1283, (unsigned long long)((((int)(2)) > ((unsigned)(31)))));
 { unsigned long long v = (unsigned long long)((((long)(7)) ^ ((unsigned short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1284, (unsigned long long)((((long)(7)) ^ ((unsigned short)(1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0UL)) & ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1285, (unsigned long long)((((signed char)(~0UL)) & ((long)(128)))));
 { unsigned long long v = (unsigned long long)((((int)(0x80000000u)) != ((short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1286, (unsigned long long)((((int)(0x80000000u)) != ((short)(-1)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1287, (unsigned long long)((~((unsigned)(~0u)))));
 { unsigned long long v = (unsigned long long)((-((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1288, (unsigned long long)((-((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((~((int)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1289, (unsigned long long)((~((int)(127)))));
 { unsigned long long v = (unsigned long long)((((long long)(65535)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1290, (unsigned long long)((((long long)(65535)) << 15)));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1291, (unsigned long long)((((signed char)(0x7fffffff)) >> 8)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(127)) > ((unsigned long long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1292, (unsigned long long)((((unsigned short)(127)) > ((unsigned long long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0xffffffffu)) >= ((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1293, (unsigned long long)((((unsigned)(0xffffffffu)) >= ((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((~((long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1294, (unsigned long long)((~((long)(0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffffffffffffL)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1295, (unsigned long long)((((signed char)(0x7fffffffffffffffL)) >> 15)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0UL)) & ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1296, (unsigned long long)((((unsigned short)(~0UL)) & ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) + ((signed char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1297, (unsigned long long)((((unsigned long)(0xffffffffu)) + ((signed char)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(31)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1298, (unsigned long long)((((int)(31)) >> 7)));
 { unsigned long long v = (unsigned long long)((((long long)(~0u)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1299, (unsigned long long)((((long long)(~0u)) >> 7)));
 { unsigned long long v = (unsigned long long)((((long)(0)) >= ((unsigned)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1300, (unsigned long long)((((long)(0)) >= ((unsigned)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) | ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1301, (unsigned long long)((((unsigned short)(31)) | ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1302, (unsigned long long)((-((unsigned char)(~0)))));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) != ((int)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1303, (unsigned long long)((((int)(-2147483647-1)) != ((int)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(-128)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1304, (unsigned long long)((((int)(-128)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned)(-128)) >> 8)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1305, (unsigned long long)((((unsigned)(-128)) >> 8)));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) | ((int)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1306, (unsigned long long)((((signed char)(255)) | ((int)(0)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1307, (unsigned long long)((((short)(32767)) << 15)));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffff)) != ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1308, (unsigned long long)((((long long)(0x7fffffff)) != ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(32767)) >= ((int)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1309, (unsigned long long)((((unsigned long)(32767)) >= ((int)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x7fffffff)) << 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1310, (unsigned long long)((((signed char)(0x7fffffff)) << 31)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-128)) | ((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1311, (unsigned long long)((((unsigned long)(-128)) | ((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1312, (unsigned long long)((~((unsigned long long)(127)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2147483647-1)) > ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1313, (unsigned long long)((((signed char)(-2147483647-1)) > ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) << 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1314, (unsigned long long)((((unsigned long)(0xffffffffu)) << 7)));
 { unsigned long long v = (unsigned long long)((((long)(0xffffffffu)) ^ ((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1315, (unsigned long long)((((long)(0xffffffffu)) ^ ((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(128)) * ((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1316, (unsigned long long)((((signed char)(128)) * ((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((long long)(-1)) <= ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1317, (unsigned long long)((((long long)(-1)) <= ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((short)(31)) ^ ((long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1318, (unsigned long long)((((short)(31)) ^ ((long)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1319, (unsigned long long)((((unsigned long)(0xffffffffu)) >> 7)));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) < ((unsigned long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1320, (unsigned long long)((((signed char)(0xffffffffu)) < ((unsigned long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1321, (unsigned long long)((((unsigned char)(127)) << 15)));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) > ((unsigned short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1322, (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) > ((unsigned short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) > ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1323, (unsigned long long)((((unsigned char)(7)) > ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((~((long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1324, (unsigned long long)((~((long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((int)(0)) - ((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1325, (unsigned long long)((((int)(0)) - ((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(~0)) >= ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1326, (unsigned long long)((((unsigned short)(~0)) >= ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(-2147483647-1)) >> 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1327, (unsigned long long)((((unsigned char)(-2147483647-1)) >> 0)));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1328, (unsigned long long)((-((unsigned long)(128)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) * ((unsigned long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1329, (unsigned long long)((((long)(128)) * ((unsigned long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) > ((unsigned short)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1330, (unsigned long long)((((unsigned long)(-2)) > ((unsigned short)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(31)) + ((int)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1331, (unsigned long long)((((unsigned long long)(31)) + ((int)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((-((long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1332, (unsigned long long)((-((long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0)) * ((unsigned long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1333, (unsigned long long)((((unsigned char)(~0)) * ((unsigned long)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-1)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1334, (unsigned long long)((((unsigned long)(-1)) << 16)));
 { unsigned long long v = (unsigned long long)((((long long)(128)) - ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1335, (unsigned long long)((((long long)(128)) - ((long)(128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1336, (unsigned long long)((~((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((-((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1337, (unsigned long long)((-((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0)) ^ ((short)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1338, (unsigned long long)((((unsigned short)(0)) ^ ((short)(2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(1)) - ((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1339, (unsigned long long)((((unsigned short)(1)) - ((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-2)) >= ((unsigned long)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1340, (unsigned long long)((((unsigned long)(-2)) >= ((unsigned long)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) != ((short)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1341, (unsigned long long)((((unsigned short)(0x7fffffffffffffffL)) != ((short)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1342, (unsigned long long)((~((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2)) >= ((unsigned char)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1343, (unsigned long long)((((unsigned)(-2)) >= ((unsigned char)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) > ((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1344, (unsigned long long)((((unsigned)(-2147483647-1)) > ((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) == ((int)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1345, (unsigned long long)((((signed char)(~0)) == ((int)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(31)) == ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1346, (unsigned long long)((((unsigned long long)(31)) == ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(127)) < ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1347, (unsigned long long)((((unsigned char)(127)) < ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) <= ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1348, (unsigned long long)((((long)(0x7fffffff)) <= ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1349, (unsigned long long)((((unsigned char)(0)) >> 16)));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) & ((short)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1350, (unsigned long long)((((unsigned long)(~0)) & ((short)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1351, (unsigned long long)((-((unsigned long long)(31)))));
 { unsigned long long v = (unsigned long long)((-((int)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1352, (unsigned long long)((-((int)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1353, (unsigned long long)((~((unsigned short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(65535)) ^ ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1354, (unsigned long long)((((unsigned long)(65535)) ^ ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1355, (unsigned long long)((-((unsigned char)(~0)))));
 { unsigned long long v = (unsigned long long)((((signed char)(-2)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1356, (unsigned long long)((((signed char)(-2)) >> 30)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(7)) == ((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1357, (unsigned long long)((((unsigned long long)(7)) == ((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(7)) ^ ((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1358, (unsigned long long)((((unsigned short)(7)) ^ ((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-128)) * ((unsigned long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1359, (unsigned long long)((((unsigned short)(-128)) * ((unsigned long long)(2)))));
 { unsigned long long v = (unsigned long long)((~((long long)(2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1360, (unsigned long long)((~((long long)(2)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1361, (unsigned long long)((-((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((short)(-128)) ^ ((long long)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1362, (unsigned long long)((((short)(-128)) ^ ((long long)(1)))));
 { unsigned long long v = (unsigned long long)((((long long)(-1)) * ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1363, (unsigned long long)((((long long)(-1)) * ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((long long)(128)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1364, (unsigned long long)((((long long)(128)) << 30)));
 { unsigned long long v = (unsigned long long)((((short)(-2)) & ((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1366, (unsigned long long)((((short)(-2)) & ((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) != ((short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1367, (unsigned long long)((((unsigned)(65535)) != ((short)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(32767)) > ((short)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1368, (unsigned long long)((((long)(32767)) > ((short)(1)))));
 { unsigned long long v = (unsigned long long)((((int)(-2147483647-1)) >> 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1369, (unsigned long long)((((int)(-2147483647-1)) >> 16)));
 { unsigned long long v = (unsigned long long)((((short)(32767)) <= ((short)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1370, (unsigned long long)((((short)(32767)) <= ((short)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-1)) > ((short)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1371, (unsigned long long)((((unsigned short)(-1)) > ((short)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((long long)(0)) | ((int)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1372, (unsigned long long)((((long long)(0)) | ((int)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) ^ ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1373, (unsigned long long)((((unsigned char)(7)) ^ ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(255)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1374, (unsigned long long)((((unsigned long long)(255)) << 0)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0)) < ((signed char)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1375, (unsigned long long)((((unsigned long long)(0)) < ((signed char)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffff)) < ((unsigned long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1376, (unsigned long long)((((unsigned char)(0x7fffffff)) < ((unsigned long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) - ((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1377, (unsigned long long)((((unsigned)(1)) - ((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffffffffffffL)) >> 7)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1378, (unsigned long long)((((long)(0x7fffffffffffffffL)) >> 7)));
 { unsigned long long v = (unsigned long long)((((int)(128)) + ((int)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1379, (unsigned long long)((((int)(128)) + ((int)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(65535)) > ((unsigned long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1380, (unsigned long long)((((unsigned char)(65535)) > ((unsigned long long)(32767)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1381, (unsigned long long)((((long)(128)) >> 31)));
 { unsigned long long v = (unsigned long long)((((short)(7)) & ((unsigned long long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1382, (unsigned long long)((((short)(7)) & ((unsigned long long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-2147483647-1)) >= ((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1383, (unsigned long long)((((unsigned)(-2147483647-1)) >= ((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(0x80000000u)) - ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1384, (unsigned long long)((((long)(0x80000000u)) - ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((signed char)(31)) << 3)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1385, (unsigned long long)((((signed char)(31)) << 3)));
 { unsigned long long v = (unsigned long long)((((int)(7)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1386, (unsigned long long)((((int)(7)) << 16)));
 { unsigned long long v = (unsigned long long)((((long long)(-128)) * ((int)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1387, (unsigned long long)((((long long)(-128)) * ((int)(-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(-1)) * ((long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1388, (unsigned long long)((((unsigned long)(-1)) * ((long)(31)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffffffffffffL)) - ((unsigned)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1389, (unsigned long long)((((long long)(0x7fffffffffffffffL)) - ((unsigned)(127)))));
 { unsigned long long v = (unsigned long long)((~((long long)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1390, (unsigned long long)((~((long long)(~0u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) - ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1391, (unsigned long long)((((unsigned char)(0x7fffffffffffffffL)) - ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(~0u)) ^ ((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1392, (unsigned long long)((((unsigned long long)(~0u)) ^ ((int)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0)) * ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1393, (unsigned long long)((((unsigned)(0)) * ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((long)(-128)) | ((int)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1394, (unsigned long long)((((long)(-128)) | ((int)(1)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(32767)) >> 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1395, (unsigned long long)((((unsigned char)(32767)) >> 30)));
 { unsigned long long v = (unsigned long long)((((signed char)(255)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1396, (unsigned long long)((((signed char)(255)) >> 1)));
 { unsigned long long v = (unsigned long long)((((signed char)(-2147483647-1)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1397, (unsigned long long)((((signed char)(-2147483647-1)) >> 15)));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1398, (unsigned long long)((~((unsigned long)(31)))));
 { unsigned long long v = (unsigned long long)((((int)(-2)) < ((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1399, (unsigned long long)((((int)(-2)) < ((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(0x7fffffffffffffffL)) < ((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1400, (unsigned long long)((((int)(0x7fffffffffffffffL)) < ((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) * ((unsigned char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1401, (unsigned long long)((((long long)(31)) * ((unsigned char)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) + ((unsigned long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1402, (unsigned long long)((((unsigned long)(0)) + ((unsigned long long)(127)))));
 { unsigned long long v = (unsigned long long)((~((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1403, (unsigned long long)((~((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((short)(-2147483647-1)) != ((short)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1404, (unsigned long long)((((short)(-2147483647-1)) != ((short)(~0)))));
 { unsigned long long v = (unsigned long long)((((int)(127)) >= ((signed char)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1405, (unsigned long long)((((int)(127)) >= ((signed char)(-128)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1406, (unsigned long long)((~((unsigned long)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(31)) > ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1407, (unsigned long long)((((unsigned long long)(31)) > ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) << 30)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1408, (unsigned long long)((((long long)(~0UL)) << 30)));
 { unsigned long long v = (unsigned long long)((((signed char)(0xffffffffu)) + ((unsigned)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1409, (unsigned long long)((((signed char)(0xffffffffu)) + ((unsigned)(65535)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) <= ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1410, (unsigned long long)((((unsigned long)(7)) <= ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) >> 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1411, (unsigned long long)((((long)(127)) >> 1)));
 { unsigned long long v = (unsigned long long)((((long long)(0x80000000u)) <= ((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1412, (unsigned long long)((((long long)(0x80000000u)) <= ((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((~((long long)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1413, (unsigned long long)((~((long long)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(7)) * ((long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1414, (unsigned long long)((((unsigned char)(7)) * ((long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long long)(-2)) & ((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1415, (unsigned long long)((((long long)(-2)) & ((long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(65535)) + ((signed char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1416, (unsigned long long)((((unsigned)(65535)) + ((signed char)(128)))));
 { unsigned long long v = (unsigned long long)((((long long)(255)) >= ((long)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1417, (unsigned long long)((((long long)(255)) >= ((long)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) != ((unsigned long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1418, (unsigned long long)((((int)(~0UL)) != ((unsigned long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((int)(1)) <= ((long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1419, (unsigned long long)((((int)(1)) <= ((long)(7)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1420, (unsigned long long)((~((unsigned)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(127)) <= ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1421, (unsigned long long)((((unsigned long)(127)) <= ((short)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-128)) ^ ((unsigned char)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1422, (unsigned long long)((((unsigned long long)(-128)) ^ ((unsigned char)(0)))));
 { unsigned long long v = (unsigned long long)((((long)(7)) >= ((unsigned long long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1423, (unsigned long long)((((long)(7)) >= ((unsigned long long)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(31)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1424, (unsigned long long)((((unsigned)(31)) << 0)));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1425, (unsigned long long)((-((unsigned long)(-128)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1426, (unsigned long long)((-((unsigned char)(32767)))));
 { unsigned long long v = (unsigned long long)((((long long)(-128)) - ((int)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1427, (unsigned long long)((((long long)(-128)) - ((int)(128)))));
 { unsigned long long v = (unsigned long long)((((long long)(0x7fffffffffffffffL)) <= ((int)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1428, (unsigned long long)((((long long)(0x7fffffffffffffffL)) <= ((int)(~0UL)))));
 { unsigned long long v = (unsigned long long)((-((long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1429, (unsigned long long)((-((long long)(~0)))));
 { unsigned long long v = (unsigned long long)((-((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1430, (unsigned long long)((-((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((int)(32767)) & ((signed char)(1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1431, (unsigned long long)((((int)(32767)) & ((signed char)(1)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) ^ ((long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1432, (unsigned long long)((((long long)(~0UL)) ^ ((long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(128)) - ((long long)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1433, (unsigned long long)((((unsigned char)(128)) - ((long long)(32767)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1434, (unsigned long long)((-((unsigned long)(127)))));
 { unsigned long long v = (unsigned long long)((-((long long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1435, (unsigned long long)((-((long long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0x7fffffff)) & ((int)(~0u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1436, (unsigned long long)((((unsigned long)(0x7fffffff)) & ((int)(~0u)))));
 { unsigned long long v = (unsigned long long)((~((unsigned char)(0x7fffffffffffffffL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1437, (unsigned long long)((~((unsigned char)(0x7fffffffffffffffL)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0x80000000u)) == ((short)(-128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1438, (unsigned long long)((((signed char)(0x80000000u)) == ((short)(-128)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0x7fffffff)) - ((int)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1439, (unsigned long long)((((unsigned long long)(0x7fffffff)) - ((int)(-2)))));
 { unsigned long long v = (unsigned long long)((((long long)(31)) <= ((short)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1440, (unsigned long long)((((long long)(31)) <= ((short)(128)))));
 { unsigned long long v = (unsigned long long)((~((short)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1441, (unsigned long long)((~((short)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(1)) & ((signed char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1442, (unsigned long long)((((unsigned)(1)) & ((signed char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1443, (unsigned long long)((-((unsigned long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(127)) <= ((unsigned char)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1444, (unsigned long long)((((unsigned short)(127)) <= ((unsigned char)(127)))));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1445, (unsigned long long)((-((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((short)(0xffffffffu)) != ((long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1446, (unsigned long long)((((short)(0xffffffffu)) != ((long)(-1)))));
 { unsigned long long v = (unsigned long long)((((short)(7)) < ((long long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1447, (unsigned long long)((((short)(7)) < ((long long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(2)) << 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1448, (unsigned long long)((((unsigned long)(2)) << 15)));
 { unsigned long long v = (unsigned long long)((-((unsigned char)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1449, (unsigned long long)((-((unsigned char)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((((long)(~0u)) != ((short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1450, (unsigned long long)((((long)(~0u)) != ((short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((int)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1451, (unsigned long long)((-((int)(7)))));
 { unsigned long long v = (unsigned long long)((((long long)(-128)) > ((short)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1452, (unsigned long long)((((long long)(-128)) > ((short)(32767)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(0x80000000u)) != ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1453, (unsigned long long)((((unsigned short)(0x80000000u)) != ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(~0UL)) ^ ((long long)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1454, (unsigned long long)((((long)(~0UL)) ^ ((long long)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(2)) * ((unsigned char)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1455, (unsigned long long)((((unsigned)(2)) * ((unsigned char)(255)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0)) + ((unsigned long)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1456, (unsigned long long)((((unsigned long)(0)) + ((unsigned long)(65535)))));
 { unsigned long long v = (unsigned long long)((-((long long)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1457, (unsigned long long)((-((long long)(-2)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) & ((unsigned short)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1458, (unsigned long long)((((short)(32767)) & ((unsigned short)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1459, (unsigned long long)((-((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((signed char)(0)) << 1)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1461, (unsigned long long)((((signed char)(0)) << 1)));
 { unsigned long long v = (unsigned long long)((((long)(0x7fffffff)) + ((long long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1462, (unsigned long long)((((long)(0x7fffffff)) + ((long long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(31)) > ((unsigned long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1463, (unsigned long long)((((unsigned long long)(31)) > ((unsigned long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(~0)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1464, (unsigned long long)((((unsigned long)(~0)) >> 31)));
 { unsigned long long v = (unsigned long long)((((signed char)(-128)) - ((int)(32767)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1465, (unsigned long long)((((signed char)(-128)) - ((int)(32767)))));
 { unsigned long long v = (unsigned long long)((~((unsigned long)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1466, (unsigned long long)((~((unsigned long)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) - ((unsigned char)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1467, (unsigned long long)((((unsigned long)(7)) - ((unsigned char)(128)))));
 { unsigned long long v = (unsigned long long)((~((long long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1468, (unsigned long long)((~((long long)(127)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(~0u)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1469, (unsigned long long)((((unsigned char)(~0u)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(-1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1470, (unsigned long long)((((unsigned long long)(-1)) << 0)));
 { unsigned long long v = (unsigned long long)((((short)(127)) ^ ((unsigned short)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1471, (unsigned long long)((((short)(127)) ^ ((unsigned short)(-1)))));
 { unsigned long long v = (unsigned long long)((((long)(32767)) >> 31)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1472, (unsigned long long)((((long)(32767)) >> 31)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-2147483647-1)) >> 15)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1473, (unsigned long long)((((unsigned short)(-2147483647-1)) >> 15)));
 { unsigned long long v = (unsigned long long)((((unsigned short)(127)) ^ ((unsigned long)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1474, (unsigned long long)((((unsigned short)(127)) ^ ((unsigned long)(255)))));
 { unsigned long long v = (unsigned long long)((-((long)(127)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1475, (unsigned long long)((-((long)(127)))));
 { unsigned long long v = (unsigned long long)((((long)(2)) < ((unsigned char)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1476, (unsigned long long)((((long)(2)) < ((unsigned char)(7)))));
 { unsigned long long v = (unsigned long long)((((unsigned char)(1)) << 0)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1477, (unsigned long long)((((unsigned char)(1)) << 0)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0u)) <= ((short)(-2147483647-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1478, (unsigned long long)((((signed char)(~0u)) <= ((short)(-2147483647-1)))));
 { unsigned long long v = (unsigned long long)((((long)(127)) > ((long)(128)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1479, (unsigned long long)((((long)(127)) > ((long)(128)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(-1)) < ((unsigned long)(0x80000000u)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1480, (unsigned long long)((((unsigned)(-1)) < ((unsigned long)(0x80000000u)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(255)) != ((signed char)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1481, (unsigned long long)((((unsigned long)(255)) != ((signed char)(-2)))));
 { unsigned long long v = (unsigned long long)((((int)(~0UL)) < ((unsigned long long)(~0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1482, (unsigned long long)((((int)(~0UL)) < ((unsigned long long)(~0)))));
 { unsigned long long v = (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) & ((signed char)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1483, (unsigned long long)((((unsigned)(0x7fffffffffffffffL)) & ((signed char)(31)))));
 { unsigned long long v = (unsigned long long)((((short)(-1)) < ((signed char)(0xffffffffu)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1484, (unsigned long long)((((short)(-1)) < ((signed char)(0xffffffffu)))));
 { unsigned long long v = (unsigned long long)((((int)(65535)) | ((unsigned)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1485, (unsigned long long)((((int)(65535)) | ((unsigned)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(31)) ^ ((unsigned)(0x7fffffff)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1486, (unsigned long long)((((unsigned short)(31)) ^ ((unsigned)(0x7fffffff)))));
 { unsigned long long v = (unsigned long long)((~((unsigned)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1487, (unsigned long long)((~((unsigned)(0)))));
 { unsigned long long v = (unsigned long long)((((unsigned long long)(0)) != ((unsigned long)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1488, (unsigned long long)((((unsigned long long)(0)) != ((unsigned long)(~0UL)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(0xffffffffu)) < ((unsigned short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1489, (unsigned long long)((((unsigned long)(0xffffffffu)) < ((unsigned short)(31)))));
 { unsigned long long v = (unsigned long long)((((unsigned long)(7)) <= ((long long)(0)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1490, (unsigned long long)((((unsigned long)(7)) <= ((long long)(0)))));
 { unsigned long long v = (unsigned long long)((((long long)(~0UL)) << 16)); h = h*1000003u + v;  }
 printf("%d %llx\n", 1491, (unsigned long long)((((long long)(~0UL)) << 16)));
 { unsigned long long v = (unsigned long long)((((signed char)(~0)) - ((unsigned short)(255)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1492, (unsigned long long)((((signed char)(~0)) - ((unsigned short)(255)))));
 { unsigned long long v = (unsigned long long)((((short)(32767)) == ((unsigned long)(7)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1493, (unsigned long long)((((short)(32767)) == ((unsigned long)(7)))));
 { unsigned long long v = (unsigned long long)((((int)(128)) > ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1494, (unsigned long long)((((int)(128)) > ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((((long)(128)) == ((unsigned short)(65535)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1495, (unsigned long long)((((long)(128)) == ((unsigned short)(65535)))));
 { unsigned long long v = (unsigned long long)((~((long long)(-1)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1496, (unsigned long long)((~((long long)(-1)))));
 { unsigned long long v = (unsigned long long)((((short)(-2147483647-1)) * ((short)(-2)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1497, (unsigned long long)((((short)(-2147483647-1)) * ((short)(-2)))));
 { unsigned long long v = (unsigned long long)((((unsigned short)(-1)) != ((unsigned short)(31)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1498, (unsigned long long)((((unsigned short)(-1)) != ((unsigned short)(31)))));
 { unsigned long long v = (unsigned long long)((-((unsigned)(~0UL)))); h = h*1000003u + v;  }
 printf("%d %llx\n", 1499, (unsigned long long)((-((unsigned)(~0UL)))));
 printf("h=%llx\n", h); return 0; }
