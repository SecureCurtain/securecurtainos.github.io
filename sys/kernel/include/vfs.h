#pragma once
#include "stdint.h"
#include "stddef.h"
#include "ipc.h" // Needed to route messages via secure handles

#define VFS_FILE       0x01
#define VFS_DIRECTORY  0x02
#define VFS_MOUNTPOINT 0x03

// ðŸ›¡ï¸ SECURITY: Standardized VFS Command Identifiers for User-Space IPC Routing
#define VFS_CMD_OPEN   0x201
#define VFS_CMD_CLOSE  0x202
#define VFS_CMD_READ   0x203
#define VFS_CMD_WRITE  0x204

// ðŸ›¡ï¸ SECURITY FIXED: Clean structure definition. Function pointers are completely removed.
typedef struct vfs_node {
    char           name[128];         // File or directory descriptor name
    uint32_t       flags;             // Node type definition (File, Dir, etc.)
    size_t         length;            // Total file size in bytes
    uint32_t       inode;             // Low-level structural identifier index
    
    ipc_handle_t   driver_ipc_handle; // ðŸ›¡ï¸ Validated kernel proxy handle targeting an isolated Ring 3 driver process
    uint32_t       fs_internal_id;    // FS-specific node descriptor ID passed to the user-space driver
} vfs_node_t;

// --- ðŸ›¡ï¸ STRUCTURED IPC PAYLOAD SCHEMAS ---
// These structures pack arguments safely inside ipc_message_t containers
typedef struct {
    uint32_t fs_internal_id;
    size_t   offset;
    size_t   size;
} __attribute__((packed)) vfs_ipc_io_request_t;

// --- Primary API Entry Points ---
void   init_vfs(void);
int    vfs_mount(const char* path, ipc_handle_t driver_server_handle);
vfs_node_t* vfs_get_root(void);

/**
 * ðŸ›¡ï¸ PROXIED MICROKERNEL FILE OPERATIONS
 * These interfaces no longer execute local code. They pass structural arguments
 * across system rings, keeping complex file parsing entirely within user space.
 */
size_t vfs_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* user_space_buffer);
size_t vfs_write(vfs_node_t* node, size_t offset, size_t size, const uint8_t* user_space_buffer);

vfs_node_t* vfs_lookup_path(vfs_node_t* start_node, const char* path);
