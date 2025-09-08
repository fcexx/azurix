#include <fs.h>
#include <mmu.h>

typedef struct sysfs_node { vfs_node_t vn; } sysfs_node_t;

static vfs_ops_t ops = {0};

vfs_node_t *sysfs_create_root(void) {
        sysfs_node_t *r = (sysfs_node_t*)kmalloc(sizeof(sysfs_node_t));
        r->vn.name = "/"; r->vn.mode = 0040555; r->vn.size = 0; r->vn.ops = &ops;
        return &r->vn;
}


