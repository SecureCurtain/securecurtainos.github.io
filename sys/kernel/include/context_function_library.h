#pragma once
#include "stdint.h"
#include "stdbool.h"

#define CTX_MAX_LIBRARY_ENTRIES 440

enum {
    CTX_ACT_ADMIN_ROOT = 0,
    CTX_ACT_OPEN_EDITOR,
    CTX_ACT_PDF_OPS,
    CTX_ACT_FILE_RENAME_OPS,
    CTX_ACT_IMAGE_OCR,
    CTX_ACT_MEDIA_CONVERT,
    CTX_ACT_ARCHIVE_PACK_UNPACK,
    CTX_ACT_DISK_MOUNT,
    CTX_ACT_HASH_VERIFY,
    CTX_ACT_SECURE_SHRED,
    CTX_ACT_HEX_INSPECT,
    CTX_ACT_CHMOD_EXEC,
    CTX_ACT_GIT_VCS,
    CTX_ACT_OPEN_TERMINAL,
    CTX_ACT_NET_SHARE,
    CTX_ACT_CUSTOM_CMD
};

typedef struct {
    uint16_t id;
    uint8_t  batch_id;      /* 1=Dolphin/KDE, 2=Nemo, 3=Nautilus, 4=Extended, 5=Tools, 6=Custom */
    uint8_t  handler_kind;
    bool     hooked;
    bool     native_builtin;
    char     name[44];
    char     ecosystem[24];
    char     domain[28];
    char     pkg[28];
    char     notes[68];
} ContextLibraryEntry;

void init_context_function_library(void);
int  ctx_lib_get_count(void);
int  ctx_lib_get_hooked_count(void);
const ContextLibraryEntry* ctx_lib_get_entry(int idx);
bool ctx_lib_toggle_hook(int idx);
void ctx_lib_reset_defaults(void);
int  ctx_lib_add_custom(const char* name, const char* domain, const char* cmd_notes);
void ctx_lib_save_profile(void);
enum {
    CTX_TARGET_BLANK = 0,
    CTX_TARGET_FILE  = 1,
    CTX_TARGET_DIR   = 2
};

bool ctx_lib_matches_target(const ContextLibraryEntry* e, int target_type, const char* ext);