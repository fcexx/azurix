#include <fs.h>
#include <video.h>
#include <mmu.h>

typedef struct procfs_node {
        vfs_node_t vn;
} procfs_node_t;

static int procfs_readdir(vfs_node_t *n, int idx, const char **name_out, vfs_node_t **node_out) {
        (void)n; (void)idx; (void)name_out; (void)node_out; return 0;
}

static vfs_ops_t ops = {
        .read = 0, .write = 0, .readdir = procfs_readdir, .mkdir = 0, .create = 0
};

vfs_node_t *procfs_create_root(void) {
        procfs_node_t *r = (procfs_node_t*)kmalloc(sizeof(procfs_node_t));
        r->vn.name = "/"; r->vn.mode = 0040555; r->vn.size = 0; r->vn.ops = &ops;
        return &r->vn;
}


