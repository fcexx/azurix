#pragma once

#include <stdint.h>
#include <mb2.h>

#define MAX_MODULES 16

struct module_info {
    uint32_t start_addr;
    uint32_t end_addr;
    char cmdline[256];
    uint32_t size;
};

struct multiboot2_info {
    uint32_t total_size;
    uint32_t reserved;
    struct multiboot2_tag *tags;
};

extern struct module_info modules[MAX_MODULES];
extern uint32_t module_count;

void parse_multiboot2_info(uint64_t multiboot_info);
void print_modules_info(void);
void* get_module_data(uint32_t index);
uint32_t get_module_size(uint32_t index);
const char* get_module_cmdline(uint32_t index);
