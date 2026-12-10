#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"
#include "vfs_shredder.h"

#define SHIM_MAX_VFS_FILES   16
#define SHIM_MAX_FILE_BYTES  4096
#define SHIM_SWAP_SECTORS    64
#define SHIM_AUDIT_BYTES     16384

typedef struct {
    bool     in_use;
    char     path[128];
    uint8_t  data[SHIM_MAX_FILE_BYTES];
    uint32_t size;
} ShimVfsSlot;

static ShimVfsSlot g_vfs_slots[SHIM_MAX_VFS_FILES];
static uint8_t     g_swap_storage[SHIM_SWAP_SECTORS * 512];
static uint8_t     g_audit_log_storage[SHIM_AUDIT_BYTES];
static uint32_t    g_audit_log_size = 0;

static int find_vfs_slot(const char* path) {
    if (path == NULL) return -1;
    for (int i = 0; i < SHIM_MAX_VFS_FILES; i++) {
        if (g_vfs_slots[i].in_use && kstrcmp(g_vfs_slots[i].path, path) == 0) {
            return i;
        }
    }
    return -1;
}

static int alloc_vfs_slot(const char* path) {
    int existing = find_vfs_slot(path);
    if (existing >= 0) return existing;
    for (int i = 0; i < SHIM_MAX_VFS_FILES; i++) {
        if (!g_vfs_slots[i].in_use) {
            g_vfs_slots[i].in_use = true;
            kmemset(g_vfs_slots[i].path, 0, sizeof(g_vfs_slots[i].path));
            kstrncpy(g_vfs_slots[i].path, path, sizeof(g_vfs_slots[i].path) - 1);
            g_vfs_slots[i].size = 0;
            return i;
        }
    }
    return -1;
}

int32_t vfs_open(const char* path, const char* mode) {
    (void)mode;
    int slot = find_vfs_slot(path);
    if (slot < 0) {
        slot = alloc_vfs_slot(path);
    }
    return (slot >= 0) ? (int32_t)(slot + 3) : -1;
}

int32_t sys_vfs_open(const char* path, int32_t flags) {
    (void)flags;
    return vfs_open(path, "rw");
}

void sys_vfs_close(int32_t fd) {
    (void)fd;
}

int vfs_write_file(const char* path, const void* data, size_t size) {
    if (path == NULL || data == NULL) return -1;
    int slot = alloc_vfs_slot(path);
    if (slot < 0) return -1;
    uint32_t copy_len = (size > SHIM_MAX_FILE_BYTES) ? SHIM_MAX_FILE_BYTES : (uint32_t)size;
    kmemcpy(g_vfs_slots[slot].data, data, copy_len);
    g_vfs_slots[slot].size = copy_len;
    return (int)copy_len;
}

void native_vfs_read_file(const char* path, char* out_buf, size_t max_len) {
    if (out_buf == NULL || max_len == 0) return;
    kmemset(out_buf, 0, max_len);
    int slot = find_vfs_slot(path);
    if (slot >= 0 && g_vfs_slots[slot].size > 0) {
        size_t n = (g_vfs_slots[slot].size < (max_len - 1)) ? g_vfs_slots[slot].size : (max_len - 1);
        kmemcpy(out_buf, g_vfs_slots[slot].data, n);
        out_buf[n] = '\0';
    }
}

bool vfs_delete_file(const char* path) {
    int slot = find_vfs_slot(path);
    if (slot < 0) return false;
    kmemset(&g_vfs_slots[slot], 0, sizeof(ShimVfsSlot));
    return true;
}

bool vfs_rename_file(const char* old_path, const char* new_path) {
    if (old_path == NULL || new_path == NULL) return false;
    int slot = find_vfs_slot(old_path);
    if (slot < 0) return false;
    kmemset(g_vfs_slots[slot].path, 0, sizeof(g_vfs_slots[slot].path));
    kstrncpy(g_vfs_slots[slot].path, new_path, sizeof(g_vfs_slots[slot].path) - 1);
    return true;
}

