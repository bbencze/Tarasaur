//Recreation of tarasaur.h file provided for assignment

#ifndef TARASAUR_API_H
#define TARASAUR_API_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#define TARASAUR_MAGIC_NUMBER "#<tarannosaurus>\n"
#define TARASAUR_VERSION 1
#define TARASAUR_MAX_NAME_LEN 25

#define TARASAUR_OPTIONS "cxtTVf:vh"

typedef struct {
    char            name[TARASAUR_MAX_NAME_LEN];
    size_t          size;
    mode_t          mode;
    uid_t           uid;
    gid_t           gid;
    struct timespec atime;
    struct timespec mtime;
    off_t           data_offset;
    uint32_t        crc32_data;
    uint32_t        crc32_header;
} tarasaur_directory_t;

typedef enum {
    ACTION_NONE = 0,
    ACTION_CREATE,
    ACTION_EXTRACT,
    ACTION_TOC_SHORT,
    ACTION_TOC_LONG,
    ACTION_VALIDATE
} tarasaur_action_t;

#define TARASAUR_ERR_INVALID_OPTION 2
#define TARASAUR_ERR_NO_ARCHIVE     3
#define TARASAUR_ERR_NO_ACTION      4
#define TARASAUR_ERR_EXTRACT        5
#define TARASAUR_ERR_CREATE         6
#define TARASAUR_ERR_TOC            7
#define TARASAUR_ERR_BAD_MAGIC      8
#define TARASAUR_ERR_READ           9
#define TARASAUR_ERR_VALIDATE       10

#ifndef MIN
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#endif

#endif //TARASAUR_API_H 
