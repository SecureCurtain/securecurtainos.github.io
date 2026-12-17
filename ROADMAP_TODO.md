# SecureCurtain OS v0.8.0 - Modern OS Feature Roadmap (TODO)

Everything below represents unbuilt features and UX upgrades to bring SecureCurtain OS up to full modern workstation parity.

## 1. Desktop Compositor & Windowing Ergonomics
- [ ] **Multi-Window Floating & Tiling Manager**: Draggable titlebars, edge/corner resizing, half/quarter screen snap zones, minimize-to-dock, `Alt+Tab` window switcher, and 4 virtual workspaces.
- [ ] **Icon-Only Action Bars with Hover Tooltips**: Replace rectangular text buttons across Cockpit modules with standalone 32x32 / 40x40 Candy/Sweet SVG icons and floating frosted-glass hover tooltips.
- [ ] **Global Command Palette / Spotlight Launcher (`Ctrl+Space`)**: Instant fuzzy search across Cockpit modules, VFS files, settings, and quick shell commands.
- [ ] **System Notification Center & Toast Drawer**: Slide-out history for HIPS alerts, USB4 hotplug events, backup completions, and thermal warnings with Do-Not-Disturb mode.
- [ ] **Clipboard History Manager (`Super+V`)**: Multi-slot clipboard ring (`clipboard.c`) with one-click paste and automatic wipe on screen lock.

## 2. Everyday Workstation Apps (Native C & Ring 3 Duktape JS/TS Runtime)
- [ ] **Tabbed Code & Text Editor**: Syntax highlighting (C, JS/TS, JSON, Markdown, Shell), line numbers, find/replace, and direct VFS save.
- [ ] **Image, SVG & Document Viewer**: Open `.bmp`, `.png`, `.svg`, and Markdown/PDF documents directly from Dolphin VFS Explorer with zoom and pan.
- [ ] **PipeWire Audio Mixer & Media Player**: Per-stream volume sliders, output routing (HDA / VirtIO / Bluetooth A2DP), real-time spectrum visualizer, and `.wav`/PCM playback.
- [ ] **Sandboxed Local HTML/Markdown Reader**: Lightweight offline documentation & web-app viewer built on `sc_js_runtime.h` inside a strict network-isolated sandbox.

## 3. Cockpit Page 3 (`[ P3 ]`) Security & Hardware Modules
- [ ] **Module #21 — ClamAV / YARA Malware Scanner & Live Firewall Packet Log**: Wire `malware_scanner.c` and `fw_logger.c` into a dedicated UI with quarantine vault, signature updates, and live connection filtering.
- [ ] **Module #22 — Hardware Sensors, PCIe/IOMMU Map & TPM 2.0 Attestation**: Surface `pm_acpi_thermal.c` and `tpm2.c` with live core temps, IOMMU group isolation status, and PCR integrity quotes.
- [ ] **Application Sandbox & Capability Guard**: Per-app permission toggles for Network, VFS paths, USB devices, Clipboard, and Audio (`policy_engine.c` UI).

## 4. Deep System Integration & Polish
- [ ] **Module #7 (Dolphin VFS Explorer) Live Service Menu Actions**: Connect all 99 KDE Service Menu entries (archive pack/unpack, SHA-256 verify, secure shred, hex inspector, `chmod`/`chown`, disk image mount) to live VFS execution.
- [ ] **Print & IPP Queue Manager (`print_shield.c`)**: Printer discovery, job queue viewer, and document redaction/watermark policy enforcement.
- [ ] **Kernel Crash Dump Inspector & Live-Patch Console (`crash_dump.c` / `live_updater.c`)**: View saved Ring 0 panic stack traces and apply signed kernel hot-patches without rebooting.