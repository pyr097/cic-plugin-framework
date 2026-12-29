/* PC tests on Windows only: MinGW has no statvfs. It fails, as on a Linux PC without the disk of the CIC. */
#ifndef CFW_TEST_STATVFS_H
#define CFW_TEST_STATVFS_H
struct statvfs { unsigned long f_bavail, f_frsize; };
static inline int statvfs(const char *path, struct statvfs *disk) { (void)path; (void)disk; return -1; }
#endif
