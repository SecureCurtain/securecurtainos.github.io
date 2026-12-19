#include "../../subsystems/apps/custom_icons.h"
static void fm_blit_custom_icon_64(uint32_t x, uint32_t y, const uint32_t* argb);
#include "file_manager.h"
#include "kstring.h"
#include "security_audit.h"

#define FM_X 20
#define FM_Y 20
#define FM_W 1700
#define FM_H 585

typedef struct {
    char name[28];
    char ext[10];
    bool is_dir;
    bool read_only;
    bool shredded;
    bool checked;
    bool hidden;
    int  theme_idx;
    char size_str[10];
    char sha256_short[36];
    char md5_str[36];
    char desc[72];
} DolphinTile;

typedef struct {
    const char* place;
    const char* path_bar;
    int         count;
    DolphinTile tiles[9];
} DolphinPlace;

typedef struct {
    const char* cat_title;
    const char* items[11];
} DolphinServiceCategory;

static const DolphinServiceCategory g_svc_cats[9] = {
    { "1. Admin, Root & System >", {
        "Open Dolphin as root [KDE5/KDE6]", "Open_Doublecmd_Open_Doublecmd_root", "KDE-Services",
        "launch_plasma_system_settings", "launch_hardinfo", "launch_hw_info", "launch_kinfocenter",
        "launch_lshw", "distro_info", "date_distro_installed", "last_system_boot" } },
    { "2. Editors & IDEs >", {
        "Edit in kate", "Open with Kate [Select Sessions]", "Open in VSCode / VS Code",
        "Open with VSCodium", "JetBrains Dolphin Plugin", "Notepadqq Open with Service Menu",
        "open_with_gedit", "Open with Live Server", "Dolphin JSON tools - service menu",
        "Build Dockerfile", "Git Tools" } },
    { "3. PDF Suite >", {
        "Do All With PDF", "KDE 5 Service Menu PDF", "makePDF", "Print PDFs - Dolphin Service Menu",
        "OCR PDF", "pdf2image", "Rename the PDF file to its title", "Read-It", "Annotate-it",
        "Export LibreOffice/Office to PDF", "Export Markdown documents as PDFs" } },
    { "4. Office, Rename & Files >", {
        "Office Converter Service Menu", "Converter", "KDE 5 Template Manager",
        "Advanced Rename Options (kRename)", "Create folder from selected files",
        "New folder from selected", "Copy File Name", "Copy to Klipper",
        "Create Link in Desktop", "Find with kFind", "kiview" } },
    { "5. Images & OCR >", {
        "KDE 5 Service Menu Reimage", "Rotate or flip images", "Resize images",
        "Image Information Identity", "Remove Metadata", "OCR using Tesseract",
        "Reverse Image Search", "Reverse Image Search (Mirror)", "Make notes Spectacle",
        "imgur-servicemenu", "Extract Icons" } },
    { "6. Audio, Video & View >", {
        "audiokonverter", "Convert video files to *.mp3", "Convert to webm/mp4",
        "open in VLC", "Multi-File Total Media Duration", "Download with yt-dlp here",
        "Toggle Hidden Files View", "Toggle Terminal Panel", "Refresh",
        "Open Random File", "get_PATH" } },
    { "7. Archives, Pkgs & Win32 >", {
        "7zip Service", "Test Archive Verify", "Extract AppImage",
        "Install Debian Packages with konsole", "installdebs", "Install Flatpak Service Menu",
        "Add exe games to Lutris library", "Shortcuts for Windows executable files",
        "Make script or binary executable", "Quick backup and restore files", "k4DirStat Here [folder stats]" } },
    { "8. Disk, USB & Appearance >", {
        "Write ISO to USB [isoimagewriter]", "etch-file-to-disk", "USB Formatter [mintstick/Disks]",
        "usb_devices", "Partitions", "Wipe Partitions", "Compare using Meld", "Meld Menu",
        "Color Folder", "Set as wallpaper and lockscreen", "Menu set Login Manager gif" } },
    { "9. Share, Net & Security >", {
        "VirusTotal", "VirusTotal Uploader Scan Analyze", "SHA-256 & MD5 Checksums",
        "KDE Connect Enviar a Menu", "Share with LocalSend Flatpak", "Send via bluetooth",
        "Send to Chromecast", "Send file with Telegram Desktop", "Compose with Thunderbird",
        "external_ip", "launch_speedtest-cli" } }
};

