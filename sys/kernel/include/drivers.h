/* SecureCurtain OS - Native Hardware Drivers Header
 * Author: Jared Busby (jb7572)
 */

#ifndef _SECURECURTAIN_DRIVERS_H
#define _SECURECURTAIN_DRIVERS_H

#include "stdint.h"
#include "stdbool.h"

/* PCI / PCIe Bus */
void pci_scan_bus(void);
uint32_t pci_read_config_dword(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset);
void pci_write_config_dword(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset, uint32_t val);

/* NVMe Storage */
int nvme_init(void);

/* SATA AHCI */
int ahci_init(void);

/* USB 3.0 xHCI */
int xhci_init(void);

/* PS/2 Keyboard & Mouse */
void ps2_init(void);

/* Network (Intel Gigabit e1000) */
int e1000_init(void);

/* Security TPM 2.0 */
int tpm2_init(void);

/* Symmetric Multiprocessing */
void smp_init(void);

#endif /* _SECURECURTAIN_DRIVERS_H */

