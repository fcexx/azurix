#include <fs.h>
#include <string.h>
#include <video.h>
#include <mmu.h>

typedef struct tmpfs_node {
        vfs_node_t vn;
        struct tmpfs_node *first_child;
        struct tmpfs_node *next_sibling;
        char *data;
} tmpfs_node_t;

static int tmpfs_readdir(vfs_node_t *n, int idx, const char **name_out, vfs_node_t **node_out) {
        tmpfs_node_t *cur = ((tmpfs_node_t*)n)->first_child;
        int i = 0;
        while (cur) {
                if (i == idx) { *name_out = cur->vn.name; *node_out = &cur->vn; return 1; }
                cur = cur->next_sibling; i++;
        }
        return 0;
}

static vfs_ops_t ops = {
        .read = 0, .write = 0, .readdir = tmpfs_readdir, .mkdir = 0, .create = 0
};

vfs_node_t *tmpfs_create_root(void) {
        tmpfs_node_t *r = (tmpfs_node_t*)kmalloc(sizeof(tmpfs_node_t));
        r->vn.name = "/";
        r->vn.mode = 0040755; // dir
        r->vn.size = 0;
        r->vn.ops = &ops;
        r->first_child = 0;
        r->next_sibling = 0;
        r->data = 0;
        return &r->vn;
}


