# ossdn-test error codes (by feature)

[← Back to Main README](../README.md) · [Troubleshooting log](./ossdn-test-troubleshooting.md) · [Daemons](./ossdn-test-daemons.md) · [Slave / peripherals](./ossdn-test-slave-peripherals.md) · [Empty board replay](./empty-linkit-bringup.md) · [Release APKs](../release/RELEASE.md)

Numeric return values from `/bin/ossdn-test` and the XMF libraries on OpenWrt **v25.12.5** bringup. **0** is success unless noted. `ossdn_test.c` does not invent these codes; they come from the headers listed in each section.

**Tree:** `openwrt25.12.5_bringup`  
**Date:** 7 December 2026

---

## 1. How to read a code (before chasing C)

Same CLI, different **layer**. Fix the layer, not the feature.

| Pattern | Typical codes | Meaning | First check |
| --- | --- | --- | --- |
| Missing file | **1201** | `/tmp/product_info.json` not there | `xmfh-init-script` r8 |
| Init-NULL (`mraa_i2c_init(0)` failed) | **1701, 1720, 1740, 1751, 1801, 2251, 2100** | No I2C adapter **or** libmraa could not open bus 0 | `/dev/i2c-0`; libmraa **r6** |
| GPIO sysfs / pin map | **1725, 1726, 1727**; `invalid GPIO 0/14/17` | Kernel 6.12 uses **512+N** | init **r8**; libi2cinterface **r2** |
| Missing power socket | **1028, 1253** | OTDR/OCM init needs `/tmp/powermgt_daemon` | `powermgt-daemon` **start** (not `enable`) |
| Bus open, slave NACK | **1718, 1757, 1786, 1813, 2104, 2751** | Adapter OK; chip did not ACK | gpio512=1, pinmux i2c, harness (issue 8) |
| Write/read path (not NACK) | **1810**, **2710–2716** | SMBus vs I2C_RDWR, length, CRC | libmraa **r7** + libledinterface **r2** |
| Masked code | **2103**, sometimes **1810** | Library rewrites a more specific fail | see those rows |

**Depends on (shared):**

| Stack | Needs | APK / image |
| --- | --- | --- |
| GPIO | sysfs **512+N**; gpio0 (512) high for slaves | `xmfh-init-script` **r8** |
| I2C adapter | `/dev/i2c-0` | `kmod-i2c-core` + `kmod-i2c-mt7628` **in the running kernel** |
| mraa bus 0 | adapter + no `/dev/mem` required | `libmraa-2.2.0-r7` (patch 040 + 041 I2C_RDWR) |
| Freescale 0x21 / LED / battery | mraa + GPIO0 | same + electrical ACK |
| OTDR | `ttyS0` + `/tmp/powermgt_daemon` | `powermgt-daemon` r1 |
| OCM | `ttyS1` + same socket | same |
| OTDR emulator version | `otdr_emu` | **blocked** (no musl sources) |

---

## 2. Product info / JSON

Header: `libraries/i2cinterface/files/inc/product_info.h`  
CLI: `ossdn-test productinfo` (reads file only) · `boottimeproductinfo` (writes)

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1201** | `PRODUCT_INFO_FAIL` | File missing or unreadable; empty `msg:` | `/tmp/product_info.json` | Install init **r8**, `start` or reboot. Issue 1. **Not** empty keys. |
| empty keys (no 1201) | — | Writer ran; slaves did not fill | EEPROM / FSL / OTDR / OCM / `/etc/banner` | Issue 3 / 11. Re-run `boottimeproductinfo` after I2C+daemon+banner. |
| Firmware Ver `""` | — | No `: v` in `/etc/banner` | init r8 banner snippet | `cat /usr/lib/xmfh/banner >> /etc/banner` then rewrite JSON. Issue 11. |
| OTDR Emulator Ver `""` | — | SPEED_MODE / emu | `otdr_emu` | **Cannot** fill on 25.12.5. |

---

## 3. OTDR (UART + power socket)

