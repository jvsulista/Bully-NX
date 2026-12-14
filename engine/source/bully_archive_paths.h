#ifndef BULLY_ARCHIVE_PATHS_H
#define BULLY_ARCHIVE_PATHS_H
#include <stdint.h>
/* Android guest paths for the three archives used by WarMedia. */
const char *bully_archive_guest(int index);
uint64_t bully_archive_expected_size(int index);
#endif
