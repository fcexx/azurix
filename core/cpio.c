#include <cpio.h>
#include <video.h>
#include <string.h>
#include <modules.h>

#define MAX_CPIO_FILES 64

static struct cpio_file cpio_files[MAX_CPIO_FILES];
static int cpio_file_count = 0;

static uint32_t hex_to_uint32(const char *hex) {
    uint32_t result = 0;
    for (int i = 0; i < 8; i++) {
        char c = hex[i];
        uint32_t val;
        if (c >= '0' && c <= '9') val = c - '0';
        else if (c >= 'a' && c <= 'f') val = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') val = c - 'A' + 10;
        else return 0;
        result = (result << 4) | val;
    }
    return result;
}

static int is_valid_cpio_header(const struct cpio_newc_header *header) {
    return (memcmp(header->c_magic, CPIO_NEWC_MAGIC, 6) == 0);
}

int cpio_parse(void *archive_data, size_t archive_size) {
    if (!archive_data || archive_size == 0) {
        kprintf("[cpio] Invalid archive data\n");
        return -1;
    }

    kprintf("[cpio] Parsing cpio archive, size: %u bytes\n", (unsigned int)archive_size);
    
    uint8_t *data = (uint8_t*)archive_data;
    size_t offset = 0;
    cpio_file_count = 0;

    while (offset < archive_size && cpio_file_count < MAX_CPIO_FILES) {
        if (offset + sizeof(struct cpio_newc_header) > archive_size) {
            kprintf("[cpio] Archive truncated\n");
            break;
        }

        struct cpio_newc_header *header = (struct cpio_newc_header*)(data + offset);
        
        if (!is_valid_cpio_header(header)) {
            kprintf("[cpio] Invalid cpio header at offset %u\n", (unsigned int)offset);
            break;
        }

        uint32_t namesize = hex_to_uint32(header->c_namesize);
        uint32_t filesize = hex_to_uint32(header->c_filesize);

        char *filename = (char*)(data + offset + sizeof(struct cpio_newc_header));
        char *store_name = filename;
        if (store_name[0] == '.' && store_name[1] == '/') store_name += 2; // normalize "./foo" -> "foo"
        
        if (strcmp(filename, CPIO_TRAILER) == 0) {
            kprintf("[cpio] Found trailer, parsing complete\n");
            break;
        }

        if (namesize > 0 && filename[0] != '\0') {
            cpio_files[cpio_file_count].name = store_name;
            cpio_files[cpio_file_count].size = filesize;
            cpio_files[cpio_file_count].mode = hex_to_uint32(header->c_mode);
            cpio_files[cpio_file_count].uid = hex_to_uint32(header->c_uid);
            cpio_files[cpio_file_count].gid = hex_to_uint32(header->c_gid);

            size_t header_and_name = sizeof(struct cpio_newc_header) + namesize;
            size_t pad1 = (4 - (header_and_name % 4)) % 4; // align to 4
            size_t data_start = offset + header_and_name + pad1;

            if (filesize > 0) {
                cpio_files[cpio_file_count].data = data + data_start;
            } else {
                cpio_files[cpio_file_count].data = NULL;
            }

            kprintf("[cpio] File: %s, size: %u, mode: %o\n",
                   store_name, (unsigned int)filesize, cpio_files[cpio_file_count].mode);
                   
            cpio_file_count++;
        }

        size_t header_and_name = sizeof(struct cpio_newc_header) + namesize;
        size_t pad_after_name = (4 - (header_and_name % 4)) % 4;
        size_t next = offset + header_and_name + pad_after_name + filesize;
        size_t pad_after_file = (4 - (filesize % 4)) % 4;
        offset = next + pad_after_file;
    }

    kprintf("[cpio] Parsed %d files from archive\n", cpio_file_count);
    //for (;;);
    return cpio_file_count;
}

void cpio_list_files(void) {
    kprintf("[cpio] Archive contains %d files:\n", cpio_file_count);
    
    for (int i = 0; i < cpio_file_count; i++) {
        kprintf("  %s (%u bytes, mode: %o)\n", 
               cpio_files[i].name, 
               (unsigned int)cpio_files[i].size,
               cpio_files[i].mode);
    }
}

void *cpio_get_file(const char *filename, size_t *size) {
        kprintf("[cpio] searching for file: '%s'\n", filename);
        for (int i = 0; i < cpio_file_count; i++) {
                kprintf("[cpio] checking file[%d]: '%s'\n", i, cpio_files[i].name);
                if (strcmp(cpio_files[i].name, filename) == 0 ||
                    (filename[0] == '/' && strcmp(cpio_files[i].name, filename + 1) == 0)) {
                    kprintf("[cpio] found file '%s' at index %d\n", filename, i);
                    if (size) *size = cpio_files[i].size;
                    return cpio_files[i].data;
                }
        }
        kprintf("[cpio] file '%s' not found\n", filename);
        return NULL;
}

void cpio_extract_all(void) {
    kprintf("[cpio] Extracting all files from archive...\n");
    
    for (int i = 0; i < cpio_file_count; i++) {
        if (cpio_files[i].data && cpio_files[i].size > 0) {
            kprintf("[cpio] Extracted: %s (%u bytes)\n", 
                   cpio_files[i].name, 
                   (unsigned int)cpio_files[i].size);
            
            if (strcmp(cpio_files[i].name, "hello.txt") == 0) {
                char *content = (char*)cpio_files[i].data;
                content[cpio_files[i].size] = '\0';
                kprintf("[cpio] Content of hello.txt: %s\n", content);
            }
        }
    }
}

const struct cpio_file *cpio_find(const char *filename) {
    for (int i = 0; i < cpio_file_count; i++) {
        if (strcmp(cpio_files[i].name, filename) == 0 ||
            (filename[0] == '/' && strcmp(cpio_files[i].name, filename + 1) == 0)) {
            return &cpio_files[i];
        }
    }
    return NULL;
}