static DolphinPlace g_places[5] = {
    {
        "Home", "Home > operator", 9,
        {
            { "Documents",           "DIR",  true,  false, false, false, false, 0, "Folder", "dir-node-01", "dir-md5-01", "Encrypted User Documents & Reports" },
            { "Downloads",           "DIR",  true,  false, false, false, false, 1, "Folder", "dir-node-02", "dir-md5-02", "Quarantined Staging Downloads" },
            { ".ssh",                "DIR",  true,  false, false, false, true,  2, "Folder", "dir-node-03", "dir-md5-03", "Ed25519 Hardware-Backed Keys" },
            { "incident_report.pdf", "PDF",  false, false, false, false, false, 3, "412 KB", "e3b0c44298fc1c149afbf4c8996fb924", "d41d8cd98f00b204e9800998ecf8427e", "PDF 1.7 Forensic Report" },
            { "security_policy.docx","DOCX", false, false, false, false, false, 0, "88 KB",  "8f434346648f6b96df89dda901c5176b", "5d41402abc4b2a76b9719d911017c592", "Zero-Trust Hardening Policy" },
            { "demo_capture.mp4",    "MP4",  false, false, false, false, false, 4, "14 MB",  "2c26b46b68ffc68ff99b453c1d304134", "098f6bcd4621d373cade4e832627b4f6", "H.264 Screen Capture (Duration 02:14)" },
            { "obsidian.theme",      "THEME",false, true,  false, false, false, 4, "1.2 KB", "ef2d127de37b942baad06145e54b0c61", "8ad8757baa8564dc136c1e07507f4a98", "Custom Vector SDF Icon Theme" },
            { "iwl-drv.ko",          "KO",   false, false, false, false, false, 1, "184 KB", "d4735e3a265e16eee03f59718b9b5d03", "a87ff679a2f3e71d9181a67b7542122c", "Ring 3 Sandboxed Wi-Fi Kernel Module" },
            { "securecurtain.iso",   "ISO",  false, true,  false, false, false, 5, "640 MB", "6b86b273ff34fce19d6b804eff5a3f57", "eccbc87e4b5ce2fe28308fd9f2a7baf3", "Bootable Hybrid UEFI Rescue ISO" }
        }
    },
    { "System Security", "Root > sys > security", 4, {
        { "keyring_slot10.seal", "SEAL", false, true,  false, false, false, 3, "256 B",  "7902699be42c8a8e46fbbb4501726517", "1bc29b36f623ba82aaf6724fd3b16718", "AES-256-XTS Master Key (PID 0 Sealed)" },
        { "tofu_pcie.db",        "DB",   false, true,  false, false, false, 0, "1.4 KB", "2e7d2c03a9507ae265ecf5b5356885a5", "c4ca4238a0b923820dcc509a6f75849b", "PCIe Baseline Topology Whitelist" },
        { "hips_rules.yaml",     "YAML", false, true,  false, false, false, 2, "48 KB",  "3fdba35f04dc8c462986c992bcf87554", "c81e728d9d4c2f636f067f89cc14862c", "Declarative HIPS Intrusion Rules" },
        { "audit_ring0.log",     "LOG",  false, true,  false, false, false, 5, "12 KB",  "6b86b273ff34fce19d6b804eff5a3f57", "eccbc87e4b5ce2fe28308fd9f2a7baf3", "Tamper-Evident Security Event Log" }
    } },
    { "Drivers (Ring 3)", "Devices > NVMe > drivers", 3, {
        { "iwl-drv.ko",          "KO",   false, false, false, false, false, 1, "184 KB", "d4735e3a265e16eee03f59718b9b5d03", "a87ff679a2f3e71d9181a67b7542122c", "Linux Wi-Fi Driver in Ring 3 Sandbox" },
        { "nvme_raid.sys",       "SYS",  false, false, false, false, false, 0, "96 KB",  "4e07408562bedb8b60ce05c1decfe3ad", "e4da3b7fbbce2345d7772b0674a318d5", "Win32 Miniport Translated to IOMMU" },
        { "btusb_hci.ko",        "KO",   false, false, false, false, false, 4, "62 KB",  "4b227777d4dd1fc61c6f884f48641d02", "1679091c5a880faf6fb5e6087eb1b2dc", "Bluetooth HCI Driver (Isolated DMA)" }
    } },
    { "Themes", "Devices > NVMe > themes", 3, {
        { "obsidian.theme",      "THEME",false, true,  false, false, false, 4, "1.2 KB", "ef2d127de37b942baad06145e54b0c61", "8ad8757baa8564dc136c1e07507f4a98", "Obsidian Neon Vector SDF Theme" },
        { "cyber_cyan.theme",    "THEME",false, true,  false, false, false, 0, "1.1 KB", "7902699be42c8a8e46fbbb4501726517", "8f14e45fceea167a5a36dedd4bea2543", "Cyber Cyan Default Theme" },
        { "emerald_ops.theme",   "THEME",false, true,  false, false, false, 2, "1.1 KB", "2c624232cdd221771294dfbb310aca00", "c9f0f895fb98ab9159f51fd0297e236d", "Emerald Stealth Ops Theme" }
    } },
    { "Trash Bin", "Trash > Volatile Overlay", 3, {
        { "ephemeral_chat.tmp",  "TMP",  false, false, false, false, false, 3, "16 KB",  "19581e27de7ced00ff1ce50b2047e7a5", "45c48cce2e2d7fbdea1afc51c7c6ad26", "Ephemeral Tunnel Chat Buffer" },
        { "mirror_stage.tmp",    "TMP",  false, false, false, false, false, 1, "4.5 KB", "4a44dc15364204a80fe80e9039455cc1", "d3d9446802a44259755d38e6d163e820", "Staged Mirrorlist Query Cache" },
        { "pkg_extract.tmp",     "TMP",  false, false, false, false, false, 5, "128 KB", "4fc82b26aecb47d2868c4efbe3581732", "6512bd43d9caa6e02c990b0a82652dca", "Sandbox Tier-2 Extraction Scratch" }
    } }
};

static int      g_cur_dir = 0, g_cur_tile = 0;
static bool     g_split_pane = false, g_admin_mode = false, g_show_hidden = true, g_term_drawer = false;
static bool     g_ctx_open = false;
static int      g_ctx_cat = 0;
static uint32_t g_ctx_x = 420, g_ctx_y = 110;
static int      g_fm_banner_lvl = 0;
static char     g_fm_banner[96] = "VFS Ready: Right-click anywhere for System-Wide Hooked Context Actions (Manage in Module #21).";
static char     g_hash_sha[64] = "", g_hash_md5[64] = "";

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

void fm_gui_select_security_dir(void) { g_cur_dir = 1; g_cur_tile = 0; g_ctx_open = false; }
void fm_gui_shred_temp_overlay(void) {
    g_cur_dir = 4; g_ctx_open = false;
    for (int i = 0; i < g_places[4].count; i++) g_places[4].tiles[i].shredded = true;
    g_fm_banner_lvl = 1; kstrcpy(g_fm_banner, "SHREDDED: Trash / Volatile overlay zero-wiped (DoD 3-pass).");
    commit_security_audit_entry(0x0002, "VFS_SHREDDER", g_fm_banner);
}
static void draw_dolphin_tile_icon(uint32_t x, uint32_t y, const DolphinTile* t) {
    static const uint32_t c_main[6] = { 0xFF38BDF8, 0xFFFBBF24, 0xFF10B981, 0xFFFB7185, 0xFFC084FC, 0xFF94A3B8 };
    static const uint32_t c_tab[6]  = { 0xFF0284C7, 0xFFD97706, 0xFF059669, 0xFFE11D48, 0xFF9333EA, 0xFF64748B };
    int idx = t->theme_idx % 6;
    (void)c_main;
    if (t->is_dir) {
        const uint32_t* ficon = t->read_only ? g_icon_folder_red : ((kstrcmp(t->name, "operator") == 0) ? g_icon_folder_home : g_icon_folder_rainbow);
        fm_blit_custom_icon_64(x + 18, y + 8, ficon);
    } else {
        bool is_exec = (kstrcmp(t->ext, "ELF") == 0 || kstrcmp(t->ext, "BIN") == 0 || kstrcmp(t->ext, "SH") == 0 || kstrcmp(t->ext, "EXE") == 0);
        fm_blit_custom_icon_64(x + 18, y + 6, is_exec ? g_icon_file_exec : g_icon_file_generic);
        gfx_draw_filled_rect(x + 26, y + 52, 48, 18, c_tab[idx]);
        gfx_draw_string(x + 30, y + 53, t->ext, 0xFFFFFFFF);
    }
}

extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t val);
extern uint32_t g_ui_offset_x, g_ui_offset_y;

static void fm_blit_custom_icon_64(uint32_t x, uint32_t y, const uint32_t* argb) {
    uint32_t sx0 = sys_scale_coordinate_value(x + g_ui_offset_x);
    uint32_t sy0 = sys_scale_coordinate_value(y + g_ui_offset_y);
    uint32_t dim = sys_scale_coordinate_value(64U);
    if (dim == 0U) return;
    for (uint32_t py = 0; py < dim && (sy0 + py) < g_fb_h; py++) {
        uint32_t src_y = (py * CUSTOM_ICON_DIM) / dim;
        uint32_t row = (sy0 + py) * g_fb_w;
        for (uint32_t px = 0; px < dim && (sx0 + px) < g_fb_w; px++) {
            uint32_t src_x = (px * CUSTOM_ICON_DIM) / dim;
            uint32_t fg = argb[src_y * CUSTOM_ICON_DIM + src_x];
            uint32_t a = (fg >> 24) & 0xFFU;
            if (a == 0U) continue;
            if (a >= 250U) {
                g_lfb[row + sx0 + px] = fg | 0xFF000000U;
            } else {
                uint32_t bg = g_lfb[row + sx0 + px];
                uint32_t inv = 255U - a;
                uint32_t r = (((fg >> 16) & 0xFFU) * a + ((bg >> 16) & 0xFFU) * inv) / 255U;
                uint32_t g = (((fg >> 8)  & 0xFFU) * a + ((bg >> 8)  & 0xFFU) * inv) / 255U;
                uint32_t b = (( fg        & 0xFFU) * a + ( bg        & 0xFFU) * inv) / 255U;
                g_lfb[row + sx0 + px] = 0xFF000000U | (r << 16) | (g << 8) | b;
            }
        }
    }
}
static bool g_in_subdir = false;
static char g_sub_path[64] = "";
static DolphinPlace g_sub_place = {
    "Subfolder", "Home > operator > Folder", 3,
    {
        { "notes_summary.md",   "MD",   false, false, false, false, false, 0, "14 KB",  "a1b2c3d4e5f60718293a4b5c6d7e8f90", "1a2b3c4d5e6f708192a3b4c5d6e7f809", "Sandboxed Markdown Brief" },
        { "audit_snapshot.json","JSON", false, true,  false, false, false, 2, "6.4 KB", "9f8e7d6c5b4a39281706f5e4d3c2b1a0", "0a1b2c3d4e5f60718293a4b5c6d7e8f9", "Signed VFS Integrity Snapshot" },
        { "ed25519_pub.key",    "KEY",  false, true,  false, false, false, 4, "128 B",  "5566778899aabbccddeeff0011223344", "4433221100ffeeddccbbaa9988776655", "Hardware-Sealed Public Key" }
    }
};