Header: `libraries/otdrinterface/files/inc/otdr_interface.h`  
CLI: `ossdn-test otdr` · `powermgt` · `power_off_otdr`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1024** | `OTDR_INVALID_INPUT` | Bad argument | caller | Fix CLI args (15.05 usage). |
| **1025** | `OTDR_PROCESSING_ERROR` | Instrument processing | UART session | Retry; check `/var/log` OTDR log. |
| **1026** | `OTDR_NOT_DEFINED` | API/mode not defined | firmware on OTDR | Product OTDR image. |
| **1027** | `OTDR_MEMORY_ALLOCATION_FAILED` | malloc failed | RAM | Rare; reboot. |
| **1028** | `OTDR_INIT_FAILED` | Init failed — **usually no power socket** | `/tmp/powermgt_daemon`, `ttyS0` | `apk add powermgt-daemon`; `/etc/init.d/powermgt_daemon start`. Issue 6. |
| **1029** | `OTDR_DEINIT_FAILED` | Deinit after failed init | — | Often follow-on of 1028/1253; ignore until init works. |
| **1030** | `OTDR_BUSY` | OTDR busy | previous scan | Wait; do not overlap CLIs. |
| **1031** | `OTDR_INPUT_OUT_OF_RANGE` | Parameter out of range | caller | 15.05 ranges. |
| **1032** | `OTDR_READ_TIMEOUT` | UART/socket read timeout | `ttyS0`, lock `/tmp/lock/ttyS0.LCK` | Remove stale lock; check cable. Same number as serial timeout. |
| **1033** | `OTDR_COMMUNICATION_ERROR` | UART/socket I/O | `ttyS0` | Serial path; not I2C. |
| **1034** | `OTDR_NULL_POINTER` | NULL arg | caller | Bug if hit from CLI. |
| **1035** | `OTDR_COMMAND_NOT_SUPPORTED` | Command rejected | OTDR FW | Match 15.05 OTDR firmware. |
| **1036** | `OTDR_COMMAND_FAIL` | Command failed | OTDR | Log + retry. |
| **1037** | `OTDR_JSON_PARSE_ERROR` | Product JSON parse | `/tmp/product_info.json` | Seed JSON (init). |
| **1038** | `OTDR_INIT_PROGRESS` | Init flag still set | `/tmp/otdr_init_progress` | Wait for init script sleep. |
| **1039** | `OTDR_POWERED_OFF` | Powered off | daemon | Power on via daemon / `powermgt`. |
| **1040** | `OTDR_POWER_CYCLE_FAILED` | Power cycle failed | daemon socket | Start daemon; GPIO/power rail. |
| **1041** | `OTDR_INVALID_MODE_INTITIALIZED` | Wrong OTDR mode | NORMAL vs SPEED | SPEED needs **otdr_emu** (blocked). |
| **1042** | `OTDR_CORRUPTION_ERROR` | “Dollar mode” / corrupt | OTDR HW | Recovery / OHW file (15.05). |
| **1043** | `OTDR_FILE_NOT_SUPPORTED` | OHW file missing | `/root` blobs | 15.05 blobs not in this image. |
| **1044–1047, 1050** | live-scan family | Live API / busy / enable | OTDR live | Same UART+daemon; emu for speed. |
| **1051** | `OTDR_UNEXPECTED_ERROR` | Catch-all | — | Also overlaps power-socket **1051** (`DEVICE_READ_TIMEOUT`) — see §12. |

---

## 4. OCM / OSA (UART `ttyS1` + power socket)

Header: `libraries/ocminterface/files/inc/ocm_interface.h`  
CLI: `ossdn-test ocm` · `osa_cal` / `osa_set_cal` / `osa_reset_cal`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1234–1249** | OCM protocol / ToF | CTM command/hardware status | `ttyS1`, powered CTM | Need init **1253** gone first. |
| **1250** | `OCM_COMMUNICATION_ERROR` | UART I/O | `ttyS1` | Cable / lock file. |
| **1251** | `OCM_READ_TIMEOUT` | No response | `ttyS1` | Same. |
| **1252** | `OCM_NULL_POINTER` | NULL arg | caller | — |
| **1253** | `OCM_INIT_ERROR` | Init failed — **usually no power socket** | `/tmp/powermgt_daemon`, `ttyS1` | Same as 1028: install+**start** daemon. Issue 6. |
| **1254** | `OCM_DEINIT_ERROR` | Deinit fail | — | Follow-on of 1253. |
| **1255–1258** | invalid channel / IL / peak | Bad cal/config values | caller | 15.05 ranges. |
| **1259** | `OCM_FW_UPGRADE_FILE_NOT_FOUND` | FW file missing | `/root` | Not on bringup image. |
| **1260** | `OCM_MEMORY_ALLOCATION_FAILED` | malloc | RAM | Reboot. |
| **1261** | `OCM_INVALID_INPUT` | Bad arg | caller | — |
| **1262** | `OCM_INIT_PROGRESS` | `/tmp/ocm_init_progress` | init script | Wait. |
| **1263** | `OCM_JSON_PARSE_ERROR` | product JSON | `/tmp/product_info.json` | Init seed. |
| **1264** | `OCM_POWERED_OFF` | Powered off | daemon | Power on. |
| **1265–1266** | freq / internal status | CTM | UART session | After init OK. |

