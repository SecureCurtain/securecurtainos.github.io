$env:PATH = "C:\msys64\mingw64\bin;C:\msys64\usr\bin;$env:PATH"

$isoRoot = "build\isofiles"
if (Test-Path $isoRoot) { Remove-Item -Recurse -Force $isoRoot }
New-Item -ItemType Directory -Force -Path "$isoRoot\EFI\BOOT", "$isoRoot\boot" | Out-Null

Write-Host "[+] Compiling Native 64-bit UEFI Bootloader (BOOTX64.EFI)..." -ForegroundColor Cyan
clang --target=x86_64-unknown-windows -ffreestanding -fno-stack-protector -mno-red-zone -O2 -Isys/kernel/include -c sys/boot/uefi/bootx64.c -o build/bootx64.o
lld-link -subsystem:efi_application -nodefaultlib -entry:efi_main build/bootx64.o -out:"$isoRoot\EFI\BOOT\BOOTX64.EFI"

Copy-Item "build\securecurtain.elf" "$isoRoot\boot\securecurtain.elf" -Force
Copy-Item "build\initrd.img"        "$isoRoot\boot\initrd.img" -Force

# Build a 16MB FAT16 EFI System Partition image (efiboot.img) containing \EFI\BOOT\BOOTX64.EFI, \boot\securecurtain.elf, and \boot\initrd.img
$efiBytes = [System.IO.File]::ReadAllBytes("$isoRoot\EFI\BOOT\BOOTX64.EFI")
$elfBytes = [System.IO.File]::ReadAllBytes("$isoRoot\boot\securecurtain.elf")
$irdBytes = [System.IO.File]::ReadAllBytes("$isoRoot\boot\initrd.img")

$totalSectors = 32768 # 16 MB
$spc = 8              # 4KB clusters (4096 bytes)
$fatSectors = 16
$img = [byte[]]::new($totalSectors * 512)

# FAT16 BPB
[byte[]](0xEB,0x3C,0x90) | ForEach-Object -Begin {$i=0} -Process {$img[$i++]=$_}
[System.Text.Encoding]::ASCII.GetBytes("MSDOS5.0").CopyTo($img, 3)
[BitConverter]::GetBytes([uint16]512).CopyTo($img, 11)
$img[13] = $spc; [BitConverter]::GetBytes([uint16]1).CopyTo($img, 14); $img[16] = 2
[BitConverter]::GetBytes([uint16]512).CopyTo($img, 17); [BitConverter]::GetBytes([uint16]$totalSectors).CopyTo($img, 19)
$img[21] = 0xF8; [BitConverter]::GetBytes([uint16]$fatSectors).CopyTo($img, 22); [BitConverter]::GetBytes([uint16]32).CopyTo($img, 24)
[BitConverter]::GetBytes([uint16]64).CopyTo($img, 26); $img[38] = 0x29; $img[510] = 0x55; $img[511] = 0xAA

# Data area starts at sector: 1 (boot) + 2*16 (FATs) + 32 (512-entry root dir) = sector 65
$dataStartSec = 65
function Write-Fat16Chain([byte[]]$disk, [uint16]$startClus, [int]$numClus) {
    foreach ($fatBase in @(512, 512 + $fatSectors * 512)) {
        $disk[$fatBase] = 0xF8; $disk[$fatBase+1] = 0xFF; $disk[$fatBase+2] = 0xFF; $disk[$fatBase+3] = 0xFF
        for ($k = 0; $k -lt $numClus; $k++) {
            $c = [uint16]($startClus + $k)
            $v = if ($k -eq $numClus - 1) { [uint16]0xFFFF } else { [uint16]($c + 1) }
            [BitConverter]::GetBytes($v).CopyTo($disk, $fatBase + $c * 2)
        }
    }
}
function Clus-Offset([uint16]$c) { return ($dataStartSec + ($c - 2) * $spc) * 512 }

# Clusters: 2=EFI, 3=BOOT, 4=boot(root), 5..=BOOTX64.EFI, next..=securecurtain.elf, next..=initrd.img
Write-Fat16Chain $img 2 1; Write-Fat16Chain $img 3 1; Write-Fat16Chain $img 4 1
$cEfi = 5; $nEfi = [Math]::Max(1, [int][Math]::Ceiling($efiBytes.Length / 4096.0)); Write-Fat16Chain $img $cEfi $nEfi
$cElf = [uint16]($cEfi + $nEfi); $nElf = [Math]::Max(1, [int][Math]::Ceiling($elfBytes.Length / 4096.0)); Write-Fat16Chain $img $cElf $nElf
$cIrd = [uint16]($cElf + $nElf); $nIrd = [Math]::Max(1, [int][Math]::Ceiling($irdBytes.Length / 4096.0)); Write-Fat16Chain $img $cIrd $nIrd

function Add-DirEntry([byte[]]$disk, [int]$off, [string]$name83, [byte]$attr, [uint16]$clus, [uint32]$sz) {
    [System.Text.Encoding]::ASCII.GetBytes($name83.PadRight(11)).CopyTo($disk, $off)
    $disk[$off + 11] = $attr
    [BitConverter]::GetBytes($clus).CopyTo($disk, $off + 26)
    [BitConverter]::GetBytes($sz).CopyTo($disk, $off + 28)
}

# Root dir at sector 33 (offset 16896): EFI (clus 2), BOOT (clus 4)
Add-DirEntry $img 16896 "EFI"  0x10 2 0
Add-DirEntry $img 16928 "BOOT" 0x10 4 0
# Cluster 2 (EFI): BOOT (clus 3)
$o2 = Clus-Offset 2; Add-DirEntry $img $o2 "." 0x10 2 0; Add-DirEntry $img ($o2+32) ".." 0x10 0 0; Add-DirEntry $img ($o2+64) "BOOT" 0x10 3 0
# Cluster 3 (EFI\BOOT): BOOTX64.EFI
$o3 = Clus-Offset 3; Add-DirEntry $img $o3 "." 0x10 3 0; Add-DirEntry $img ($o3+32) ".." 0x10 2 0; Add-DirEntry $img ($o3+64) "BOOTX64 EFI" 0x20 $cEfi $efiBytes.Length
# Cluster 4 (\boot): SECURE~1.ELF & INITRD.IMG
$o4 = Clus-Offset 4; Add-DirEntry $img $o4 "." 0x10 4 0; Add-DirEntry $img ($o4+32) ".." 0x10 0 0
Add-DirEntry $img ($o4+64) "SECURE~1ELF" 0x20 $cElf $elfBytes.Length
Add-DirEntry $img ($o4+96) "INITRD  IMG" 0x20 $cIrd $irdBytes.Length

$efiBytes.CopyTo($img, (Clus-Offset $cEfi))
$elfBytes.CopyTo($img, (Clus-Offset $cElf))
$irdBytes.CopyTo($img, (Clus-Offset $cIrd))
[System.IO.File]::WriteAllBytes("$isoRoot\efiboot.img", $img)

$outIso = "build\securecurtain-os-v0.3.0.iso"
if (Test-Path $outIso) { Remove-Item -Force $outIso }
cmd /c "xorriso -as mkisofs -R -J -V SECURECURTAIN -e efiboot.img -no-emul-boot -isohybrid-gpt-basdat -o $outIso $isoRoot 2>&1"
if (Test-Path $outIso) {
    $mb = [Math]::Round((Get-Item $outIso).Length / 1MB, 2)
    Write-Host "[SUCCESS] Self-Contained UEFI Bootable ISO Built: $outIso ($mb MB)" -ForegroundColor Green
}