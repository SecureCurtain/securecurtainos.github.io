import os, subprocess, tempfile, struct, zlib

SIZE = 64

TARGETS = [
    ("g_icon_folder_rainbow", [
        "assets/icons/Sweet-Rainbow/Places/48/folder.svg",
        "assets/icons/Sweet-Rainbow/places/48/folder.svg",
    ]),
    ("g_icon_folder_red", [
        "assets/icons/Sweet-Red/Places/48/folder-locked.svg",
        "assets/icons/Sweet-Red/Places/48/folder-red.svg",
        "assets/icons/Sweet-Red/Places/48/folder.svg",
    ]),
    ("g_icon_folder_home", [
        "assets/icons/Sweet-Rainbow/Places/48/folder-home.svg",
        "assets/icons/Sweet-Rainbow/Places/48/user-home.svg",
    ]),
    ("g_icon_file_generic", [
        "assets/icons/candy-base/mimetypes/scalable/text-x-generic.svg",
        "assets/icons/candy-base/mimetypes/48/text-x-generic.svg",
    ]),
    ("g_icon_file_exec", [
        "assets/icons/candy-base/mimetypes/scalable/application-x-executable.svg",
        "assets/icons/candy-base/mimetypes/48/application-x-executable.svg",
    ]),
]

def find_svg(candidates, fallback_kw):
    for c in candidates:
        if os.path.exists(c):
            return c
    for root, _, files in os.walk("assets/icons"):
        for f in files:
            if f.endswith(".svg") and fallback_kw in f.lower():
                return os.path.join(root, f)
    return None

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

def read_png_rgba(png_path):
    with open(png_path, "rb") as f:
        data = f.read()
    pos = 8
    idat = bytearray()
    w = h = 0
    while pos < len(data):
        ln, ctype = struct.unpack(">I4s", data[pos:pos+8])
        chunk = data[pos+8:pos+8+ln]
        pos += 12 + ln
        if ctype == b"IHDR":
            w, h, bit, ctype_p, _, _, _ = struct.unpack(">IIBBBBB", chunk)
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break
    raw = zlib.decompress(bytes(idat))
    stride = w * 4
    out = bytearray(h * stride)
    prev = bytearray(stride)
    idx = 0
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
                a = row[i-4] if i >= 4 else 0
                b = prev[i]
                c = prev[i-4] if i >= 4 else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        out[y*stride:(y+1)*stride] = row
        prev = row
    pixels = []
    for i in range(0, len(out), 4):
        r, g, b, a = out[i], out[i+1], out[i+2], out[i+3]
        pixels.append((a << 24) | (r << 16) | (g << 8) | b)
    return pixels

lines = [
    "#pragma once",
    '#include "stdint.h"',
    f"#define CUSTOM_ICON_DIM {SIZE}",
    ""
]

fallbacks = ["folder", "folder-locked", "folder-home", "text-x-generic", "application-x-executable"]
with tempfile.TemporaryDirectory() as tmp:
    for (sym, cands), fb in zip(TARGETS, fallbacks):
        svg = find_svg(cands, fb)
        if not svg:
            print(f"[!] Missing SVG for {sym}")
            continue
        png = os.path.join(tmp, sym + ".png")
        svg = resolve_svg(svg); subprocess.run(["rsvg-convert", "-w", str(SIZE), "-h", str(SIZE), svg, "-o", png], check=True)
        px = read_png_rgba(png)
        print(f"[+] Baked {sym} from {svg} ({len(px)} px)")
        lines.append(f"static const uint32_t {sym}[{SIZE * SIZE}] = {{")
        for r in range(0, len(px), 16):
            lines.append("    " + ", ".join(f"0x{v:08X}U" for v in px[r:r+16]) + ",")
        lines.append("};\n")

os.makedirs("sys/subsystems/apps", exist_ok=True)
with open("sys/subsystems/apps/custom_icons.h", "w", encoding="utf-8", newline="\n") as out_f:
    out_f.write("\n".join(lines))
print("[SUCCESS] Generated sys/subsystems/apps/custom_icons.h")