OSA cal extra (`osa_calibration.h`):

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1725** | `GPIO_INIT_ERROR` | `OPSWGPIOWrite` pin init NULL (GPIO **37** then **3**) | libi2cinterface **r2**, sysfs 549/515 | Issue 10. Not OSA math. |
| **1726** | `GPIO_DIR_ERROR` | dir failed after init_raw | GPIO export | Paste if seen after r2. |
| **1727** | `GPIO_WRITE_ERROR` | write failed | GPIO | Same. |
| **1781–1785** | DAC init/addr/freq/read/write | OSA DAC I2C | `/dev/i2c-0`, mraa r6 | Same I2C stack as LED. |
| **1786** | `OP_NACK_ERROR` | Optical switch NACK | slave on I2C | Issue 8 electrical. |
| **2300** | `CAL_NOT_POSSIBLE` | Cal preconditions | OCM + switch | After 1725 gone. |
| **2301** | `CAL_MFG_BL_NOT_FOUND` | Manufacturing baseline missing | files on unit | 15.05 data. |
| **2302** | `CAL_NOTCHFLTR_CAL_FAILED` | Notch filter cal | OCM | Optical/CTM. |

---

## 5. Battery / fuel gauge (I2C via Freescale 0x21)

Header: `libraries/batterymanagement/files/inc/battery_management.h`  
CLI: `ossdn-test batterymanagement`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1701** | `BATTERYAPI_INIT_ERROR` | `mraa_i2c_init(0)` NULL | `/dev/i2c-0`, libmraa r6 | Issues 6–7. |
| **1702** | `BATTERYAPI_DEINIT_ERROR` | stop failed | context | After init works. |
| **1703** | `BATTERYAPI_SET_ADDR_ERROR` | set slave address failed | bus | Address 0x21 path. |
| **1704–1706** | invalid input / addr / reg | Bad args | caller | CLI usage. |
| **1707** | `BATTERYAPI_FREQUENCY_ERROR` | I2C freq set failed | mraa | libmraa r6. |
| **1708** | `BATTERYAPI_CHECK_INIT_ERROR` | used before init | caller | Init first. |
| **1709** | `BATTERYAPI_READ_ERROR` | read failed (not classified NACK) | bus | If ENXIO → should be 1718 after r2 comm. |
| **1710** | `BATTERYAPI_WRITE_ERROR` | write failed | bus | libmraa r6 raw write. |
| **1711–1716** | CRC / timeout / seq / packet | Freescale frame | MCU | Electrical / MCU FW. |
| **1717** | `BATTERYAPI_INVALID_VALUE_ERROR` | value out of range | gauge | Hardware. |
| **1718** | `BATTERYAPI_NACK_ERROR` | NACK after init OK | gpio512, 0x21 ACK | Issue 8. |
| **1719** | `BATTERYAPI_SET_CONFIG_ERROR` | config write | MCU | Same stack. |

---

## 6. Optical switch / GPIO / diagnostics ADC

Headers: `common_i2c_operation.c` / `.h`  
CLI: `op_sw_en` · `diagdata` · OSA GPIO path

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1720** | `OP_SW_INIT_ERROR` | `mraa_i2c_init` NULL | I2C + mraa r6 | Issues 6–7. After that → **1786**. |
| **1721–1724** | addr / freq / read / write | Optical switch I2C | 0x21 / switch | NACK → 1786. |
| **1725–1728** | GPIO init/dir/write/deinit | SoC GPIO 3/37 | **512+N**, `mraa_gpio_init_raw` | libi2cinterface **r2**. Issue 10. |
| **1740** | `ADC_INIT_ERROR` | ADC `mraa_i2c_init` NULL | I2C + mraa | Issues 6–7. Then **1743**. |
| **1741–1742** | ADC freq / addr | mux 0x49 / ADC 0x37 | bus | Same. |
| **1743** | `ADC_READ_WORD_ERROR` | word read failed | slaves ACK | Issue 8. |
| **1744–1745** | out of range / fail | ADC value | analog | Hardware. |
| **1751** | `DIAG_INIT_ERROR` | `diagdata` init NULL | I2C + mraa | Same as 1740. |
| **1752–1756** | diag addr/freq/read/write/word | diagnostics | 0x49/0x37 | After init. |
| **1757** | `DIAG_I2C_NACK_ERROR` | diag NACK | slaves | Issue 8. |
| **1771–1775** | generic write/read/freq/addr/init | shared I2C helpers | bus | Map to init vs NACK. |
| **1786** | `OP_NACK_ERROR` | optical switch NACK | gpio512, chip | Issue 8. |

