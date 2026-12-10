#pragma once
#ifndef SECURECURTAIN_LINUX_DRIVER_SERVER_H
#define SECURECURTAIN_LINUX_DRIVER_SERVER_H

#include "stdint.h"
#include "stddef.h"
#include "stdarg.h"
#include "linux_net_ipc.h"

#define LINUX_DRIVER_SERVER_MAGIC 0x4C445256U /* "LDRV" */
#define DRIVER_PAYLOAD_MAX_SIZE   4096U

/* Allocation flags for driver server shim */
#define GFP_KERNEL 0x01U
#define GFP_ZERO   0x02U

/* Driver IPC Commands */
#define DRIVER_CMD_READ         0x01U
#define DRIVER_CMD_WRITE        0x02U
#define DRIVER_CMD_SEEK         0x03U
#define DRIVER_CMD_GET_CAPACITY 0x04U

/* Driver Status / Error Codes */
#define DRIVER_STATUS_SUCCESS       0
#define DRIVER_ERROR_INVALID_CMD   -1
#define DRIVER_ERROR_NO_MEMORY     -2
#define DRIVER_ERROR_BAD_PAYLOAD   -3
#define DRIVER_ERROR_OUT_OF_BOUNDS -4
#define DRIVER_ERROR_IO_FAILURE    -5

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t command_id;
    uint32_t sequence_num;
    uint32_t status_code;
    uint64_t block_index;
    uint32_t block_count;
    uint32_t payload_len;
    uint8_t  payload[DRIVER_PAYLOAD_MAX_SIZE];
} driver_ipc_packet_t;

void* kmalloc(size_t size, uint32_t flags);
void kfree(const void* ptr);
int printk(const char* fmt, ...);

int linux_network_server_process_ipc(const net_stack_ipc_packet_t* req,
                                     net_stack_ipc_packet_t* res);

int mock_disk_execute_io(uint32_t cmd,
                         uint64_t block_idx,
                         uint32_t block_cnt,
                         uint8_t* buffer,
                         uint32_t buffer_size,
                         uint32_t* bytes_processed);

void init_linux_driver_server(const char* socket_path);
int driver_server_event_loop(const char* socket_path);

#endif /* SECURECURTAIN_LINUX_DRIVER_SERVER_H */
