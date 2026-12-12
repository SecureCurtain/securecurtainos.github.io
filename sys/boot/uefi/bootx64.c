/*
 * SecureCurtain OS - Native 64-bit UEFI Bootloader (BOOTX64.EFI)
 * Loads \boot\securecurtain.elf and \boot\initrd.img from ISO/FAT,
 * discovers real UEFI GOP framebuffer, exits Boot Services, and enters 64-bit kernel.
 */
#include "stdint.h"
#include "stddef.h"

typedef uint64_t UINTN, UINT64, EFI_STATUS, EFI_PHYSICAL_ADDRESS;
typedef uint32_t UINT32;
typedef uint16_t UINT16, CHAR16;
typedef uint8_t  UINT8, BOOLEAN;
typedef void*    EFI_HANDLE;

#define EFI_SUCCESS 0ULL
#define EFIAPI __attribute__((ms_abi))

typedef struct { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; } EFI_GUID;
typedef struct { uint64_t Signature; uint32_t Revision, HeaderSize, CRC32, Reserved; } EFI_TABLE_HEADER;

typedef struct {
    uint32_t Version, HorizontalResolution, VerticalResolution, PixelFormat;
    uint32_t RedMask, GreenMask, BlueMask, ReservedMask, PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;

typedef struct {
    uint32_t MaxMode, Mode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINTN SizeOfInfo;
    EFI_PHYSICAL_ADDRESS FrameBufferBase;
    UINTN FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

typedef struct {
    void *QueryMode, *SetMode, *Blt;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *Mode;
} EFI_GRAPHICS_OUTPUT_PROTOCOL;

typedef struct _EFI_FILE_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *Open)(struct _EFI_FILE_PROTOCOL*, struct _EFI_FILE_PROTOCOL**, CHAR16*, uint64_t, uint64_t);
    EFI_STATUS (EFIAPI *Close)(struct _EFI_FILE_PROTOCOL*);
    void *Delete;
    EFI_STATUS (EFIAPI *Read)(struct _EFI_FILE_PROTOCOL*, UINTN*, void*);
    void *Write, *GetPosition;
    EFI_STATUS (EFIAPI *SetPosition)(struct _EFI_FILE_PROTOCOL*, uint64_t);
    void *GetInfo, *SetInfo, *Flush;
} EFI_FILE_PROTOCOL;

typedef struct {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *OpenVolume)(void*, EFI_FILE_PROTOCOL**);
} EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;

typedef struct {
    uint32_t Revision;
    EFI_HANDLE ParentHandle;
    void *SystemTable, *DeviceHandle;
} EFI_LOADED_IMAGE_PROTOCOL;

typedef struct {
    EFI_TABLE_HEADER Hdr;
    void *RaiseTPL, *RestoreTPL;
    EFI_STATUS (EFIAPI *AllocatePages)(int, int, UINTN, EFI_PHYSICAL_ADDRESS*);
    void *FreePages;
    EFI_STATUS (EFIAPI *GetMemoryMap)(UINTN*, void*, UINTN*, UINTN*, uint32_t*);
    EFI_STATUS (EFIAPI *AllocatePool)(int, UINTN, void**);
    void *FreePool, *CreateEvent, *SetTimer, *WaitForEvent, *SignalEvent, *CloseEvent, *CheckEvent;
    void *InstallProtocolInterface, *ReinstallProtocolInterface, *UninstallProtocolInterface;
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE, EFI_GUID*, void**);
    void *Reserved, *RegisterProtocolNotify, *LocateHandle, *LocateDevicePath, *InstallConfigurationTable;
    void *LoadImage, *StartImage, *Exit, *UnloadImage;
    EFI_STATUS (EFIAPI *ExitBootServices)(EFI_HANDLE, UINTN);
    void *GetNextMonotonicCount, *Stall, *SetWatchdogTimer, *ConnectController, *DisconnectController;
    void *OpenProtocol, *CloseProtocol, *OpenProtocolInformation, *ProtocolsPerHandle, *LocateHandleBuffer;
    EFI_STATUS (EFIAPI *LocateProtocol)(EFI_GUID*, void*, void**);
} EFI_BOOT_SERVICES;

typedef struct {
    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    uint32_t FirmwareRevision;
    EFI_HANDLE ConsoleInHandle; void *ConIn;
    EFI_HANDLE ConsoleOutHandle; void *ConOut;
    EFI_HANDLE StandardErrorHandle; void *StdErr;
    void *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
} EFI_SYSTEM_TABLE;

typedef struct {
    uint8_t e_ident[16]; uint16_t e_type, e_machine; uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff; uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} Elf64_Phdr;
typedef struct { uint32_t sh_name, sh_type; uint64_t sh_flags, sh_addr, sh_offset, sh_size; uint32_t sh_link, sh_info; uint64_t sh_addralign, sh_entsize; } Elf64_Shdr;

