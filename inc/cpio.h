#pragma once

#include <stdint.h>
#include <stddef.h>

#define CPIO_NEWC_MAGIC "070701"
#define CPIO_TRAILER "TRAILER!!!"

struct cpio_newc_header {
    char c_magic[6];
    char c_ino[8];
    char c_mode[8];
    char c_uid[8];
    char c_gid[8];
    char c_nlink[8];
    char c_mtime[8];
    char c_filesize[8];
    char c_devmajor[8];
    char c_devminor[8];
    char c_rdevmajor[8];
    char c_rdevminor[8];
    char c_namesize[8];
    char c_check[8];
};

struct cpio_file {
    char *name;
    void *data;
    size_t size;
    uint32_t mode;
    uint32_t uid;
    uint32_t gid;
};

int cpio_parse(void *archive_data, size_t archive_size);
void cpio_list_files(void);
void *cpio_get_file(const char *filename, size_t *size);
void cpio_extract_all(void);
// Return pointer to file record or NULL
const struct cpio_file *cpio_find(const char *filename);