void vfs_sync_cache_to_disk(void) {
    /* In-memory VFS write-through buffer is already coherent */
}

bool vfs_query_allocation_map(const char* path, DiskAllocationMap* out_map) {
    if (out_map == NULL) return false;
    int slot = find_vfs_slot(path);
    if (slot < 0) {
        out_map->is_valid = false;
        out_map->start_sector = 0;
        out_map->sector_count = 0;
        out_map->file_size_bytes = 0;
        return false;
    }
    out_map->is_valid = true;
    out_map->start_sector = (uint32_t)(slot * 8);
    out_map->sector_count = (g_vfs_slots[slot].size + 511U) / 512U;
    if (out_map->sector_count == 0) out_map->sector_count = 1;
    out_map->file_size_bytes = g_vfs_slots[slot].size;
    return true;
}

uint32_t fat32_driver_open(const char* path, uint32_t flags) {
    int32_t fd = sys_vfs_open(path, (int32_t)flags);
    return (fd >= 0) ? (uint32_t)fd : 0;
}

uint32_t native_ext2_driver_open(const char* path, uint32_t flags) {
    int32_t fd = sys_vfs_open(path, (int32_t)flags);
    return (fd >= 0) ? (uint32_t)fd : 0;
}

void native_disk_read_sector(uint64_t sector_index, uint8_t* buffer) {
    if (buffer == NULL) return;
    if (sector_index < SHIM_SWAP_SECTORS) {
        kmemcpy(buffer, &g_swap_storage[sector_index * 512ULL], 512);
    } else {
        kmemset(buffer, 0, 512);
    }
}

void native_disk_read_cluster(uint64_t vcn_index, uint8_t* buffer) {
    if (buffer == NULL) return;
    kmemset(buffer, 0, 4096);
    for (uint64_t i = 0; i < 8; i++) {
        native_disk_read_sector((vcn_index * 8ULL) + i, buffer + (i * 512ULL));
    }
}

void read_raw_disk_sector(uint16_t port, uint32_t sector, uint8_t* buffer) {
    (void)port;
    native_disk_read_sector((uint64_t)sector, buffer);
}

void write_raw_disk_sector(uint16_t port, uint32_t sector, const uint8_t* buffer) {
    (void)port;
    if (buffer != NULL && sector < SHIM_SWAP_SECTORS) {
        kmemcpy(&g_swap_storage[(uint64_t)sector * 512ULL], buffer, 512);
    }
}

void clear_vfs_swap_header(void) {
    kmemset(g_swap_storage, 0, 512);
}

void read_block_from_vfs_swap_node(uint32_t sector, uint8_t* destination) {
    native_disk_read_sector((uint64_t)sector, destination);
}

void write_block_to_vfs_swap_node(uint32_t sector, const uint8_t* data) {
    write_raw_disk_sector(0x1F0, sector, data);
}

void read_vfs_audit_log_sector(uint32_t byte_offset, uint8_t* dest, uint32_t size) {
    if (dest == NULL || size == 0) return;
    kmemset(dest, 0, size);
    if (byte_offset < SHIM_AUDIT_BYTES) {
        uint32_t avail = SHIM_AUDIT_BYTES - byte_offset;
        uint32_t n = (size < avail) ? size : avail;
        kmemcpy(dest, &g_audit_log_storage[byte_offset], n);
    }
}

void write_vfs_audit_log_sector(uint32_t byte_offset, const uint8_t* encrypted_data, uint32_t size) {
    if (encrypted_data == NULL || size == 0) return;
    if (byte_offset < SHIM_AUDIT_BYTES) {
        uint32_t avail = SHIM_AUDIT_BYTES - byte_offset;
        uint32_t n = (size < avail) ? size : avail;
        kmemcpy(&g_audit_log_storage[byte_offset], encrypted_data, n);
        if ((byte_offset + n) > g_audit_log_size) {
            g_audit_log_size = byte_offset + n;
        }
    }
}

uint32_t query_current_audit_log_size(void) {
    return g_audit_log_size;
}
