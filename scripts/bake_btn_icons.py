import os, subprocess, tempfile, struct, zlib

SIZE = 28

TARGETS = [
    ("g_btn_ico_shield", ["kgpg", "kleopatra", "yast-security", "security", "lock"]),
    ("g_btn_ico_sync",   ["synaptic", "update-manager", "view-refresh", "sync"]),
    ("g_btn_ico_save",   ["document-save", "ark", "media-floppy", "okular"]),
    ("g_btn_ico_trash",  ["bleachbit", "sweeper", "user-trash", "edit-delete"]),
    ("g_btn_ico_play",   ["konsole", "utilities-terminal", "vlc", "media-playback-start"]),
    ("g_btn_ico_gear",   ["utilities-system-monitor", "preferences-other", "yast", "configure"]),
]

def resolve_svg(path):
    for _ in range(6):
        with open(path, "rb") as f:
            head = f.read(256).strip()
        if head.startswith(b"<") or b"<svg" in head:
            return path
        rel = head.decode("utf-8", errors="ignore").strip()
        nxt = os.path.normpath(os.path.join(os.path.dirname(path), rel))
        if os.path.exists(nxt):
            path = nxt
        else:
            break
    return path

def find_svg(keywords):
    for kw in keywords:
        for root, _, files in os.walk("assets/icons/candy-base"):
            for f in files:
                if f.endswith(".svg") and kw in f.lower() and "bluetooth" not in f.lower():
                    p = resolve_svg(os.path.join(root, f))
                    if os.path.exists(p):
                        return p
    return "assets/icons/Sweet-Rainbow/Places/48/folder.svg"

def read_png_rgba(png_path):
    with open(png_path, "rb") as f:
        data = f.read()
    pos = 8; idat = bytearray(); w = h = 0
    while pos < len(data):
        ln, ctype = struct.unpack(">I4s", data[pos:pos+8])
        chunk = data[pos+8:pos+8+ln]; pos += 12 + ln
        if ctype == b"IHDR": w, h, _, _, _, _, _ = struct.unpack(">IIBBBBB", chunk)
        elif ctype == b"IDAT": idat.extend(chunk)
        elif ctype == b"IEND": break
    raw = zlib.decompress(bytes(idat))
    stride = w * 4; out = bytearray(h * stride); prev = bytearray(stride); idx = 0
    for y in range(h):
        ftype = raw[idx]; idx += 1
        row = bytearray(raw[idx:idx+stride]); idx += stride
        if ftype == 1:
            for i in range(4, stride): row[i] = (row[i] + row[i-4]) & 0xFF
        elif ftype == 2:
            for i in range(stride): row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(stride):
                a = row[i-4] if i >= 4 else 0
                row[i] = (row[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(stride):
                a = row[i-4] if i >= 4 else 0; b = prev[i]; c = prev[i-4] if i >= 4 else 0
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        out[y*stride:(y+1)*stride] = row; prev = row
    return [((out[i+3] << 24) | (out[i] << 16) | (out[i+1] << 8) | out[i+2]) for i in range(0, len(out), 4)]

lines = ["#pragma once", '#include "stdint.h"', f"#define CUSTOM_BTN_ICON_DIM {SIZE}", ""]
with tempfile.TemporaryDirectory() as tmp:
    for sym, kws in TARGETS:
        svg = find_svg(kws)
        png = os.path.join(tmp, sym + ".png")
        subprocess.run(["rsvg-convert", "-w", str(SIZE), "-h", str(SIZE), svg, "-o", png], check=True)
        px = read_png_rgba(png)
        print(f"[+] Baked {sym} from {svg}")
        lines.append(f"static const uint32_t {sym}[{SIZE * SIZE}] = {{")
        for r in range(0, len(px), 16):
            lines.append("    " + ", ".join(f"0x{v:08X}U" for v in px[r:r+16]) + ",")
        lines.append("};\n")

with open("sys/subsystems/apps/custom_btn_icons.h", "w", encoding="utf-8", newline="\n") as out_f:
    out_f.write("\n".join(lines))
print("[SUCCESS] Generated sys/subsystems/apps/custom_btn_icons.h")