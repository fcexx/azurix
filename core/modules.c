#include <string.h>
#include <modules.h>
#include <video.h>
#include <cpio.h>
#include <debug.h>

struct module_info modules[MAX_MODULES];
uint32_t module_count = 0;

void parse_multiboot2_info(uint64_t multiboot_info) {
    if (multiboot_info == 0) {
        kprintf("[modules] No multiboot2 info provided\n");
        return;
    }

    struct multiboot2_info *info = (struct multiboot2_info*)multiboot_info;
    uint8_t *base = (uint8_t*)info;
    uint8_t *end  = base + info->total_size;
    struct multiboot2_tag *tag = (struct multiboot2_tag*)(base + 8);

    kprintf("[modules] Parsing multiboot2 info at 0x%llx\n", multiboot_info);
    kprintf("[modules] Total size: %u bytes\n", (unsigned int)info->total_size);
    qprintf("[modules] mbi: base=0x%016llx size=%u end=0x%016llx\n", (uint64_t)(uintptr_t)base, (unsigned)info->total_size, (uint64_t)(uintptr_t)end);

    while ((uint8_t*)tag + sizeof(*tag) <= end && tag->type != MULTIBOOT2_TAG_TYPE_END) {
        qprintf("[mb2] tag type=%u size=%u at=0x%016llx\n", (unsigned)tag->type, (unsigned)tag->size, (uint64_t)(uintptr_t)tag);
        uint32_t tsz = tag->size;
        if (tsz < 8) {
            kprintf("[modules] invalid tag size %u, abort\n", (unsigned)tsz);
            break;
        }
        switch (tag->type) {
            case MULTIBOOT2_TAG_TYPE_MODULE:
                if (module_count < MAX_MODULES) {
                    struct multiboot2_tag_module *module_tag = (struct multiboot2_tag_module*)tag;
                    modules[module_count].start_addr = module_tag->mod_start;
                    modules[module_count].end_addr = module_tag->mod_end;
                    modules[module_count].size = module_tag->mod_end - module_tag->mod_start;
                    
                    if (module_tag->size > 16) {
                        strcpy(modules[module_count].cmdline, module_tag->cmdline);
                    } else {
                        modules[module_count].cmdline[0] = '\0';
                    }
                    
                    kprintf("[modules] Module %u: 0x%x-0x%x (%u bytes) cmdline: '%s'\n", 
                           (unsigned int)module_count, 
                           modules[module_count].start_addr,
                           modules[module_count].end_addr,
                           (unsigned int)modules[module_count].size,
                           modules[module_count].cmdline);
                    
                    qprintf("[modules] module[%u] 0x%08x..0x%08x size=%u cmd='%s'\n", (unsigned)module_count, modules[module_count].start_addr, modules[module_count].end_addr, (unsigned)modules[module_count].size, modules[module_count].cmdline);
                    if (strstr(modules[module_count].cmdline, "initrd") != NULL) {
                        kprintf("[modules] Found initrd module, attempting to parse as cpio\n");
                        if (cpio_parse((void*)(uintptr_t)modules[module_count].start_addr, 
                                      modules[module_count].size) > 0) {
                            cpio_list_files();
                            cpio_extract_all();
                        }
                    }
                    
                    module_count++;
                }
                break;
                
            case MULTIBOOT2_TAG_TYPE_CMDLINE:
                {
                    struct multiboot2_tag_string *cmdline_tag = (struct multiboot2_tag_string*)tag;
                    kprintf("[modules] Kernel cmdline: %s\n", cmdline_tag->string);
                }
                break;
                
            case MULTIBOOT2_TAG_TYPE_BOOT_LOADER_NAME:
                {
                    struct multiboot2_tag_string *loader_tag = (struct multiboot2_tag_string*)tag;
                    kprintf("[modules] Boot loader: %s\n", loader_tag->string);
                }
                break;
                
            case MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO:
                {
                    struct multiboot2_tag_basic_meminfo *mem_tag = (struct multiboot2_tag_basic_meminfo*)tag;
                    kprintf("[modules] Memory: %u KB - %u KB\n", mem_tag->mem_lower, mem_tag->mem_upper);
                }
                break;
        }
        
        uint8_t *next = (uint8_t*)tag + ((tsz + 7) & ~7);
        if (next <= (uint8_t*)tag || next > end) {
            kprintf("[modules] next tag out of bounds, abort\n");
            break;
        }
        tag = (struct multiboot2_tag*)next;
    }
    
    kprintf("[modules] Found %u modules\n", module_count);
}

void print_modules_info(void) {
    kprintf("[modules] Total modules loaded: %u\n", module_count);
    
    for (uint32_t i = 0; i < module_count; i++) {
        kprintf("[modules] Module %u:\n", i);
        kprintf("  Address: 0x%x - 0x%x\n", modules[i].start_addr, modules[i].end_addr);
        kprintf("  Size: %u bytes\n", modules[i].size);
        kprintf("  Cmdline: '%s'\n", modules[i].cmdline);
    }
}

void* get_module_data(uint32_t index) {
    if (index >= module_count) {
        return NULL;
    }
    return (void*)(uintptr_t)modules[index].start_addr;
}

uint32_t get_module_size(uint32_t index) {
    if (index >= module_count) {
        return 0;
    }
    return modules[index].size;
}

const char* get_module_cmdline(uint32_t index) {
    if (index >= module_count) {
        return NULL;
    }
    return modules[index].cmdline;
}
