> **Binaries live in** `openwrt25.12.5_bringup/release/` (`firmware/`, `apk/`, `kmod/`, `optional/`, `patches/`). This file is a copy of `release/RELEASE.md` for the docs index.

# Release bundle — empty LinkIt to current bringup stage

**Date:** 2 December 2026  
**Milestone:** issues **1–11** (`v0.0.8` command in [docs/github-tags.md](../docs/github-tags.md))  
**Tree:** `openwrt25.12.5_bringup`  
**Folder:** `openwrt25.12.5_bringup/release/`  
**OpenWrt:** v25.12.5 · kernel **6.12.94** · **apk** · musl · LinkIt Smart 7688 (`mipsel_24kc`)

This directory is a **copy of the latest binaries** a developer needs on USB/SCP. It is **not** a replacement for the source tree. Full replay (console, `sysupgrade`, precautions): [docs/empty-linkit-bringup.md](../docs/empty-linkit-bringup.md). Checksums: [SHA256SUMS](./SHA256SUMS).

Paths below are relative to `openwrt25.12.5_bringup/` unless noted.

---

## 1. Layout

```text
release/
├── RELEASE.md          ← this file
├── SHA256SUMS
├── firmware/           ← flash this on an empty / wrong-kernel board
├── apk/                ← install after Linux boots (required overlay)
├── kmod/               ← only if this kernel is already running but I2C/USB missing
├── optional/           ← hellos; =y libs if squashfs is older than this feed
└── patches/            ← libmraa 040/041 (feeds/ is gitignored; rebuild r6)
```

Copy `firmware/` + `apk/` to a FAT32 stick (lab folder name `GPIO/` is fine). `kmod/` and `optional/` only when the table below says so.

---

## 2. What works with which files

Install **top to bottom**. Later APKs overlay `=y` copies that were baked into squashfs on 30 Nov.

| You want this on the board | Flash / install these | Then run |
| --- | --- | --- |
| Linux 6.12.94, USB stick, I2C kmods in image | `firmware/*.bin` | `sysupgrade -n`; console **ttyS2 57600** |
| `/bin/ossdn-test` usage banner | `apk/ossdntest-*.apk` | `ossdn-test` |
| GPIO 512+N, `/tmp/product_info.json`, banner `: v25.12.5` | `apk/xmfh-init-script-1.0.0-r8.apk` | `/etc/init.d/xmfh-init-script start` |
| `/tmp/powermgt_daemon`, OTDR power-off (no **1028**) | `apk/powermgt-daemon-1.0.0-r1.apk` | `/etc/init.d/powermgt_daemon start` |
| mraa opens `/dev/i2c-0` without `/dev/mem` (no **2251/1801/1701**) | `apk/libmraa-2.2.0-r6.apk` | `ossdn-test hwrev` / LED / battery |
| LED enable + brightness (no **1810**) | `libmraa` r6 **and** `apk/libledinterface-1.0-r2.apk` | `ossdn-test led 1` |
| `osa_cal` GPIO 37/3 as 549/515 (no **1725**) | `apk/libi2cinterface-1.0-r2.apk` | `ossdn-test osa_cal` |
| `eventTest` gpio14 as **526** | `apk/libhweventcallback-1.0-r2.apk` | `ossdn-test eventTest` |
| OTDR UART switch gpio17 as **529** | `apk/libotdrinterface-1.0-r2.apk` | OTDR init / `power_off_otdr` |
| `productinfo` Firmware Ver filled | init **r8** + `grep ': v' /etc/banner` + `boottimeproductinfo` | `ossdn-test productinfo` |
| `helloworld` / `hellocpp` | `optional/helloworld-*.apk` `optional/hellocpp-*.apk` | `helloworld` `hellocpp` |
| `/dev/i2c-0` on an **old** 6.12.94 image | `kmod/kmod-i2c-*.apk` (must match kernel) | `ls /dev/i2c-0` |
| USB stick mount on an **old** 6.12.94 image | `kmod/kmod-usb-storage` `kmod-scsi-core` `kmod-fs-vfat` | `mount /dev/sda1 /mnt/usb` |

**Still not in this bundle (blocked / not implemented):** `otdr_emu`, `gaugeSet`, `xmfhwxx`. **OTDR Emulator Ver** stays empty. Issue **8** slave NACK is electrical, not a missing file here.

---

## 3. File map — firmware

| Release file | Copied from (build output) | Source in tree | Used for |
| --- | --- | --- | --- |
| `firmware/openwrt-ramips-mt76x8-mediatek_linkit-smart-7688-squashfs-sysupgrade.bin` | `linkit/bin/targets/ramips/mt76x8/` (built 30 Nov 2026) | `linkit/` OpenWrt v25.12.5 + `linkit/.config` (`DEVICE_mediatek_linkit-smart-7688`, USB + I2C kmods `=y`, XMF libs `=y`, `ossdntest=m`) | Empty board / kernel mismatch: `sysupgrade -n`. Puts musl, apk, USB/I2C kmods, `libmraa` (older than r6) and XMF `.so` (older than r2) in squashfs. **Does not** put `/bin/ossdn-test`. Overlay `apk/` after boot. |

