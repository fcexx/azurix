#include <fs.h>
#include <mmu.h>
#include <string.h>

typedef struct devfs_node { vfs_node_t vn; } devfs_node_t;

static vfs_ops_t ops = {0};
static vfs_node_t *g_root = 0;

vfs_node_t *devfs_create_root(void) {
        devfs_node_t *r = (devfs_node_t*)kmalloc(sizeof(devfs_node_t));
        r->vn.name = "/"; r->vn.mode = 0040755; r->vn.size = 0; r->vn.ops = &ops;
        g_root = &r->vn;
        return &r->vn;
}

vfs_node_t *devfs_root(void) { return g_root; }
void devfs_set_root(vfs_node_t *root) { g_root = root; }

int devfs_add_chardev(const char *name, uint32_t mode) {
        (void)name; (void)mode; return 0;
}
int devfs_add_blockdev(const char *name, uint32_t mode) {
        (void)name; (void)mode; return 0;
}