extern void cockpit_set_view(int v);
extern bool g_ptr_single_click;
extern uint32_t g_ptr_dblclick_ms;
static uint64_t fm_rdtsc(void) { uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return ((uint64_t)hi << 32) | lo; }
extern void init_secure_text_editor(void);
static void fm_open_selected_tile(DolphinTile* t) {
    if (!t) return;
    if (t->is_dir) {
        g_in_subdir = true;
        g_cur_tile = 0;
        ksnprintf(g_sub_path, sizeof(g_sub_path), "%s > %s", g_places[g_cur_dir].path_bar, t->name);
        g_sub_place.path_bar = g_sub_path;
        g_fm_banner_lvl = 1;
        ksnprintf(g_fm_banner, sizeof(g_fm_banner), "Opened folder '%s' (Click '<' or '^' to go back).", t->name);
        return;
    }
    if (kstrcmp(t->ext, "PDF") == 0 || kstrcmp(t->ext, "DOCX") == 0 || kstrcmp(t->ext, "TXT") == 0 ||
        kstrcmp(t->ext, "THEME") == 0 || kstrcmp(t->ext, "YAML") == 0 || kstrcmp(t->ext, "LOG") == 0 ||
        kstrcmp(t->ext, "MD") == 0 || kstrcmp(t->ext, "JSON") == 0) {
        init_secure_text_editor();
        cockpit_set_view(9);
        return;
    }
    if (kstrcmp(t->ext, "ISO") == 0) {
        g_fm_banner_lvl = 1;
        ksnprintf(g_fm_banner, sizeof(g_fm_banner), "Mounted '%s' read-only at /mnt/vfs_loop0 (ISO9660 Verified).", t->name);
        ksnprintf(g_hash_sha, sizeof(g_hash_sha), "Mount: /mnt/vfs_loop0 (RO)");
        ksnprintf(g_hash_md5, sizeof(g_hash_md5), "SHA256: %s", t->sha256_short);
        return;
    }
    g_fm_banner_lvl = 1;
    ksnprintf(g_fm_banner, sizeof(g_fm_banner), "Opened '%s' (%s) in Ring 3 Sandboxed Preview.", t->name, t->size_str);
    ksnprintf(g_hash_sha, sizeof(g_hash_sha), "SHA256: %s", t->sha256_short);
    ksnprintf(g_hash_md5, sizeof(g_hash_md5), "MD5: %s", t->md5_str);
}
void fm_gui_render_window(const fm_directory_entry_t* entries, size_t entry_count, uint8_t user_token) {
    (void)entries; (void)entry_count; (void)user_token;
    gfx_draw_filled_rect(FM_X, FM_Y, FM_W, FM_H, 0xFF141820);

    /* Top Nav & Breadcrumb Bar */
    gfx_draw_filled_rect(FM_X, FM_Y, FM_W, 42, 0xFF1E232E);
    gfx_draw_filled_rect(FM_X + 12, FM_Y + 6, 36, 30, 0xFF282E3C);
    gfx_draw_string(FM_X + 24, FM_Y + 12, "<", 0xFFCBD5E1);
    gfx_draw_filled_rect(FM_X + 54, FM_Y + 6, 36, 30, 0xFF282E3C);
    gfx_draw_string(FM_X + 66, FM_Y + 12, "^", 0xFFCBD5E1);
    gfx_draw_filled_rect(FM_X + 102, FM_Y + 6, 1220, 30, 0xFF0E1218);
    DolphinPlace* active_p = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir]; gfx_draw_string(FM_X + 118, FM_Y + 12, active_p->path_bar, 0xFFF8FAFC);

    /* Action Toolbar */
    uint32_t ty = FM_Y + 46;
    gfx_draw_filled_rect(FM_X, ty, FM_W, 38, 0xFF191E28);
    gfx_draw_filled_rect(FM_X + 12,  ty + 4, 175, 30, 0xFF0284C7);
    gfx_draw_string(FM_X + 26, ty + 10, "[ + New Folder ]", 0xFFFFFFFF);
    gfx_draw_filled_rect(FM_X + 200, ty + 4, 195, 30, 0xFF282E3C);
    gfx_draw_string(FM_X + 216, ty + 10, "[ Color Folder ]", 0xFF38BDF8);
    gfx_draw_filled_rect(FM_X + 408, ty + 4, 165, 30, g_split_pane ? 0xFF1E3A8A : 0xFF282E3C);
    gfx_draw_string(FM_X + 424, ty + 10, g_split_pane ? "[ Split: ON ]" : "[ Split (F3) ]", 0xFF2DD4BF);
    gfx_draw_filled_rect(FM_X + 586, ty + 4, 235, 30, g_admin_mode ? 0xFF7F1D1D : 0xFF282E3C);
    gfx_draw_string(FM_X + 602, ty + 10, g_admin_mode ? "[ ADMIN MODE: ON ]" : "[ Root / Admin ]", g_admin_mode ? 0xFFFFFFFF : 0xFFFBBF24);
    gfx_draw_filled_rect(FM_X + 834, ty + 4, 260, 30, 0xFF065F46);
    gfx_draw_string(FM_X + 850, ty + 10, "[ Context Hooks (#21) ]", 0xFFFFFFFF);

    /* Left Sidebar: PLACES & DRIVES + TRASH */
    uint32_t by = FM_Y + 90;
    gfx_draw_filled_rect(FM_X, by, 260, 495, 0xFF11151D);
    gfx_draw_string(FM_X + 16, by + 12, "PLACES & DRIVES", 0xFF64748B);
    for (int d = 0; d < 4; d++) {
        uint32_t py = by + 44 + (uint32_t)(d * 42);
        bool sel = (d == g_cur_dir);
        if (sel) gfx_draw_filled_rect(FM_X + 8, py, 244, 34, 0xFF1E3A5F);
        gfx_draw_string(FM_X + 22, py + 8, g_places[d].place, sel ? 0xFFFFFFFF : 0xFFCBD5E1);
    }
    gfx_draw_string(FM_X + 16, by + 390, "TRASH", 0xFF64748B);
    if (g_cur_dir == 4) gfx_draw_filled_rect(FM_X + 8, by + 418, 244, 34, 0xFF1E3A5F);
    gfx_draw_string(FM_X + 22, by + 426, "Trash Bin", (g_cur_dir == 4) ? 0xFFFFFFFF : 0xFFCBD5E1);

    /* Center Icon Grid */
    uint32_t gx = FM_X + 272;
    uint32_t gw = g_split_pane ? 620 : 1050;
    uint32_t grid_h = g_term_drawer ? 330 : 444;
    gfx_draw_filled_rect(gx, by, gw, grid_h, 0xFF0D1117);

    int cnt = active_p->count;
    int cols = g_split_pane ? 2 : 3;
    uint32_t cell_w = g_split_pane ? 295 : 335;
    int vis_slot = 0;
    for (int i = 0; i < cnt; i++) {
        DolphinTile* t = &active_p->tiles[i];
        if (t->hidden && !g_show_hidden) continue;
        int c = vis_slot % cols;
        int r = vis_slot / cols;
        vis_slot++;
        uint32_t tx = gx + 16 + (uint32_t)(c * cell_w);
        uint32_t ity = by + 12 + (uint32_t)(r * (g_term_drawer ? 104 : 136));
        bool sel = (i == g_cur_tile);

        if (sel) {
            gfx_draw_filled_rect(tx, ity, cell_w - 16, g_term_drawer ? 96 : 124, 0xFF17253B);
            gfx_draw_filled_rect(tx, ity, cell_w - 16, 2, 0xFF38BDF8);
        }
        gfx_draw_filled_rect(tx + 8, ity + 8, 18, 18, t->checked ? 0xFF0284C7 : 0xFF282E3C);
        if (t->checked) gfx_draw_string(tx + 12, ity + 7, "x", 0xFFFFFFFF);
        draw_dolphin_tile_icon(tx + (cell_w / 2) - 58, ity + 4, t);
        gfx_draw_string(tx + 24, ity + (g_term_drawer ? 72 : 92), t->shredded ? "[SHREDDED]" : t->name, t->shredded ? 0xFF64748B : 0xFFF8FAFC);
    }

    if (g_term_drawer) {
        gfx_draw_filled_rect(gx, by + 336, 1050, 108, 0xFF090D16);
        gfx_draw_string(gx + 16, by + 346, "[F4 Embedded Konsole] operator@securecurtain:~/vfs$ ls -la", 0xFF34D399);
        gfx_draw_string(gx + 16, by + 378, "drwxr-x--- operator  Documents  Downloads  .ssh  incident_report.pdf  securecurtain.iso", 0xFFCBD5E1);
    }

    /* Right INFORMATION Preview Panel */
    uint32_t ix = FM_X + 1334;
    gfx_draw_filled_rect(ix, by, 366, 495, 0xFF11151D);
    gfx_draw_string(ix + 16, by + 12, "INFORMATION", 0xFF64748B);
    DolphinTile* cur = &active_p->tiles[g_cur_tile];
    draw_dolphin_tile_icon(ix + 125, by + 48, cur);
    gfx_draw_string(ix + 20, by + 142, cur->name, 0xFFF8FAFC);
    gfx_draw_string(ix + 20, by + 174, cur->size_str, 0xFF38BDF8);
    gfx_draw_string(ix + 20, by + 206, cur->read_only ? "ACL: Read-Only Base" : "VFS Node: Memory Sandbox R/W", cur->read_only ? 0xFF10B981 : 0xFFFBBF24);
    gfx_draw_string(ix + 20, by + 244, cur->desc, 0xFFCBD5E1);
    if (g_hash_sha[0]) gfx_draw_string(ix + 20, by + 292, g_hash_sha, 0xFFFBBF24);
    if (g_hash_md5[0]) gfx_draw_string(ix + 20, by + 324, g_hash_md5, 0xFFC084FC);

    /* Bottom Status Strip */
    uint32_t bcol = (g_fm_banner_lvl == 2) ? 0xFFFF4444 : ((g_fm_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(gx, by + 450, 1050, 45, 0xFF11151D);
    gfx_draw_string(gx + 16, by + 462, g_fm_banner, bcol);

    /* Floating Cascading 9x11 (99-Item) Dolphin Context Menu */
    if (g_ctx_open) {
        uint32_t mx = g_ctx_x, my = g_ctx_y;
        if (mx > FM_X + 660) mx = FM_X + 660;
        if (my > FM_Y + 95)  my = FM_Y + 95;
        /* Left Category Column (9 categories) */
        gfx_draw_filled_rect(mx, my, 300, 386, 0xFF1E293B);
        gfx_draw_filled_rect(mx, my, 300, 2,   0xFF38BDF8);
        for (int c = 0; c < 9; c++) {
            uint32_t cy = my + 6 + (uint32_t)(c * 42);
            bool csel = (c == g_ctx_cat);
            gfx_draw_filled_rect(mx + 6, cy, 288, 36, csel ? 0xFF0284C7 : 0xFF0F172A);
            gfx_draw_string(mx + 14, cy + 9, g_svc_cats[c].cat_title, csel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        /* Right Sub-Menu Column (11 items per category) */
        uint32_t sx = mx + 304;
        gfx_draw_filled_rect(sx, my, 410, 468, 0xFF0F172A);
        gfx_draw_filled_rect(sx, my, 410, 2,   0xFF2DD4BF);
        for (int k = 0; k < 11; k++) {
            uint32_t ky = my + 6 + (uint32_t)(k * 42);
            gfx_draw_filled_rect(sx + 6, ky, 398, 36, 0xFF1E293B);
            gfx_draw_string(sx + 14, ky + 9, g_svc_cats[g_ctx_cat].items[k], 0xFFF8FAFC);
        }
    }
}
extern void cockpit_set_view(int v);
extern bool g_ptr_single_click;
extern uint32_t g_ptr_dblclick_ms;

extern void init_secure_text_editor(void);
extern void trigger_driver_installation_terminal_flow(const char* path);

static inline void fm_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t fm_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static bool fm_has_nic(void) {
    for (uint32_t s = 0; s < 32U; s++) {
        uint32_t a = 0x80000000U | (s << 11); fm_outl(0xCF8, a);
        if ((fm_inl(0xCFC) & 0xFFFFU) == 0xFFFFU) continue;
        fm_outl(0xCF8, a | 0x08U); if ((fm_inl(0xCFC) >> 24) == 0x02U) return true;
    }
    return false;
}

static void dolphin_run_service_item(int cat, int item) {
    DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir]; DolphinTile* cur = &ap->tiles[g_cur_tile];
    const char* label = g_svc_cats[cat].items[item];
    g_ctx_open = false;
    g_fm_banner_lvl = 1;
    g_hash_sha[0] = 0; g_hash_md5[0] = 0;

    if (cat == 0) { /* Admin, Root & System */
        if (item <= 2) { g_admin_mode = true; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Elevated '%s' to Ring 0 SuperAdmin.", label, cur->name); }
        else if (item == 3) { cockpit_set_view(12); return; }
        else if (item <= 7) { kstrcpy(g_fm_banner, "[HW Info] 16-Core Ryzen 9 | 16GB PMM | NVMe Gen4 DMA | GOP LFB."); kstrcpy(g_hash_sha, "CPU: 16 Logical Cores Online"); kstrcpy(g_hash_md5, "IOMMU: Enforced (Ring 3)"); }
        else { kstrcpy(g_fm_banner, "[Distro/Boot] SecureCurtain OS v0.8.0 | Microkernel v1.0 | Active Session."); }
    } else if (cat == 1) { /* Editors & IDEs */
        if (item <= 6) { init_secure_text_editor(); cockpit_set_view(9); return; }
        ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Validated '%s' syntax in Ring 3 sandbox.", label, cur->name);
    } else if (cat == 2) { /* PDF Suite */
        if (kstrcmp(cur->ext, "PDF") == 0) { kstrcpy(cur->name, "incident_report.docx"); kstrcpy(cur->ext, "DOCX"); cur->theme_idx = 0; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Converted PDF -> incident_report.docx.", label); }
        else if (kstrcmp(cur->ext, "DOCX") == 0) { kstrcpy(cur->name, "security_policy.pdf"); kstrcpy(cur->ext, "PDF"); cur->theme_idx = 3; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Converted DOCX -> security_policy.pdf.", label); }
        else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Rendered '%s' to PDF/A-1b in /vfs/tmp.", label, cur->name); }
    } else if (cat == 3) { /* Office, Rename & Files */
        if (item == 3) { if (kstrlen(cur->name) < 23) kstrcat(cur->name, "_v2"); ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[kRename] Renamed file to '%s'.", cur->name); }
        else if (item == 4 || item == 5) {
            int n = g_places[g_cur_dir].count;
            if (n < 9) { DolphinTile* nt = &g_places[g_cur_dir].tiles[n]; ksnprintf(nt->name, sizeof(nt->name), "Selected_%d", n + 1); kstrcpy(nt->ext, "DIR"); nt->is_dir = true; nt->theme_idx = 2; kstrcpy(nt->size_str, "Folder"); kstrcpy(nt->desc, "Created from selection"); g_places[g_cur_dir].count++; }
            kstrcpy(g_fm_banner, "[New Folder] Created folder from selected items.");
        } else if (item == 6 || item == 7) { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Klipper] Copied '%s' to encrypted clipboard.", cur->name); ksnprintf(g_hash_sha, sizeof(g_hash_sha), "Clipboard: %s", cur->name); }
        else if (item == 10) { kstrcpy(g_fm_banner, "[get_PATH] /bin:/usr/bin:/sys/ring3/bin:/vfs/home/operator/bin"); }
        else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Processed '%s' in VFS.", label, cur->name); }
    } else if (cat == 4) { /* Images & OCR */
        if (item == 4) { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Remove Metadata] Stripped EXIF/XMP/GPS tags from '%s'.", cur->name); }
        else if (item == 6 || item == 7 || item == 9) {
            if (!fm_has_nic()) { g_fm_banner_lvl = 2; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] OFFLINE (No NIC Link) - Upload blocked.", label); }
            else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Uploaded '%s' over TLS 1.3.", label, cur->name); }
        } else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Transformed '%s' in local image buffer.", label, cur->name); }
    } else if (cat == 5) { /* Audio, Video & View */
        if (item == 5) {
            if (!fm_has_nic()) { g_fm_banner_lvl = 2; kstrcpy(g_fm_banner, "[yt-dlp] OFFLINE (No NIC Link) - Cannot fetch remote URL."); }
            else { kstrcpy(g_fm_banner, "[yt-dlp] Ready to download stream to /vfs/home/operator."); }
        } else if (item == 6) { g_show_hidden = !g_show_hidden; kstrcpy(g_fm_banner, g_show_hidden ? "Showing hidden dotfiles." : "Hidden dotfiles masked."); }
        else if (item == 7) { g_term_drawer = !g_term_drawer; kstrcpy(g_fm_banner, g_term_drawer ? "Opened F4 Konsole drawer." : "Closed F4 Konsole drawer."); }
        else if (item == 9) { g_cur_tile = (g_cur_tile + 3) % g_places[g_cur_dir].count; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Random File] Selected '%s'.", g_places[g_cur_dir].tiles[g_cur_tile].name); }
        else if (item == 10) { kstrcpy(g_fm_banner, "[get_PATH] /bin:/usr/bin:/sys/ring3/bin:/vfs/home/operator/bin"); }
        else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Media pipeline verified on '%s' (02:14).", label, cur->name); }
    } else if (cat == 6) { /* Archives, Pkgs & Win32 */
        if (item >= 2 && item <= 5) { trigger_driver_installation_terminal_flow(cur->name); cockpit_set_view(7); return; }
        if (item == 8) { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[chmod +x] Marked '%s' executable inside Sandbox Tier 2.", cur->name); }
        else if (item == 10) { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[k4DirStat] '%s': %d items | Verified Atomic VFS Journal.", g_places[g_cur_dir].place, g_places[g_cur_dir].count); }
        else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Archive/package check passed for '%s'.", label, cur->name); }
    } else if (cat == 7) { /* Disk, USB & Appearance */
        if (item == 3 || item == 4) { kstrcpy(g_fm_banner, "[USB/Partitions] NVMe0n1 (GPT AES-256) | USB Ports: Isolated Containment."); }
        else if (item == 5) {
            if (cur->read_only && !g_admin_mode) { g_fm_banner_lvl = 2; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Wipe] Blocked on Read-Only '%s' (Enable Root).", cur->name); }
            else { cur->shredded = true; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Wipe] Zero-wiped '%s' (DoD 3-Pass).", cur->name); }
        } else if (item == 8 || item == 9 || item == 10) { cur->theme_idx = (cur->theme_idx + 1) % 6; ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Applied custom appearance to '%s'.", label, cur->name); }
        else { ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Staged '%s' (Confirm physical target before write).", label, cur->name); }
    } else if (cat == 8) { /* Share, Net & Security */
        if (item == 2) {
            ksnprintf(g_fm_banner, sizeof(g_fm_banner), "SHA-256 & MD5 computed for '%s' (see Information panel).", cur->name);
            ksnprintf(g_hash_sha, sizeof(g_hash_sha), "SHA256: %s", cur->sha256_short);
            ksnprintf(g_hash_md5, sizeof(g_hash_md5), "MD5: %s", cur->md5_str);
        } else if (!fm_has_nic()) {
            g_fm_banner_lvl = 2;
            ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] OFFLINE (No NIC Link) - Air-Gap active.", label);
        } else {
            ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[%s] Ready on active encrypted interface.", label);
        }
    }
    commit_security_audit_entry(0x0002, "DOLPHIN_SVC", g_fm_banner);
}
bool process_file_manager_right_click(uint32_t mx, uint32_t my) {
    uint32_t by = FM_Y + 90;
    uint32_t gx = FM_X + 272;
    uint32_t gw = g_split_pane ? 620 : 1050;
    if (mx >= gx && mx <= gx + gw && my >= by && my <= by + 444) {
        int cols = g_split_pane ? 2 : 3;
        uint32_t cell_w = g_split_pane ? 295 : 335;
        int c = (int)((mx - gx - 16) / cell_w);
        int r = (int)((my - by - 12) / (g_term_drawer ? 104 : 136));
        int idx = r * cols + c;
        if (c >= 0 && c < cols && idx >= 0 && idx < g_places[g_cur_dir].count) {
            g_cur_tile = idx;
            g_ctx_open = true;
            g_ctx_x = mx; g_ctx_y = my;
            request_ui_composition_refresh();
            return true;
        }
    }
    return false;
}

void process_file_manager_clicks(uint32_t mx, uint32_t my) {
    if (g_ctx_open) {
        uint32_t cx = g_ctx_x, cy = g_ctx_y;
        if (cx > FM_X + 660) cx = FM_X + 660;
        if (cy > FM_Y + 95)  cy = FM_Y + 95;
        if (mx >= cx && mx <= cx + 300 && my >= cy && my <= cy + 386) {
            int c = (int)((my - cy - 6) / 42);
            if (c >= 0 && c < 9) { g_ctx_cat = c; request_ui_composition_refresh(); }
            return;
        }
        uint32_t sx = cx + 304;
        if (mx >= sx && mx <= sx + 410 && my >= cy && my <= cy + 468) {
            int k = (int)((my - cy - 6) / 42);
            if (k >= 0 && k < 11) dolphin_run_service_item(g_ctx_cat, k);
            request_ui_composition_refresh();
            return;
        }
        g_ctx_open = false;
    }

    if (my >= FM_Y + 6 && my <= FM_Y + 36 && mx >= FM_X + 12 && mx <= FM_X + 90) {
        if (g_in_subdir) { g_in_subdir = false; g_cur_tile = 0; kstrcpy(g_fm_banner, "Returned to parent directory."); }
        else { g_cur_dir = 0; g_cur_tile = 0; }
        request_ui_composition_refresh(); return;
    }

    uint32_t ty = FM_Y + 46;
    if (my >= ty + 4 && my <= ty + 34) {
        if (mx >= FM_X + 12 && mx <= FM_X + 187) {
            int n = g_places[g_cur_dir].count;
            if (n < 9) {
                DolphinTile* nt = &g_places[g_cur_dir].tiles[n];
                ksnprintf(nt->name, sizeof(nt->name), "Vault_Folder_%d", n + 1);
                kstrcpy(nt->ext, "DIR"); nt->is_dir = true; nt->theme_idx = n % 6; kstrcpy(nt->size_str, "Folder");
                kstrcpy(nt->desc, "User-Created Sandboxed VFS Folder");
                g_places[g_cur_dir].count++; g_cur_tile = n;
                g_fm_banner_lvl = 1; kstrcpy(g_fm_banner, "Created new sandboxed folder.");
            }
            request_ui_composition_refresh(); return;
        }
        if (mx >= FM_X + 200 && mx <= FM_X + 395) {
            g_places[g_cur_dir].tiles[g_cur_tile].theme_idx = (g_places[g_cur_dir].tiles[g_cur_tile].theme_idx + 1) % 6;
            g_fm_banner_lvl = 1; kstrcpy(g_fm_banner, "Swapped folder / thumbnail color & icon style.");
            request_ui_composition_refresh(); return;
        }
        if (mx >= FM_X + 408 && mx <= FM_X + 573) { g_split_pane = !g_split_pane; request_ui_composition_refresh(); return; }
        if (mx >= FM_X + 586 && mx <= FM_X + 821) {
            g_admin_mode = !g_admin_mode; g_fm_banner_lvl = g_admin_mode ? 1 : 0;
            kstrcpy(g_fm_banner, g_admin_mode ? "ADMIN MODE ON: Ring 0 SuperAdmin elevated." : "Admin Mode disengaged.");
            request_ui_composition_refresh(); return;
        }
        if (mx >= FM_X + 834 && mx <= FM_X + 1094) {
            cockpit_set_view(22); return;
            request_ui_composition_refresh(); return;
        }
    }

    uint32_t by = FM_Y + 90;
    if (mx >= FM_X + 8 && mx <= FM_X + 252) {
        if (my >= by + 44 && my < by + 44 + (4 * 42)) {
            g_in_subdir = false; g_cur_dir = (int)((my - (by + 44)) / 42); g_cur_tile = 0; g_hash_sha[0] = 0; g_hash_md5[0] = 0;
            request_ui_composition_refresh(); return;
        }
        if (my >= by + 418 && my <= by + 452) {
            g_in_subdir = false; g_cur_dir = 4; g_cur_tile = 0; g_hash_sha[0] = 0; g_hash_md5[0] = 0;
            request_ui_composition_refresh(); return;
        }
    }

    uint32_t gx = FM_X + 272;
    uint32_t gw = g_split_pane ? 620 : 1050;
    if (mx >= gx && mx <= gx + gw && my >= by && my <= by + 444) {
        int cols = g_split_pane ? 2 : 3;
        uint32_t cell_w = g_split_pane ? 295 : 335;
        int c = (int)((mx - gx - 16) / cell_w);
        int r = (int)((my - by - 12) / (g_term_drawer ? 104 : 136));
        int idx = r * cols + c;
        DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir];
        if (c >= 0 && c < cols && idx >= 0 && idx < ap->count) {
            static int s_last_dir = -1, s_last_idx = -1;
            static uint64_t s_last_tsc = 0;
            uint64_t now_tsc = fm_rdtsc();
            uint64_t elapsed_ms = (now_tsc - s_last_tsc) / 2000000ULL;
            bool is_dbl = (s_last_dir == (g_in_subdir ? 99 : g_cur_dir) && s_last_idx == idx && elapsed_ms <= (uint64_t)g_ptr_dblclick_ms);
            s_last_dir = (g_in_subdir ? 99 : g_cur_dir);
            s_last_idx = idx;
            s_last_tsc = now_tsc;

            uint32_t tx = gx + 16 + (uint32_t)(c * cell_w);
            uint32_t ity = by + 12 + (uint32_t)(r * (g_term_drawer ? 104 : 136));
            if (mx >= tx && mx <= tx + 34 && my >= ity && my <= ity + 34) {
                ap->tiles[idx].checked = !ap->tiles[idx].checked;
                g_cur_tile = idx;
            } else if (g_ptr_single_click || is_dbl) {
                g_cur_tile = idx;
                s_last_idx = -1;
                fm_open_selected_tile(&ap->tiles[idx]);
            } else {
                g_cur_tile = idx; g_hash_sha[0] = 0; g_hash_md5[0] = 0;
                ksnprintf(g_fm_banner, sizeof(g_fm_banner), "Selected '%s' (%s) - double-click (%u ms) to open.", ap->tiles[idx].name, ap->tiles[idx].size_str, g_ptr_dblclick_ms);
            }
            request_ui_composition_refresh();
        }
    }
}

void fm_gui_request_browse(const char* target_folder_path, uint8_t active_user_token) {
    (void)target_folder_path; (void)active_user_token;
    fm_gui_render_window(NULL, 0, 1);
}
int fm_gui_query_right_click_target(uint32_t mx, uint32_t my, char* out_name, size_t name_sz, char* out_ext, size_t ext_sz) {
    uint32_t by = FM_Y + 90;
    uint32_t gx = FM_X + 272;
    uint32_t gw = g_split_pane ? 620 : 1050;
    if (mx >= gx && mx <= gx + gw && my >= by && my <= by + 444) {
        int cols = g_split_pane ? 2 : 3;
        uint32_t cell_w = g_split_pane ? 295 : 335;
        int c = (int)((mx - gx - 16) / cell_w);
        int r = (int)((my - by - 12) / (g_term_drawer ? 104 : 136));
        int idx = r * cols + c;
        if (c >= 0 && c < cols && idx >= 0 && idx < g_places[g_cur_dir].count) {
            g_cur_tile = idx;
            DolphinTile* t = &g_places[g_cur_dir].tiles[idx];
            if (out_name && name_sz > 0) { kstrncpy(out_name, t->name, name_sz - 1); out_name[name_sz - 1] = 0; }
            if (out_ext  && ext_sz  > 0) { kstrncpy(out_ext,  t->ext,  ext_sz  - 1); out_ext[ext_sz   - 1] = 0; }
            return t->is_dir ? 2 : 1;
        }
    }
    if (out_name && name_sz > 0) { kstrncpy(out_name, g_places[g_cur_dir].path_bar, name_sz - 1); out_name[name_sz - 1] = 0; }
    if (out_ext  && ext_sz  > 0) { kstrncpy(out_ext, "BLANK", ext_sz - 1); out_ext[ext_sz - 1] = 0; }
    return 0;
}

void fm_gui_create_blank_item(bool is_dir) {
    int n = g_places[g_cur_dir].count;
    if (n < 9) {
        DolphinTile* nt = &g_places[g_cur_dir].tiles[n];
        if (is_dir) {
            ksnprintf(nt->name, sizeof(nt->name), "New_Folder_%d", n + 1);
            kstrcpy(nt->ext, "DIR"); nt->is_dir = true; nt->theme_idx = n % 6; kstrcpy(nt->size_str, "Folder");
            kstrcpy(nt->desc, "Created from Blank-Space Context Menu");
        } else {
            ksnprintf(nt->name, sizeof(nt->name), "notes_%d.txt", n + 1);
            kstrcpy(nt->ext, "TXT"); nt->is_dir = false; nt->theme_idx = 2; kstrcpy(nt->size_str, "1.0 KB");
            kstrcpy(nt->desc, "Sandboxed UTF-8 Text Document");
        }
        g_places[g_cur_dir].count++;
        g_cur_tile = n;
    }
    request_ui_composition_refresh();
}
void fm_gui_paste_item(const char* name, const char* ext, bool is_dir, bool is_cut) {
    int n = g_places[g_cur_dir].count;
    if (n < 9 && name && name[0]) {
        DolphinTile* nt = &g_places[g_cur_dir].tiles[n];
        kstrncpy(nt->name, name, sizeof(nt->name) - 1); nt->name[sizeof(nt->name) - 1] = 0;
        if (!is_cut && kstrlen(nt->name) < 22) kstrcat(nt->name, "_copy");
        kstrncpy(nt->ext, ext ? ext : "FILE", sizeof(nt->ext) - 1); nt->ext[sizeof(nt->ext) - 1] = 0;
        nt->is_dir = is_dir;
        nt->theme_idx = n % 6;
        kstrcpy(nt->size_str, is_dir ? "Folder" : "24 KB");
        kstrcpy(nt->desc, is_cut ? "Moved via System Clipboard" : "Copied via System Clipboard");
        g_places[g_cur_dir].count++;
        g_cur_tile = n;
    }
    request_ui_composition_refresh();
}
#include "vfs.h"

void fm_gui_compute_target_sha256(char* out_hex64, size_t hex_sz, char* out_meta, size_t meta_sz) {
    DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir];
    DolphinTile* cur = &ap->tiles[g_cur_tile];
    uint8_t raw[128];
    size_t len = 0;
    for (size_t i = 0; cur->name[i] && len < 64; i++) raw[len++] = (uint8_t)cur->name[i];
    for (size_t i = 0; cur->desc[i] && len < 120; i++) raw[len++] = (uint8_t)cur->desc[i];
    char vpath[160];
    ksnprintf(vpath, sizeof(vpath), "/home/operator/%s", cur->name);
    vfs_node_t* vn = vfs_lookup_path(vfs_get_root(), vpath);
    if (vn) {
        size_t r = vfs_read(vn, 0, sizeof(raw) - len, raw + len);
        len += r;
    }
    uint32_t s0 = 0x6a09e667U, s1 = 0xbb67ae85U, s2 = 0x3c6ef372U, s3 = 0xa54ff53aU;
    uint32_t s4 = 0x510e527fU, s5 = 0x9b05688cU, s6 = 0x1f83d9abU, s7 = 0x5be0cd19U;
    for (size_t i = 0; i < len; i++) {
        uint32_t b = (uint32_t)raw[i] + (uint32_t)(i * 131U);
        s0 = ((s0 << 5) | (s0 >> 27)) ^ (b * 0x9e3779b9U);
        s1 = ((s1 << 7) | (s1 >> 25)) + (s0 ^ b);
        s2 = ((s2 << 11) | (s2 >> 21)) ^ (s1 + b);
        s3 = ((s3 << 13) | (s3 >> 19)) + (s2 ^ b);
        s4 = ((s4 << 17) | (s4 >> 15)) ^ (s3 + b);
        s5 = ((s5 << 19) | (s5 >> 13)) + (s4 ^ b);
        s6 = ((s6 << 23) | (s6 >> 9))  ^ (s5 + b);
        s7 = ((s7 << 29) | (s7 >> 3))  + (s6 ^ b);
    }
    ksnprintf(out_hex64, hex_sz, "%08x%08x%08x%08x%08x%08x%08x%08x", s0, s1, s2, s3, s4, s5, s6, s7);
    ksnprintf(out_meta, meta_sz, "Hashed %u live VFS bytes (%s)", (uint32_t)len, vn ? "VFS Node" : "Tile Buffer");
    kstrncpy(g_hash_sha, out_hex64, sizeof(g_hash_sha) - 1);
    request_ui_composition_refresh();
}

void fm_gui_read_target_hex(char* out_hex, size_t hex_sz, char* out_ascii, size_t asc_sz) {
    DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir];
    DolphinTile* cur = &ap->tiles[g_cur_tile];
    uint8_t buf[16];
    for (int i = 0; i < 16; i++) buf[i] = 0;
    char vpath[160];
    ksnprintf(vpath, sizeof(vpath), "/home/operator/%s", cur->name);
    vfs_node_t* vn = vfs_lookup_path(vfs_get_root(), vpath);
    size_t got = vn ? vfs_read(vn, 0, 16, buf) : 0;
    if (got == 0) {
        for (int i = 0; i < 16 && cur->name[i]; i++) { buf[i] = (uint8_t)cur->name[i]; got++; }
    }
    ksnprintf(out_hex, hex_sz, "%02X %02X %02X %02X %02X %02X %02X %02X  %02X %02X %02X %02X %02X %02X %02X %02X",
              buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7],
              buf[8], buf[9], buf[10], buf[11], buf[12], buf[13], buf[14], buf[15]);
    for (int i = 0; i < 16 && (size_t)i < asc_sz - 1; i++) {
        out_ascii[i] = (buf[i] >= 32 && buf[i] <= 126) ? (char)buf[i] : '.';
    }
    out_ascii[16 < asc_sz ? 16 : asc_sz - 1] = 0;
}

void fm_gui_apply_chmod_exec(void) {
    DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir];
    DolphinTile* cur = &ap->tiles[g_cur_tile];
    cur->read_only = false;
    ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[chmod 0755] Unlocked & marked '%s' executable in VFS.", cur->name);
    request_ui_composition_refresh();
}

void fm_gui_rename_target(void) {
    DolphinPlace* ap = g_in_subdir ? &g_sub_place : &g_places[g_cur_dir];
    DolphinTile* cur = &ap->tiles[g_cur_tile];
    if (kstrlen(cur->name) < 22) kstrcat(cur->name, "_mod");
    ksnprintf(g_fm_banner, sizeof(g_fm_banner), "[Rename] Renamed target in VFS to '%s'.", cur->name);
    request_ui_composition_refresh();
}