U-Boot USB can load this `.bin` (rename `sysupgrade.bin` if needed). U-Boot **cannot** install APKs.

---

## 4. File map — required APKs (`apk/`)

`=m` packages are not in squashfs. `=y` packages **are** in squashfs but these APKs are **newer** — always `--force-reinstall`.

| Release file | Copied from | Source in tree | What it contains / why | What works after install |
| --- | --- | --- | --- | --- |
| `ossdntest-1.0.0-r1.apk` | `linkit/bin/packages/mipsel_24kc/mypackages/` | `linkit/mypackages/application/ossdn-test/` (`ossdn_test.c` **unchanged**) | `/bin/ossdn-test` | CLI usage; all `ossdn-test …` commands exist |
| `xmfh-init-script-1.0.0-r8.apk` | same `mypackages/` | `linkit/mypackages/application/xmfh-init-script/` (`files/xmfh-boot`, `files/banner`, wrapper `files/xmfh-init-script`) | `/etc/init.d/xmfh-init-script` → `/usr/lib/xmfh/xmfh-boot`; banner snippet; GPIO **512+N**; wait for power socket; append `: v25.12.5` | Issues **1, 2, 4, 5, 6, 11**: JSON after boot, no imageflash, valid GPIO, Firmware Ver |
| `powermgt-daemon-1.0.0-r1.apk` | same | `linkit/mypackages/application/powermgt-daemon/` (`files/src`, `files/config/powermgt_daemon`) | `/bin/powermgt-daemon`, `/etc/init.d/powermgt_daemon` (underscore, **not** rc.common), `/etc/pwrmgt_daemonstchk` | Issue **6**: socket `/tmp/powermgt_daemon`; **1028** gone; OCM/OTDR init can succeed |
| `libmraa-2.2.0-r6.apk` | `linkit/bin/packages/mipsel_24kc/packages/` | packages feed `libmraa` 2.2.0 + `linkit/feeds/packages/libs/libmraa/patches/040-*.patch` `041-*.patch` (copies in `release/patches/`) | `libmraa.so`: mmap `/dev/mem` non-fatal; raw I2C `write()`; read 0 on error | Issues **7, 9**: I2C bus opens; LED brightness write path |
| `libledinterface-1.0-r2.apk` | `mypackages/` | `linkit/mypackages/libraries/ledinterface/` + `libraries/crc/src/i2c_uC_comm.c` | LED 100 kHz, re-set 0x21, retry enable 5× | Issue **9**: `ossdn-test led 1` enable/brightness (with libmraa r6) |
| `libi2cinterface-1.0-r2.apk` | `mypackages/` | `linkit/mypackages/libraries/i2cinterface/files/src/common_i2c_operation.c` (`OPSWGPIOWrite` → `mraa_gpio_init_raw`) | Optical-switch GPIO 3/37 → **515/549** | Issue **10**: `osa_cal` past **1725**; also EEPROM/productinfo writer in this lib |
| `libhweventcallback-1.0-r2.apk` | `mypackages/` | `linkit/mypackages/libraries/hweventcallback/` | gpio **526** / **514** | Issue **4** for `eventTest` |
| `libotdrinterface-1.0-r2.apk` | `mypackages/` | `linkit/mypackages/libraries/otdrinterface/` | gpio **529** UART switch | OTDR UART vs socket path |

---

## 5. File map — kmods (`kmod/`)

Use **only** on kernel **6.12.94** from this tree. If `apk` refuses the version, flash `firmware/` instead. Prefer a sysupgrade that already has these `=y`.

| Release file | Copied from | Source / `.config` | Used for |
| --- | --- | --- | --- |
| `kmod-i2c-core-6.12.94-r1.apk` | `linkit/bin/targets/ramips/mt76x8/packages/` | `CONFIG_PACKAGE_kmod-i2c-core=y` | `/dev/i2c-0` adapter core |
| `kmod-i2c-mt7628-6.12.94-r1.apk` | same | `CONFIG_PACKAGE_kmod-i2c-mt7628=y` (15.05 used `kmod-i2c-ralink`) | MT7688 I2C controller |
| `kmod-usb-core-6.12.94-r1.apk` | same | `CONFIG_PACKAGE_kmod-usb-core=y` | USB host |
| `kmod-usb-storage-6.12.94-r1.apk` | same | `CONFIG_PACKAGE_kmod-usb-storage=y` | mass storage |
| `kmod-scsi-core-6.12.94-r1.apk` | same | `CONFIG_PACKAGE_kmod-scsi-core=y` | `/dev/sd*` |
| `kmod-fs-vfat-6.12.94-r1.apk` | same | `CONFIG_PACKAGE_kmod-fs-vfat=y` | FAT32 stick (`mount /dev/sda1`) |

