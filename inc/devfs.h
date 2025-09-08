#pragma once
#include <fs.h>

typedef struct dev_handle {
        vfs_node_t *node;
} dev_handle_t;

vfs_node_t *devfs_root(void);
void devfs_set_root(vfs_node_t *root);
int devfs_add_chardev(const char *name, uint32_t mode);
int devfs_add_blockdev(const char *name, uint32_t mode);


