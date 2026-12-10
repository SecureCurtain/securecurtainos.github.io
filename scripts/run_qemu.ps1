$ErrorActionPreference = "Stop"
$qemu = "C:\Program Files\qemu\qemu-system-x86_64.exe"
Write-Host "[+] Booting SecureCurtain OS v0.3.0 (Tip: Press Ctrl+Alt+G in QEMU to lock mouse 1:1)..."
& $qemu -kernel "build\securecurtain.elf" -initrd "build\initrd.img" -m 8G -cpu max -smp 4 -nic none -vga std -global VGA.vgamem_mb=64 -serial stdio