---

## 6. File map — optional (`optional/`)

These libs are **`=y` in `.config`**, so a current sysupgrade already has them. Keep APKs for an **older** overlay or a missing `.so`.

| Release file | Copied from | Source in tree | Used for |
| --- | --- | --- | --- |
| `liblog-maker-1.0-r1.apk` | `mypackages/` | `linkit/mypackages/libraries/log_maker/` | logging for CLI / daemon |
| `libocminterface-1.0-r1.apk` | `mypackages/` | `linkit/mypackages/libraries/ocminterface/` | OCM UART; `osa_cal` init; OCM Firmware Ver |
| `libbatterymanagement-1.0-r1.apk` | `mypackages/` | `linkit/mypackages/libraries/batterymanagement/` | `ossdn-test batterymanagement` |
| `helloworld-1.0.0-r1.apk` | `mypackages/` | `linkit/mypackages/application/helloworld/` | phase 2 smoke: `/usr/bin/helloworld` |
| `hellocpp-1.0.0-r1.apk` | `mypackages/` | `linkit/mypackages/application/hellocpp/` | phase 2 smoke: `/usr/bin/hellocpp` |

---

## 7. File map — patches (`patches/`)

`linkit/feeds/` is gitignored. These two files are the bringup deltas on packages-feed libmraa **2.2.0**. They are **already built into** `apk/libmraa-2.2.0-r6.apk`. Copy them back to `linkit/feeds/packages/libs/libmraa/patches/` only if you rebuild libmraa.

| Release file | Copied from | Used for |
| --- | --- | --- |
| `040-linkit-i2c-without-devmem.patch` | `linkit/feeds/packages/libs/libmraa/patches/` | Issue **7**: `mraa_i2c_init(0)` without `/dev/mem` |
| `041-i2c-raw-write-read-like-15.05.patch` | same | Issue **9**: raw I2C write (not SMBus block); read returns 0 on error |

---

## 8. Install commands (from this folder on a USB stick)

On the PC, copy `firmware/` (if flashing) and `apk/` onto the stick. On the board, after `mount /dev/sda1 /mnt/usb`:

```sh
# if the stick root is GPIO/ as in the lab:
cd /mnt/usb/GPIO/apk   # or wherever you copied release/apk

apk --network=no add --allow-untrusted ./ossdntest-1.0.0-r1.apk
apk --network=no add --allow-untrusted --force-reinstall \
  ./libmraa-2.2.0-r6.apk \
  ./libledinterface-1.0-r2.apk \
  ./libi2cinterface-1.0-r2.apk \
  ./libhweventcallback-1.0-r2.apk \
  ./libotdrinterface-1.0-r2.apk \
  ./xmfh-init-script-1.0.0-r8.apk \
  ./powermgt-daemon-1.0.0-r1.apk

/etc/init.d/powermgt_daemon start
/etc/init.d/xmfh-init-script enable
/etc/init.d/xmfh-init-script start

grep -q ': v' /etc/banner || cat /usr/lib/xmfh/banner >> /etc/banner
ossdn-test boottimeproductinfo
ossdn-test productinfo
ossdn-test led 1
ossdn-test osa_cal
```

Flash (Linux already running):

```sh
sysupgrade -n /mnt/usb/GPIO/firmware/openwrt-ramips-mt76x8-mediatek_linkit-smart-7688-squashfs-sysupgrade.bin
```

Then install `apk/` again (`=m` packages are not in the image; patched libs overlay squashfs).

---

## 9. Precautions (same as replay guide)

- Console **ttyS2 57600**. Do not flash golden. Do not delete `wan.device`.
- Do not `apk add` kmods onto a **different** kernel.
- `powermgt_daemon`: **`start`**, not `enable`.
- Do not create `/tmp/powermgt_daemon` by hand.
- `--allow-untrusted` and usually `--network=no`.
- `--force-reinstall` for every lib already in squashfs.
- `otdr_emu` / `xmfhwxx` are **not** in this release (no musl sources).

---

## 10. Related docs

| Doc | Use |
| --- | --- |
| [empty-linkit-bringup.md](../docs/empty-linkit-bringup.md) | Full empty-board replay |
| [ossdn-test-troubleshooting.md](../docs/ossdn-test-troubleshooting.md) | Why each APK exists (issues 1–11) |
| [ossdn-test-install.md](../docs/ossdn-test-install.md) | SCP / USB / U-Boot |
| [github-tags.md](../docs/github-tags.md) | `v0.0.8` annotated tag command |

---

**Rebuild note:** this firmware `.bin` is dated **30 Nov 2026**. APKs dated **2 Dec 2026** (r6/r2/r8) **must** be installed after flash. A later `make` in `linkit/` can replace files here; keep `RELEASE.md` in sync with `ls -l apk firmware`.
