/* Taken from linux/arch/s390/include/uapi/asm/stat.h (__s390x__ part)
 * and renamed 'struct stat' to 'struct kernel_stat' */

#ifndef _BITS_STAT_STRUCT_H
#define _BITS_STAT_STRUCT_H

struct kernel_stat {
	unsigned long  st_dev;
	unsigned long  st_ino;
	unsigned long  st_nlink;
	unsigned int   st_mode;
	unsigned int   st_uid;
	unsigned int   st_gid;
	unsigned int   __pad1;
	unsigned long  st_rdev;
	unsigned long  st_size;
	struct timespec st_atim;
	struct timespec st_mtim;
	struct timespec st_ctim;
	unsigned long  st_blksize;
	long           st_blocks;
	unsigned long  __uclibc_unused[3];
};

/* s390x stat64 is the same as stat */
#define kernel_stat64 kernel_stat

#endif
