#pragma once
#include <stdint.h>

typedef struct vfs_node vfs_node_t;

typedef struct vfs_ops {
        int (*read)(vfs_node_t *node, uint64_t off, void *buf, uint64_t sz);
        int (*write)(vfs_node_t *node, uint64_t off, const void *buf, uint64_t sz);
        int (*readdir)(vfs_node_t *node, int idx, const char **name_out, vfs_node_t **node_out);
        int (*mkdir)(vfs_node_t *node, const char *name);
        int (*create)(vfs_node_t *node, const char *name, uint32_t mode);
} vfs_ops_t;

struct vfs_node {
        const char *name;
        uint32_t mode;
        uint64_t size;
        vfs_ops_t *ops;
        void *priv;
};

void vfs_init(void);
int vfs_mount(const char *path, vfs_node_t *root);
vfs_node_t *vfs_lookup(const char *path);
void vfs_print_list(char *path);

// simple registrars
vfs_node_t *tmpfs_create_root(void);
vfs_node_t *procfs_create_root(void);
vfs_node_t *sysfs_create_root(void);
vfs_node_t *devfs_create_root(void);