---

## 7. LED / mirroring

Header: `libraries/ledinterface/files/inc/led_control.h`  
CLI: `ossdn-test led` · `mirror`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1801** | `LED_INIT_ERROR` | `mraa_i2c_init` NULL | I2C + mraa r6 | Issues 6–7. Then **1813**. |
| **1802** | `LED_SET_ADDR_ERROR` | address 0x21/0x2b | bus | — |
| **1803–1804** | NULL / malloc | software | — | Rare. |
| **1805** | `LED_INVALID_ID_ERROR` | bad LED id | CLI | Usage. |
| **1806** | `LED_READ_RESP_ERROR` | bad response | MCU | — |
| **1807–1809** | RGB out of range | 0–255 | CLI | — |
| **1810** | `LED_WRITE_ERROR` | write failed **not** classified as NACK | libmraa **r7** `I2C_RDWR` (not SMBus, not `write()`); libledinterface **r2** | Issues 9 then **12**. After r7 leftover 1810 is CRC/length — `/var/log/LED.log`. |
| **1811** | `LED_FREQUENCY_ERROR` | freq set | mraa | r6. |
| **1812** | `LED_READ_ERROR` | read fail | bus | — |
| **1813** | `LED_NACK_ERROR` | NACK on enable/PWM | 0x21 / 0x2b | Issue 8. |
| **1871** | `FSL_INIT_ERROR` | LED context still NULL (`mirror`) | LEDInit first | Fix 1801 first. |
| **1850–1852** | FSL GPIO init/dir/val | Freescale reset GPIO | 512+N | Same GPIO map as issue 4. |

---

## 8. EEPROM / hardware revision

`common_i2c_operation.c` (EEPROM 0x56)  
CLI: `ossdn-test hwrev` · boottimeproductinfo

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **2100** | `MRAA_INIT_ERROR` | EEPROM `mraa_i2c_init` NULL | I2C + mraa r6 | Issues 6–7. **Often printed as 2103.** |
| **2101–2102** | set addr / freq | 0x56 | bus | — |
| **2103** | `EEPROM_READ_ERROR` | **Masked:** `getEEPROMHardRev()` rewrites **any** `EEPROMPageRead` fail to 2103 | 2100, 2104, or real read | If 2103 with `/dev/i2c-0` + mraa r6: treat as **2104 NACK** (issue 8) unless log shows otherwise. |
| **2104** | `EEPROM_NACK_ERROR` | 0x56 NACK | gpio512, EEPROM | Issue 8. |
| **2105** | `EEPROM_WRITE_ERROR` | write fail | bus | — |

OCC EEPROM overlap (`occ_interface.h`): **1509–1510** init/addr for OCC EEPROM path.

---

## 9. Freescale / PwrMgt MCU (I2C 0x21)

`freescale_interface.c` / `.h`  
CLI: `fslslavechk` · `fslver` · `fslpackage`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **2250** | `FSCALE_FAIL` | generic fail | — | Look at more specific code. |
| **2251** | `FSCALE_INIT_ERROR` | `mraa_i2c_init` NULL | I2C + mraa r6 | Issues 6–7. Then **2751**. |
| **2252–2256** | addr / freq / write / read / deinit | MCU bus | 0x21 | NACK → 2751 / 2202. |
| **2200–2206** | FSL I2C in-progress / CRC / NACK / bus / timeout / skipped / unexpected | MCU protocol | same as 27xx | Electrical / MCU FW. |
| **2751** | `DEVICE_I2C_NACK_ERROR` | Wire or protocol NACK (`xmfh_err.h`) | gpio512, 0x21 | Issue 8. Printed by `fslslavechk` after init works. |

---

## 10. OCC (photodiode / mux)

Header: `occ_interface.h`  
CLI: `ossdn-test occ`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1501–1504** | ADC/ADG init / addr | `mraa_i2c_init` or address | I2C 0x37 / 0x49 | Same init-NULL vs NACK split. |
| **1505** | `OCC_PD_OUTOF_RANGE_ERROR` | PD reading | optics | Hardware. |
| **1506–1508** | NULL / read / write | — | bus | — |
| **1509–1511** | EEPROM init/addr / freq | 0x56 | EEPROM stack | — |
| **1512–1513** | `OCC_CAL_ERROR` / factor | cal | OCC data | — |
| **1514** | `OCC_NACK_ERROR` | NACK | slaves | Issue 8. |

