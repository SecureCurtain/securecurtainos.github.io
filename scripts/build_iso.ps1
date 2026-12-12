$env:PATH = "C:\msys64\mingw64\bin;C:\msys64\usr\bin;$env:PATH"

$isoRoot = "build\isofiles"
if (Test-Path $isoRoot) { Remove-Item -Recurse -Force $isoRoot }
New-Item -ItemType Directory -Force -Path "$isoRoot\EFI\BOOT", "$isoRoot\boot" | Out-Null

Write-Host "[+] Compiling Native 64-bit UEFI Bootloader (BOOTX64.EFI)..." -ForegroundColor Cyan
clang --target=x86_64-unknown-windows -ffreestanding -fno-stack-protector -mno-red-zone -O2 -Isys/kernel/include -c sys/boot/uefi/bootx64.c -o build/bootx64.o
lld-link -subsystem:efi_application -nodefaultlib -entry:efi_main build/bootx64.o -out:"$isoRoot\EFI\BOOT\BOOTX64.EFI"

Copy-Item "build\securecurtain.elf" "$isoRoot\boot\securecurtain.elf" -Force
Copy-Item "build\initrd.img"        "$isoRoot\boot\initrd.img" -Force

# Build a 1.44MB FAT12 EFI System Partition image (efiboot.img) containing \EFI\BOOT\BOOTX64.EFI
$efiBytes = [System.IO.File]::ReadAllBytes("$isoRoot\EFI\BOOT\BOOTX64.EFI")
$img = [byte[]]::new(1474560)
# Standard FAT12 BPB
[byte[]](0xEB,0x3C,0x90) | ForEach-Object -Begin {$i=0} -Process {$img[$i++]=$_}
[System.Text.Encoding]::ASCII.GetBytes("MSDOS5.0").CopyTo($img, 3)
[BitConverter]::GetBytes([uint16]512).CopyTo($img, 11)
$img[13] = 1; [BitConverter]::GetBytes([uint16]1).CopyTo($img, 14); $img[16] = 2
[BitConverter]::GetBytes([uint16]224).CopyTo($img, 17); [BitConverter]::GetBytes([uint16]2880).CopyTo($img, 19)
$img[21] = 0xF0; [BitConverter]::GetBytes([uint16]9).CopyTo($img, 22); [BitConverter]::GetBytes([uint16]18).CopyTo($img, 24)
[BitConverter]::GetBytes([uint16]2).CopyTo($img, 26); $img[38] = 0x29; $img[510] = 0x55; $img[511] = 0xAA
# FAT1 & FAT2 media bytes + cluster chains (Cluster 2 = EFI dir, Cluster 3 = BOOT dir, Cluster 4..N = BOOTX64.EFI)
foreach ($fatOff in @(512, 5120)) {
    $img[$fatOff] = 0xF0; $img[$fatOff+1] = 0xFF; $img[$fatOff+2] = 0xFF
    # Cluster 2 (0xFFF) & Cluster 3 (0xFFF)
    $img[$fatOff+3] = 0xFF; $img[$fatOff+4] = 0xFF; $img[$fatOff+5] = 0xFF
    $clusters = [Math]::Ceiling($efiBytes.Length / 512.0)
    for ($c = 0; $c -lt $clusters; $c++) {
        $cur = 4 + $c
        $nxt = if ($c -eq $clusters - 1) { 0xFFF } else { $cur + 1 }
        $byteIdx = $fatOff + [int][Math]::Floor($cur * 1.5)
        if (($cur % 2) -eq 0) {
            $img[$byteIdx] = [byte]($nxt -band 0xFF)
            $img[$byteIdx+1] = [byte](($img[$byteIdx+1] -band 0xF0) -bor (($nxt -shr 8) -band 0x0F))
        } else {
            $img[$byteIdx] = [byte](($img[$byteIdx] -band 0x0F) -bor (($nxt -band 0x0F) -shl 4))
            $img[$byteIdx+1] = [byte](($nxt -shr 4) -band 0xFF)
        }
    }
}
# Root Dir (sector 19 = offset 9728): "EFI        " -> cluster 2
[System.Text.Encoding]::ASCII.GetBytes("EFI        ").CopyTo($img, 9728); $img[9728+11] = 0x10; [BitConverter]::GetBytes([uint16]2).CopyTo($img, 9728+26)
# Cluster 2 (sector 33 = offset 16896): "." (2), ".." (0), "BOOT       " (3)
[System.Text.Encoding]::ASCII.GetBytes(".          ").CopyTo($img, 16896); $img[16896+11] = 0x10; [BitConverter]::GetBytes([uint16]2).CopyTo($img, 16896+26)
[System.Text.Encoding]::ASCII.GetBytes("..         ").CopyTo($img, 16928); $img[16928+11] = 0x10
[System.Text.Encoding]::ASCII.GetBytes("BOOT       ").CopyTo($img, 16960); $img[16960+11] = 0x10; [BitConverter]::GetBytes([uint16]3).CopyTo($img, 16960+26)
# Cluster 3 (sector 34 = offset 17408): "." (3), ".." (2), "BOOTX64 EFI" (4)
[System.Text.Encoding]::ASCII.GetBytes(".          ").CopyTo($img, 17408); $img[17408+11] = 0x10; [BitConverter]::GetBytes([uint16]3).CopyTo($img, 17408+26)
[System.Text.Encoding]::ASCII.GetBytes("..         ").CopyTo($img, 17440); $img[17440+11] = 0x10; [BitConverter]::GetBytes([uint16]2).CopyTo($img, 17440+26)
[System.Text.Encoding]::ASCII.GetBytes("BOOTX64 EFI").CopyTo($img, 17472); $img[17472+11] = 0x20; [BitConverter]::GetBytes([uint16]4).CopyTo($img, 17472+26)
[BitConverter]::GetBytes([uint32]$efiBytes.Length).CopyTo($img, 17472+28)
# Cluster 4+ (sector 35 = offset 17920): BOOTX64.EFI data
$efiBytes.CopyTo($img, 17920)
[System.IO.File]::WriteAllBytes("$isoRoot\efiboot.img", $img)

$outIso = "build\securecurtain-os-v0.3.0.iso"
if (Test-Path $outIso) { Remove-Item -Force $outIso }
& xorriso -as mkisofs -R -J -V "SECURECURTAIN" -e efiboot.img -no-emul-boot -isohybrid-gpt-basdat -o $outIso $isoRoot 2>&1
if (Test-Path $outIso) {
    $mb = [Math]::Round((Get-Item $outIso).Length / 1MB, 2)
    Write-Host "[SUCCESS] Bootable UEFI ISO Built: $outIso ($mb MB)" -ForegroundColor Green
}