#pragma once
#include <stdint.h>

// Minimal ELF64 definitions sufficient for static PIE/non-PIE user binaries

#define ELF_MAGIC 0x464C457FU /* '\x7FELF' */

typedef struct {
        uint32_t e_magic;      // 0x7FELF
        uint8_t  e_class;      // 2 = 64-bit
        uint8_t  e_data;       // 1 = little-endian
        uint8_t  e_version;    // 1
        uint8_t  e_osabi;      // 0 = System V
        uint8_t  e_abiversion; // 0
        uint8_t  e_pad[7];

        uint16_t e_type;       // 2 = EXEC, 3 = DYN
        uint16_t e_machine;    // 62 = x86_64
        uint32_t e_version2;   // 1
        uint64_t e_entry;      // entry point
        uint64_t e_phoff;      // program header offset
        uint64_t e_shoff;      // section header offset
        uint32_t e_flags;      // flags
        uint16_t e_ehsize;     // ELF header size
        uint16_t e_phentsize;  // program header entry size
        uint16_t e_phnum;      // number of program headers
        uint16_t e_shentsize;  // section header entry size
        uint16_t e_shnum;      // number of section headers
        uint16_t e_shstrndx;   // section name string table index
} __attribute__((packed)) elf64_ehdr_t;

typedef struct {
        uint32_t p_type;   // 1 = PT_LOAD
        uint32_t p_flags;  // PF_X/PF_W/PF_R
        uint64_t p_offset; // file offset
        uint64_t p_vaddr;  // virtual address
        uint64_t p_paddr;  // physical (ignored)
        uint64_t p_filesz; // size in file
        uint64_t p_memsz;  // size in memory
        uint64_t p_align;  // alignment
} __attribute__((packed)) elf64_phdr_t;

#define PT_LOAD 1
#define PT_TLS  7
#define PT_DYNAMIC 2
// p_flags
#define PF_X 0x1
#define PF_W 0x2
#define PF_R 0x4

typedef struct {
        void *entry;
        void *base;      // pointer to original ELF file buffer (initrd)
        uint64_t size;   // size of original ELF file buffer
        uint16_t etype;  // ET_EXEC or ET_DYN
        uint64_t image_base; // minimal PT_LOAD vaddr aligned down
        uint64_t phdr_vaddr;
        uint64_t phent_size;
        uint64_t phnum;
        uint64_t brk_base; // page-aligned end of RW segments
        // TLS (PT_TLS)
        uint64_t tls_offset;   // file offset of TLS init image
        uint64_t tls_filesz;   // size of init image
        uint64_t tls_memsz;    // total TLS size
        uint64_t tls_align;    // required alignment
} elf_image_t;

// e_type
#define ET_NONE 0
#define ET_REL  1
#define ET_EXEC 2
#define ET_DYN  3

// Section headers (for relocations)
typedef struct {
        uint32_t sh_name;
        uint32_t sh_type;
        uint64_t sh_flags;
        uint64_t sh_addr;
        uint64_t sh_offset;
        uint64_t sh_size;
        uint32_t sh_link;
        uint32_t sh_info;
        uint64_t sh_addralign;
        uint64_t sh_entsize;
} __attribute__((packed)) elf64_shdr_t;

#define SHT_NULL   0
#define SHT_PROGBITS 1
#define SHT_SYMTAB 2
#define SHT_STRTAB 3
#define SHT_RELA   4

// Rela entries
typedef struct {
        uint64_t r_offset;
        uint64_t r_info;
        int64_t  r_addend;
} __attribute__((packed)) elf64_rela_t;

#define ELF64_R_SYM(i)   ((uint32_t)((i) >> 32))
#define ELF64_R_TYPE(i)  ((uint32_t)(i))

// x86_64 relocation types (subset)
#define R_X86_64_NONE      0
#define R_X86_64_64        1
#define R_X86_64_PC32      2
#define R_X86_64_GOT32     3
#define R_X86_64_PLT32     4
#define R_X86_64_COPY      5
#define R_X86_64_GLOB_DAT  6
#define R_X86_64_JUMP_SLOT 7
#define R_X86_64_RELATIVE  8
// ifunc resolver; в упрощённой реализации трактуем как RELATIVE
#define R_X86_64_IRELATIVE 37

// PT_DYNAMIC
typedef struct {
        int64_t  d_tag;
        union { uint64_t d_val; uint64_t d_ptr; } d_un;
} __attribute__((packed)) elf64_dyn_t;

#define DT_NULL    0
#define DT_RELA    7
#define DT_RELASZ  8
#define DT_RELAENT 9
// RELR compressed relative relocations (ELF gABI extension)
#define DT_RELR    0x6ffffdf5
#define DT_RELRSZ  0x6ffffdf6
#define DT_RELRENT 0x6ffffdf7

typedef uint64_t elf64_relr_t;

// Load an ELF image from a memory buffer into kernel memory (temporary) and report the entry point.
// Returns 0 on success, non-zero on error.
int elf64_load_image(const void *buf, uint64_t len, elf_image_t *out);

// Helper: look up a file in initrd (cpio) by path and try to load as ELF
int elf64_load_from_initrd(const char *path, elf_image_t *out);