---

## 11. SFP

Headers: `sfp_interface.h`, `sfp_fw_upgrade.h`  
CLI: `ossdn-test sfp`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1601** | `SFP_INIT_ERROR` | init fail | power daemon + I2C/UART as designed | Socket like OTDR/OCM if init uses it; cage empty → **1614**. |
| **1602** | `SFP_DEINIT_ERROR` | deinit | — | — |
| **1603–1609** | addr / input / page / check init | caller + module | — | Usage / insert SFP. |
| **1610–1611** | read / write | I2C to module | SFP present | — |
| **1612** | malloc | RAM | — | — |
| **1613** | `SFP_READ_TIMEOUT` | timeout | module | — |
| **1614** | `SFP_NOT_INSERTED` | no module | cage | Insert SFP. |
| **1615** | `SFP_POWERED_OFF` | powered off | daemon / expander | Power on. |
| **1616** | `SFP_NACK_ERROR` | NACK | I2C | Issue 8 / empty cage. |
| **1617** | `SFP_TONE_INIT_ERROR` | tone init | — | — |
| **1630–1636** | SFP FW upgrade | file + UART | FW file on unit | Not in bringup image. |
| **1640–1646, 1649** | lock / serial / file | upgrade path | `tty` + file | — |
| **1654–1656** | GPIO init/dir/write (SFP upgrade) | GPIO numbers | 512+N if that path is used | Same GPIO class as 1725. |

---

## 12. Power-management daemon (Unix socket)

Headers: `power_socket_client.h`, `power_management.h`  
CLI: `powermgt` · init of OTDR/OCM/SFP

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **1052** | `DEVICE_COMMUNICATION_ERROR` | socket I/O | `/tmp/powermgt_daemon` | Start daemon; do **not** `touch` the socket. |
| **1053** | `DEVICE_NULL_POINTER` | NULL | — | — |
| **1054** | `POWER_BUSY_ERROR` | daemon busy | — | Wait. |
| **1055** | `POWER_SOCKET_INIT_FAILED` | cannot connect | process running | `/etc/init.d/powermgt_daemon start`. |
| **1056** | `POWER_SOCKET_DEINIT_FAILED` | close fail | — | — |
| **1051** | `DEVICE_READ_TIMEOUT` | socket read timeout | daemon | **Also** OTDR_UNEXPECTED 1051 — context of the CLI line. |
| **2001** | `POWERMGT_INVALID_INPUT` | bad device | CLI | — |
| **2002–2003** | comm / timeout | daemon | socket | Start daemon. |
| **2007–2010** | ON / OFF / powering | **status**, not always error | — | Informational. |
| **2011** | `FREESCALE_FW_UPGRADE_INPROGRESS` | MCU upgrade | `/root/MCU/*.bin` | Wait. |
| **2012** | `POWERMGT_DEVICE_FAILED_TO_INITIALIZE` | device power init | daemon + rail | GPIO0 / expander. |

Init script: path is **`/etc/init.d/powermgt_daemon`** (underscore). **`enable` prints usage** — use **`start`**.

---

## 13. I2C protocol (Freescale frame — raw 27xx)

Header: `libraries/crc/src/i2c_uC_comm.c`  
Usually **remapped** to 1810/1813/1718/2751 before the CLI prints.

