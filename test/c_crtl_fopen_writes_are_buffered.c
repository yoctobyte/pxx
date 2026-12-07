/* A FILE from fopen buffers its writes. What a buffer must not change: the
   bytes and their order, ftell counting what is pending, a seek or a read on
   the same stream seeing earlier writes, fflush(NULL), a stream left open at
   exit (and one an atexit handler writes after the runtime's flush), and the
   write(2) count, which is the point: three-byte fwrites in a loop are a
   handful of syscalls, not one each. Output is gcc's.
   feature-c-crtl-stdio-buffering-and-setvbuf */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

static char path[64], path2[64], path3[256];
static FILE *late;

static long fsize(const char *p)
{
    FILE *f = fopen(p, "rb");
    long n;
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fclose(f);
    return n;
}

/* runs at exit, after the runtime has flushed: its write must still land */
static void at_end(void)
{
    fputs("late\n", late);
}

int main(int argc, char **argv)
{
    FILE *f, *g;
    int i, fd;
    long sum = 0;
    unsigned char px[3];
    char buf[32];

    if (argc < 2) return 2;   /* usage: prog FILE, then prog FILE check */
    if (argc > 2) {   /* the second run: what the first left at its exit */
        FILE *r = fopen(argv[1], "r");
        char line[32];
        while (r && fgets(line, sizeof line, r)) printf("at exit: %s", line);
        if (r) fclose(r);
        unlink(argv[1]);
        return 0;
    }
    snprintf(path, sizeof path, "/tmp/pxx_wbuf_%d.ppm", (int)getpid());
    snprintf(path2, sizeof path2, "/tmp/pxx_wbuf_%d.rw", (int)getpid());
    snprintf(path3, sizeof path3, "%s", argv[1]);

    /* the reporter's shape: a 200x150 PPM, one pixel per fwrite */
    f = fopen(path, "wb");
    fprintf(f, "P6\n200 150\n255\n");
    for (i = 0; i < 200 * 150; i++) {
        px[0] = (unsigned char)i; px[1] = (unsigned char)(i >> 8); px[2] = 7;
        fwrite(px, 3, 1, f);
    }
    printf("ftell counts pending bytes: %ld\n", ftell(f));
    printf("file before fclose has at most that: %d\n", fsize(path) <= ftell(f));
    fclose(f);
    printf("size after fclose: %ld\n", fsize(path));
    f = fopen(path, "rb");
    fseek(f, 15, SEEK_SET);
    for (i = 0; i < 200 * 150 * 3; i++) sum += fgetc(f);
    fclose(f);
    printf("pixel sum: %ld\n", sum);

    /* r+: a read and a seek see the writes before them */
    f = fopen(path2, "w+");
    fputs("hello world", f);
    rewind(f);
    printf("read back: %s\n", fgets(buf, sizeof buf, f));
    fseek(f, 6, SEEK_SET);
    fputs("there", f);
    fseek(f, 0, SEEK_SET);
    printf("after overwrite: %s\n", fgets(buf, sizeof buf, f));
    fclose(f);

    /* fflush(NULL) writes every open stream */
    f = fopen(path2, "w");
    fputs("flushed", f);
    fflush(NULL);
    fd = open(path2, O_RDONLY);
    memset(buf, 0, sizeof buf);
    i = (int)read(fd, buf, sizeof buf - 1);
    close(fd);
    printf("fflush(NULL) wrote: %d %s\n", i, buf);
    fclose(f);

    /* left open at exit, plus a write from an atexit handler after the flush */
    g = fopen(path3, "w");
    fputs("open at exit\n", g);
    late = g;
    atexit(at_end);
    printf("main returns\n");
    fflush(stdout);
    unlink(path);
    unlink(path2);
    return 0;
}