static void uefi_memcpy(void *dst, const void *src, UINTN n) {
    uint8_t *d = (uint8_t*)dst; const uint8_t *s = (const uint8_t*)src;
    for (UINTN i = 0; i < n; i++) d[i] = s[i];
}
static void uefi_memset(void *dst, uint8_t v, UINTN n) {
    uint8_t *d = (uint8_t*)dst;
    for (UINTN i = 0; i < n; i++) d[i] = v;
}

static uint8_t* read_efi_file(EFI_BOOT_SERVICES *bs, EFI_FILE_PROTOCOL *root, CHAR16 *path, UINTN *out_size) {
    EFI_FILE_PROTOCOL *f = NULL;
    if (root->Open(root, &f, path, 1ULL, 0ULL) != EFI_SUCCESS || !f) return NULL;
    f->SetPosition(f, 0xFFFFFFFFFFFFFFFFULL);
    /* Seek back to start and read into 32MB pool buffer */
    f->SetPosition(f, 0ULL);
    UINTN cap = 32ULL * 1024ULL * 1024ULL;
    void *buf = NULL;
    if (bs->AllocatePool(2, cap, &buf) != EFI_SUCCESS || !buf) { f->Close(f); return NULL; }
    UINTN sz = cap;
    f->Read(f, &sz, buf);
    f->Close(f);
    *out_size = sz;
    return (uint8_t*)buf;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    EFI_GUID gop_guid = { 0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a} };
    EFI_GUID lip_guid = { 0x5B1B31A1, 0x9562, 0x11d2, {0x8E, 0x3F, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B} };
    EFI_GUID sfs_guid = { 0x0964e5b22, 0x6459, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b} };

    /* 1. Discover Native UEFI GOP Framebuffer */
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    uint64_t fb_base = 0xE0000000ULL;
    uint32_t fb_w = 1920, fb_h = 1080, fb_pitch = 1920 * 4;
    if (bs->LocateProtocol(&gop_guid, NULL, (void**)&gop) == EFI_SUCCESS && gop && gop->Mode && gop->Mode->Info) {
        fb_base  = gop->Mode->FrameBufferBase;
        fb_w     = gop->Mode->Info->HorizontalResolution;
        fb_h     = gop->Mode->Info->VerticalResolution;
        fb_pitch = gop->Mode->Info->PixelsPerScanLine * 4U;
    }

    /* 2. Open Boot Volume & Load \boot\securecurtain.elf and \boot\initrd.img */
    EFI_LOADED_IMAGE_PROTOCOL *lip = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = NULL;
    EFI_FILE_PROTOCOL *root = NULL;
    bs->HandleProtocol(ImageHandle, &lip_guid, (void**)&lip);
    bs->HandleProtocol(lip->DeviceHandle, &sfs_guid, (void**)&sfs);
    sfs->OpenVolume(sfs, &root);

    CHAR16 kpath[] = u"\\boot\\SECURE~1.ELF";
    CHAR16 ipath[] = u"\\boot\\initrd.img";
    UINTN ksize = 0, isize = 0;
    uint8_t *kbuf = read_efi_file(bs, root, kpath, &ksize);
    uint8_t *ibuf = read_efi_file(bs, root, ipath, &isize);
    root->Close(root);
    if (!kbuf) while (1) __asm__ volatile ("hlt");

    /* 3. Load ELF64 PT_LOAD Segments into Physical Memory */
    Elf64_Ehdr *eh = (Elf64_Ehdr*)kbuf;
    Elf64_Phdr *ph = (Elf64_Phdr*)(kbuf + eh->e_phoff);
    uint64_t entry_phys = eh->e_entry;
    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type != 1U) continue;
        uint64_t paddr = ph[i].p_paddr;
        if (paddr >= 0xFFFFFFFF80000000ULL) paddr -= 0xFFFFFFFF80000000ULL;
        uefi_memset((void*)(uintptr_t)paddr, 0, (UINTN)ph[i].p_memsz);
        uefi_memcpy((void*)(uintptr_t)paddr, kbuf + ph[i].p_offset, (UINTN)ph[i].p_filesz);
    }
    if (entry_phys >= 0xFFFFFFFF80000000ULL) entry_phys -= 0xFFFFFFFF80000000ULL;

    /* 4. Place initrd at 0x02000000 (32MB) and build Multiboot2 Info Struct at 0x00090000 */
    uint32_t initrd_phys = 0x02000000U;
    if (ibuf && isize > 0) uefi_memcpy((void*)(uintptr_t)initrd_phys, ibuf, isize);

    uint8_t *mb2 = (uint8_t*)0x00090000ULL;
    uefi_memset(mb2, 0, 512);
    uint32_t *hdr = (uint32_t*)mb2;
    hdr[0] = 128; /* total_size */
    /* Tag 8: Framebuffer info */
    uint32_t *t_fb = (uint32_t*)(mb2 + 8);
    t_fb[0] = 8; t_fb[1] = 32;
    *(uint64_t*)(mb2 + 16) = fb_base;
    t_fb[4] = fb_pitch; t_fb[5] = fb_w; t_fb[6] = fb_h;
    mb2[36] = 32; mb2[37] = 1;
    /* Tag 3: Module (initrd) */
    uint32_t *t_mod = (uint32_t*)(mb2 + 40);
    t_mod[0] = 3; t_mod[1] = 24;
    t_mod[2] = initrd_phys; t_mod[3] = initrd_phys + (uint32_t)isize;
    /* Tag 0: End */
    uint32_t *t_end = (uint32_t*)(mb2 + 64);
    t_end[0] = 0; t_end[1] = 8;

    /* 5. Exit UEFI Boot Services */
    UINTN mmap_sz = 0, map_key = 0, desc_sz = 0; uint32_t desc_ver = 0;
    bs->GetMemoryMap(&mmap_sz, NULL, &map_key, &desc_sz, &desc_ver);
    mmap_sz += 4096;
    void *mmap_buf = NULL;
    bs->AllocatePool(2, mmap_sz, &mmap_buf);
    bs->GetMemoryMap(&mmap_sz, mmap_buf, &map_key, &desc_sz, &desc_ver);
    bs->ExitBootServices(ImageHandle, map_key);

    /* 6. Place a 32-bit Protected-Mode Trampoline at 0x00007000 (identity-mapped low RAM)
          so UEFI 64-bit mode transitions cleanly into our exact Multiboot2 _start entry! */
    uint8_t *tramp = (uint8_t*)0x00007000ULL;
    /* GDT at 0x7080: Null (0x00), 32-bit Code (0x08), 32-bit Data (0x10) */
    uint64_t *gdt = (uint64_t*)0x00007080ULL;
    gdt[0] = 0x0000000000000000ULL;
    gdt[1] = 0x00CF9A000000FFFFULL;
    gdt[2] = 0x00CF92000000FFFFULL;
    struct __attribute__((packed)) { uint16_t lim; uint32_t base; } *gdtr = (void*)0x000070A0ULL;
    gdtr->lim = 23; gdtr->base = 0x00007080U;

    /* 32-bit machine code at 0x7020: disable paging (CR0.PG=0, EFER.LME=0), load EAX=0x36d76289, EBX=0x90000, jmp entry_phys */
    uint8_t code32[] = {
        0x66, 0xB8, 0x10, 0x00,             /* mov ax, 0x10 */
        0x8E, 0xD8, 0x8E, 0xC0, 0x8E, 0xE0, 0x8E, 0xE8, 0x8E, 0xD0, /* mov ds/es/fs/gs/ss, ax */
        0xBC, 0x00, 0xF0, 0x07, 0x00,       /* mov esp, 0x7F000 */
        0x0F, 0x20, 0xC0,                   /* mov eax, cr0 */
        0x25, 0xFF, 0xFF, 0xFF, 0x7F,       /* and eax, 0x7FFFFFFF (clear PG) */
        0x0F, 0x22, 0xC0,                   /* mov cr0, eax */
        0xB9, 0x80, 0x00, 0x00, 0xC0,       /* mov ecx, 0xC0000080 (EFER) */
        0x0F, 0x32,                         /* rdmsr */
        0x25, 0xFF, 0xFE, 0xFF, 0xFF,       /* and eax, ~0x100 (clear LME) */
        0x0F, 0x30,                         /* wrmsr */
        0xB8, 0x89, 0x62, 0xD7, 0x36,       /* mov eax, 0x36d76289 */
        0xBB, 0x00, 0x00, 0x09, 0x00,       /* mov ebx, 0x00090000 */
        0xB9, 0, 0, 0, 0,                   /* mov ecx, entry_phys (patched below) */
        0xFF, 0xE1                          /* jmp ecx */
    };
    *(uint32_t*)(code32 + 55) = (uint32_t)entry_phys;
    uefi_memcpy(tramp + 0x20, code32, sizeof(code32));

    /* Far pointer at 0x70B0 -> 0x0008:0x00007020 */
    *(uint32_t*)(tramp + 0xB0) = 0x00007020U;
    *(uint16_t*)(tramp + 0xB4) = 0x0008U;

    __asm__ volatile (
        "cli\n\t"
        "lgdt (%0)\n\t"
        "ljmpl *(%1)\n\t"
        : : "r"(0x000070A0ULL), "r"(0x000070B0ULL) : "memory"
    );
    while (1) __asm__ volatile ("hlt");
    return EFI_SUCCESS;
}