| Code | Name | Meaning | How CLI shows it | How to solve |
| --- | --- | --- | --- | --- |
| **2700** | `I2C_IDLE` | idle status | internal | — |
| **2701** | `I2C_IN_PROGRESS_ERROR` | MCU busy | timeout → 2715 | Wait / timeout config. |
| **2702** | `I2C_OK` | OK | 0 | — |
| **2703** | `I2C_PROTOCOL_ERROR` | illegal len/CRC on TX | write error | libmraa r6 frame. |
| **2704** | `I2C_NACK_ERROR` | protocol NACK byte | **2751** / **1813** after r2 | Issue 8. |
| **2705–2708** | arb / status timeout / skipped / unexpected | MCU | — | Electrical / MCU. |
| **2709** | `I2C_TIMEOUT` | poll timeout | 1810/read error | — |
| **2710** | `I2C_MRAA_WRITE_ERROR` | `mraa_i2c_write` fail | **1810** before r6 | libmraa **r6**. |
| **2711** | `I2C_MRAA_READ_ERROR` | read fail / `-1` in size_t | **1810** before r6 | r6 + `int` length in `i2c_uC_comm`. |
| **2712** | `I2C_CRC_MISMATCH_ERROR` | CRC | 1810 | MCU/noise. |
| **2713** | `I2C_SEQID_MISMATCH_ERROR` | sequence id | — | Retry. |
| **2714** | `I2C_INVALID_LENGTH_ERROR` | length | 1810 | r6 read ABI. |
| **2715** | `I2C_INPROGRESS_TIMEOUT` | in-progress too long | — | `/tmp/i2cInProgressTimeoutConfig`. |
| **2716** | `I2C_DATA_NOT_READY` | cache count 0 (FSL ver) | empty Freescale Ver | Retry `ossdn-test fslver`. |
| **2751** | `DEVICE_I2C_NACK_ERROR` | public NACK | fslslavechk / LED map | Issue 8. |

---

## 14. Hardware events / IO expander

Header: `HardwareEventCallback.h`  
CLI: `eventTest` · `IO_EXP2`

| Code | Name | Meaning | Depends on | How to solve |
| --- | --- | --- | --- | --- |
| **3000** | `HARDWARE_EVENT_REINIT_ERROR` | reinit | gpio + `/dev/pcf857x` | gpio **526/514** (r2 lib); pcf node still missing on this image. |
| **3001–3003** | lockfile open/remove/write | `/tmp` lock | filesystem | Permissions / disk. |
| open fail gpio14 | (not numeric) | `Can't open …/gpio14/value` | **gpio526** | Init r8. Issue 4. Do not `echo 14`. |

IO expander 0x27/0x26: failures often print as generic I2C / 1751-class or console `Failed to get the DATA from IO Expander` (no unique code). Needs `/dev/i2c-0` + ACK.

Serial transport extras: **1475/1476** serial init/deinit; **1375** busy; **1076** unknown; **1156–1158** switch UART.

---

## 15. Bringup “seen on the board” cheat sheet

What actually printed during issues 1–11, and the package that clears it:

| Printed | Code | Fix (APK / action) |
| --- | --- | --- |
| `productinfo error: 1201` | 1201 | `xmfh-init-script` r8 |
| `invalid GPIO 0/14/17` | kernel | init r8 GPIO 512+N |
| EEPROM Hardware Revision Failed | 2103 (maybe 2100/2104) | I2C image + libmraa r6; leftover = NACK |
| PwrMgtMCU Slave Device | 2251 → 2751 | libmraa r6 then issue 8 |
| Optical Switch Enable Failed | 1720 → 1786 | same |
| Failed to Initialize Error (LED) | 1801 → 1813 | same |
| LED brightness / enable | 1810 | libmraa **r7** + libledinterface r2 |
| BatteryAPIInit | 1701 → 1718 | same I2C stack |
| Boottime Productinfo (ADC) | 1740 → 1743 | same |
| OTDR Init / Power off | 1028 | powermgt-daemon **start** |
| OCMinit | 1253 | same daemon |
| `osaCalibration` | 1725 | libi2cinterface r2 |
| Firmware Ver empty | — | banner `: v` + `boottimeproductinfo` |

---

## 16. Numeric index (quick lookup)

| Range | Feature |
| --- | --- |
| 1024–1056 | OTDR + power socket (1051 dual-use) |
| 1076, 1156–1158, 1375–1377, 1475–1476 | serial / switch / socket busy |
| 1201 | productinfo file |
| 1234–1266 | OCM / CTM |
| 1501–1514 | OCC |
| 1601–1656 | SFP |
| 1701–1719 | battery |
| 1720–1728 | optical switch + GPIO 3/37 |
| 1740–1757 | ADC / diagnostics |
| 1771–1786 | generic I2C / DAC / OP NACK |
| 1801–1871 | LED / FSL LED context |
| 1850–1852 | FSL GPIO reset |
| 2001–2012 | powermgt API |
| 2100–2105 | EEPROM |
| 2200–2256 | Freescale MCU |
| 2300–2302 | OSA cal math/files |
| 2700–2716, 2751 | I2C protocol / NACK |
| 3000–3003 | hardware events |

---

**Related:** [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) (issues 1–11, six-part) · [empty-linkit-bringup.md](./empty-linkit-bringup.md) · [release/RELEASE.md](../release/RELEASE.md)
