/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_LINUX_FIEMAP_H
#define PXX_CRTL_LINUX_FIEMAP_H 1

/* <linux/fiemap.h> -- the FS_IOC_FIEMAP request: which extents of a file are
   where on its device. The request is the ioctl number in <linux/fs.h>.

   THE LAYOUT IS MEASURED, not copied: gcc 15 with the host's kernel headers,
   x86-64 and -m32 alike (2026-12-05). struct fiemap is 32 bytes, its extent
   array at 32; struct fiemap_extent is 56 bytes: three 64-bit fields at 0, 8
   and 16, 16 reserved bytes at 24, the flags at 40, 12 reserved bytes at 44.
   The 64-bit fields make it the same on 32-bit targets. The test
   c_linux_fiemap_and_md_layouts compares these with gcc's.

   Found building GRUB 2.14's grub-core/osdep/linux/blocklist.c (the host
   tools, feature-nodisx-grub-built-by-pxx). */

#include <stdint.h>

struct fiemap_extent {
    uint64_t fe_logical;      /* byte offset of the extent in the file */
    uint64_t fe_physical;     /* byte offset of the extent on the device */
    uint64_t fe_length;       /* its length in bytes */
    uint64_t fe_reserved64[2];
    uint32_t fe_flags;        /* FIEMAP_EXTENT_* */
    uint32_t fe_reserved[3];
};

struct fiemap {
    uint64_t fm_start;           /* byte offset (inclusive) to map from */
    uint64_t fm_length;          /* bytes to map */
    uint32_t fm_flags;           /* FIEMAP_FLAG_* in, and out */
    uint32_t fm_mapped_extents;  /* out: extents mapped */
    uint32_t fm_extent_count;    /* in: room in fm_extents[] (0: count only) */
    uint32_t fm_reserved;
    struct fiemap_extent fm_extents[];
};

#define FIEMAP_MAX_OFFSET           (~0ULL)

#define FIEMAP_FLAG_SYNC            0x00000001
#define FIEMAP_FLAG_XATTR           0x00000002
#define FIEMAP_FLAG_CACHE           0x00000004
#define FIEMAP_FLAGS_COMPAT         (FIEMAP_FLAG_SYNC | FIEMAP_FLAG_XATTR)

#define FIEMAP_EXTENT_LAST          0x00000001
#define FIEMAP_EXTENT_UNKNOWN       0x00000002
#define FIEMAP_EXTENT_DELALLOC      0x00000004
#define FIEMAP_EXTENT_ENCODED       0x00000008
#define FIEMAP_EXTENT_DATA_ENCRYPTED 0x00000080
#define FIEMAP_EXTENT_NOT_ALIGNED   0x00000100
#define FIEMAP_EXTENT_DATA_INLINE   0x00000200
#define FIEMAP_EXTENT_DATA_TAIL     0x00000400
#define FIEMAP_EXTENT_UNWRITTEN     0x00000800
#define FIEMAP_EXTENT_MERGED        0x00001000
#define FIEMAP_EXTENT_SHARED        0x00002000

#endif /* PXX_CRTL_LINUX_FIEMAP_H */
