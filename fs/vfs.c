#include <fs.h>
#include <string.h>
#include <video.h>

#define MAX_MOUNTS 16

typedef struct mount_entry {
        const char *path;
        vfs_node_t *root;
} mount_entry_t;

static mount_entry_t mounts[MAX_MOUNTS];
static int mount_count = 0;

void vfs_init(void) {
        mount_count = 0;
}

int vfs_mount(const char *path, vfs_node_t *root) {
        if (mount_count >= MAX_MOUNTS) return -1;
        mounts[mount_count].path = path;
        mounts[mount_count].root = root;
        mount_count++;
        //kprintf("[vfs] mounted %s\n", path);
        return 0;
}

vfs_node_t *vfs_lookup(const char *path) {
        // naive: exact match of mount points only
        for (int i = 0; i < mount_count; ++i) {
                if (strcmp(mounts[i].path, path) == 0) return mounts[i].root;
        }
        return NULL;
}
void vfs_print_list(char *path) {
        (void)path;
        for (int i = 0; i < mount_count; ++i) {
                kprintf("[vfs] %s: %s\n", mounts[i].path, mounts[i].root->name);
        }
}
