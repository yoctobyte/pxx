/* Layout probe for crtl's <linux/fiemap.h>, <linux/raid/md_u.h> and md_p.h:
   sizes, offsets, ioctl numbers and flag values, printed by pxx with crtl's
   headers alone (PXX_NO_HOST_INCLUDE=1) and by gcc with the host's kernel
   headers. GRUB 2.14's osdep/linux/blocklist.c and getroot.c. */
#include <stdio.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <linux/types.h>
#include <linux/major.h>
#include <linux/raid/md_u.h>
#include <linux/fs.h>
#include <linux/fiemap.h>
#include <linux/raid/md_p.h>
#define O(T, f) printf("  %s.%s @%zu sz%zu\n", #T, #f, offsetof(T, f), sizeof(((T *)0)->f))
int main(void) {
  printf("mdu_version_t %zu\n", sizeof(mdu_version_t)); O(mdu_version_t, major); O(mdu_version_t, minor); O(mdu_version_t, patchlevel);
  printf("mdu_array_info_t %zu\n", sizeof(mdu_array_info_t));
  O(mdu_array_info_t, major_version); O(mdu_array_info_t, ctime); O(mdu_array_info_t, level); O(mdu_array_info_t, not_persistent);
  O(mdu_array_info_t, utime); O(mdu_array_info_t, state); O(mdu_array_info_t, spare_disks); O(mdu_array_info_t, layout); O(mdu_array_info_t, chunk_size);
  printf("mdu_disk_info_t %zu\n", sizeof(mdu_disk_info_t)); O(mdu_disk_info_t, number); O(mdu_disk_info_t, raid_disk); O(mdu_disk_info_t, state);
  printf("RAID_VERSION %#lx GET_ARRAY_INFO %#lx GET_DISK_INFO %#lx\n", (unsigned long)RAID_VERSION, (unsigned long)GET_ARRAY_INFO, (unsigned long)GET_DISK_INFO);
  printf("fiemap %zu fiemap_extent %zu\n", sizeof(struct fiemap), sizeof(struct fiemap_extent));
  O(struct fiemap, fm_start); O(struct fiemap, fm_length); O(struct fiemap, fm_flags); O(struct fiemap, fm_mapped_extents); O(struct fiemap, fm_extent_count); O(struct fiemap, fm_reserved); printf("  fm_extents @%zu\n", offsetof(struct fiemap, fm_extents));
  O(struct fiemap_extent, fe_logical); O(struct fiemap_extent, fe_physical); O(struct fiemap_extent, fe_length); O(struct fiemap_extent, fe_reserved64); O(struct fiemap_extent, fe_flags); O(struct fiemap_extent, fe_reserved);
  printf("FS_IOC_FIEMAP %#lx\n", (unsigned long)FS_IOC_FIEMAP);
  printf("FLAG_SYNC %d XATTR %d CACHE %d COMPAT %#x\n", FIEMAP_FLAG_SYNC, FIEMAP_FLAG_XATTR, FIEMAP_FLAG_CACHE, FIEMAP_FLAGS_COMPAT);
  printf("EXT LAST %#x UNKNOWN %#x DELALLOC %#x ENCODED %#x ENCRYPTED %#x NOT_ALIGNED %#x INLINE %#x TAIL %#x UNWRITTEN %#x MERGED %#x SHARED %#x\n",
    FIEMAP_EXTENT_LAST, FIEMAP_EXTENT_UNKNOWN, FIEMAP_EXTENT_DELALLOC, FIEMAP_EXTENT_ENCODED, FIEMAP_EXTENT_DATA_ENCRYPTED, FIEMAP_EXTENT_NOT_ALIGNED,
    FIEMAP_EXTENT_DATA_INLINE, FIEMAP_EXTENT_DATA_TAIL, FIEMAP_EXTENT_UNWRITTEN, FIEMAP_EXTENT_MERGED, FIEMAP_EXTENT_SHARED);
  printf("MAX_OFFSET %#llx\n", (unsigned long long)FIEMAP_MAX_OFFSET);
  printf("MD_DISK FAULTY %d ACTIVE %d SYNC %d REMOVED %d CLUSTER_ADD %d CANDIDATE %d FAILFAST %d WRITEMOSTLY %d JOURNAL %d\n", MD_DISK_FAULTY, MD_DISK_ACTIVE, MD_DISK_SYNC, MD_DISK_REMOVED, MD_DISK_CLUSTER_ADD, MD_DISK_CANDIDATE, MD_DISK_FAILFAST, MD_DISK_WRITEMOSTLY, MD_DISK_JOURNAL);
  return 0; }
