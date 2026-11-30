# XMF-H OpenWrt — complete migration journey (KT / presentation)

[← Back to Main README](../README.md)

**Purpose:** one document to walk a knowledge-transfer session or a slide deck from **day one** to **today**.  
**Aim of the work:** the same XMF-H product behaviour as OpenWrt **15.05**, running on OpenWrt **v25.12.5**, changing only what the new system requires.  
**Date of this write-up:** 30 November 2026  
**Active tree:** `openwrt25.12.5_bringup` (OpenWrt lives in `linkit/`).  
**Legacy:** `openwrt15.05` — **read-only**. Never edited.

No product source was changed for this document.

**How to present:** each **phase** is a slide. Each **change table** is “what / why / effect / benefit”. Deep C diffs stay in [ossdn-test-source-changes.md](./ossdn-test-source-changes.md); this file is the **story**.

---

## 0. One-slide summary

| | 15.05 (legacy product) | 25.12.5 (now) |
| --- | --- | --- |
| OS | OpenWrt 15.05, **ipk**, **uClibc**, GCC **4.8**, kernel 3.x | OpenWrt **25.12.5** `r33051-f5dae5ece4`, **apk**, **musl**, GCC **14.3**, kernel **6.12.94** |
| Board | LinkIt Smart 7688 | Same hardware. Target `ramips` / `mt76x8` / `DEVICE_mediatek_linkit-smart-7688` |
| Console | UART | **ttyS2 57600** (not 115200) |
| Custom software | `mypackages` feed | Same feed, rebuilt. Bringup feed is **only** `linkit/mypackages` |
| Product CLI | `/bin/ossdn-test` | Same binary name; APK `ossdntest` (`=m`). **`ossdn_test.c` unchanged** |
| How we ship extras | baked into image | **Modules (`=m`)** so the image stays small; APKs installed after flash |

**Where we are:** phases **1–3 done**. Phase **4** in progress: boot init, USB stick, I2C kmods, power daemon. **Not** done: OTDR emulator (no musl sources), product web GUI, network (left reset).

**GitHub tags:** `v0.0.1` … `v0.0.4` on GitHub; `v0.0.5` command ready (init + USB). Repo: `amritpalsinghh/openwrt25.12.5_bringup`.

---

## 1. Why migrate (the problem)

The instrument runs on a **MediaTek LinkIt Smart 7688**. The shipping image was OpenWrt **15.05**: old compiler, old C library, old package format (`ipk`), old kernel.

That stack cannot be maintained: feeds, TLS, Wi-Fi, and GCC 4.8 are all end-of-life. OpenWrt **25.12.5** is the current long-lived line for this SoC.

**Constraint that shaped every step:** do **not** rewrite the product. Keep 15.05 command names, JSON, I2C addresses, boot order. Change C **only** when GCC 14 or musl refuse to compile. Do **not** invent replacements for binaries that have no source (`otdr_emu`, `xmfhwxx`).

**Benefit:** a maintainable OS with the same operator CLI and the same slaves, instead of a fork of the instrument software.

---

## 2. Ground rules (repeat on every slide)

1. Edit only the **bringup** tree. `openwrt15.05` is a museum.
2. One feed: `linkit/mypackages` via `src-link mypackages ../mypackages`. Never restore 15.05 `src-cpy` / `for-15.05`.
3. `=m` = APK (install later). `=y` = inside the squashfs. Libraries `=y` so `apk add ossdntest` finds `.so` files.
4. Do not rebuild or flash firmware unless asked. Do not commit unless asked.
5. Classify a board error before touching C: **missing adapter** / **missing chip** / **missing daemon** / **missing file** / **blocked binary**.
6. Network / Wi-Fi was tried, then **reset**. It is a separate track.

---

## 3. Trees (do not mix)

| Role | Path | Use |
| --- | --- | --- |
| **Work** | `openwrt25.12.5_bringup/` | GitHub bringup. OpenWrt in `linkit/`. Apps in `linkit/mypackages/application/` |
| **Reference (completed feed)** | `openwrt25_12_5/` | 15.05→25.12.5 **compile** of 26 APKs. Copy packages **from here**, not `.config` |
| **Legacy** | `openwrt15.05/` | Read-only product behaviour |
| Docs | `docs/` and `openwrt25_12_5/docs/` | Always both copies |

Bringup applications today: `helloworld`, `hellocpp`, `ossdn-test`, `xmfh-init-script`, `powermgt-daemon`.

---

## 4. Phase 1 — OpenWrt 25.12.5 setup (tags `v0.0.1`, `v0.0.2`)

**Story:** get a vanilla 25.12.5 tree that can build for LinkIt, before any product code.

### What we did

- Host Ubuntu; clone / `scripts/initial_setup.sh`.
- OpenWrt vendored as `linkit/` (no nested `.git`).
- Target: LinkIt Smart 7688, image size cap **32448 KiB**.
- Feeds **pinned** (packages, luci, …) plus `src-link mypackages ../mypackages`.
- Git **ignores** `bin/`, `build_dir/`, `dl/`, `staging_dir/`, `feeds/` (those are rebuildable). **Tracks** OpenWrt source and `.config`.

### Code / config that mattered

```text
# linkit/feeds.conf (last line)
src-link mypackages ../mypackages
```

Board in `linkit/.config`: `DEVICE_mediatek_linkit-smart-7688` (not 15.05 `LinkIt7688`).

### Effect / output

- Tree can run `make` (when asked). No `ossdn-test` yet.
- Console fact locked: **ttyS2 57600**.

### Benefit

A **repeatable** 25.12.5 base. Later packages plug into a known-good OpenWrt, not a mixed 15.05 feeds.conf.

**Detail:** [initial_setup.md](./initial_setup.md), [migration.md](./migration.md).

---

## 5. Phase 2 — helloworld and hellocpp (tag `v0.0.3`)

**Story:** prove the **custom feed** and **APK vs image** workflow with two tiny programs before touching the product CLI.

### What we did

| Package | Language | Device path | Config |
| --- | --- | --- | --- |
| `helloworld` | C | `/usr/bin/helloworld` | `=m` (APK) |
| `hellocpp` | C++ | `/usr/bin/hellocpp` | `=m` (APK); needs `+libstdcpp` |

They live under `linkit/mypackages/application/` (moved off a `migrations/` folder so the feed still finds them).

### Code changed (examples)

| File | 15.05 / first try | 25.12.5 | Reason |
| --- | --- | --- | --- |
| helloworld Makefile | `Configure-with-linux-headers` | omitted | Not a kernel module; that flag broke userspace |
| hellocpp Makefile | `CXXLAGS` (typo) | `CXXFLAGS` | C++ flags never applied |
| Package Makefile pattern | 15.05 `PKG_BUILD_DIR` override | omitted; add `PKG_LICENSE`; empty `Build/Configure`; pass `TARGET_CC` / `CFLAGS` | OpenWrt 25 package.mk |

Shared helper:

```make
# linkit/mypackages/gcc14-legacy.mk
GCC14_LEGACY_CFLAGS:=-Wno-implicit-function-declaration -Wno-int-conversion \
  -Wno-incompatible-pointer-types -Wno-return-mismatch
```

Used later by product libraries so GCC 14 warnings that were silent on GCC 4.8 do not stop the build **without** rewriting logic.

### Effect / output

- Image size around **5.7 MB** for the minimal bring-up image (hellos as modules, not baked in).
- `apk add helloworld-*.apk` / `hellocpp-*.apk` runs the programs on the board.

### Benefit

A **template**: every later XMF package follows the same Makefile shape. Team can add a package without rediscovering OpenWrt 25 rules.

**Detail:** [helloworld_hellocpp.md](./helloworld_hellocpp.md).

---

## 6. Phase 3 — ossdn-test enable (tag `v0.0.4`)

**Story:** the 15.05 product CLI must **start on musl**. That is “layer 1”. It is **not** yet full instrument behaviour.

| Item | Value |
| --- | --- |
| Package dir | `linkit/mypackages/application/ossdn-test` |
| OpenWrt name | `ossdntest` |
| On device | `/bin/ossdn-test` |
| Config | `CONFIG_PACKAGE_ossdntest=m` |
| Libraries in image | `libmraa=y` (packages feed 2.2.0) + XMF libs `=y` (`liblog-maker`, `libotdrinterface`, `libocminterface`, `libi2cinterface`, `libledinterface`, `libbatterymanagement`, `libhweventcallback`) |

### 6.1 First fact — `ossdn_test.c` was not changed

The CLI already was portable C. Failures came from **libraries** (headers, logger globals, prototypes) and from **OpenWrt package Makefiles**.

**Benefit:** operators keep the same commands (`productinfo`, `powermgt`, `batterymanagement`, …). No retraining of the CLI.

### 6.2 Why 15.05 C fails on 25.12.5

| | 15.05 | 25.12.5 |
| --- | --- | --- |
| Tentative globals in headers | `-fcommon` merges them | `-fno-common` → **multiple definition** |
| Missing prototypes | warning / implicit `int` | **error** |
| `pthread_t x = -1` | signed-ish | **unsigned** → error |
| `<termio.h>` | uClibc has it | musl **does not** |

### 6.3 Library source changes (problem → change → effect)

Full file list: [ossdn-test-source-changes.md](./ossdn-test-source-changes.md).

#### A. `termio.h` → `termios.h`

- **Where:** `transport/serial`, `socket`, `powermgtsocket` headers.
- **Reason:** musl has no System V `termio.h`. Code already used POSIX `termios`.
- **Effect:** compile proceeds; baud / UART behaviour unchanged.
- **Benefit:** serial OTDR/OCM paths can exist on musl.

#### B. `pthread_t … = -1` → `= 0`

- **Where:** `ocm_interface.c` (`OCMReset`), `sfp_interface.c` (`SFPPower`).
- **Reason:** GCC 14 / musl: `pthread_t` is unsigned.
- **Effect:** “no thread yet” is `0`, same as other files in the tree.
- **Benefit:** OCM/SFP reset threads compile; logic unchanged.

#### C. Logger globals: `extern` in header, define once in `.c`

- **Where:** `logMgr.h` / `logMgr.c`.
- **15.05:** `LogLevel _logLevel = LOG_LEVEL_INFO;` **in the header** (every `.c` got a copy).
- **25.12.5:** `extern` in `.h`; one definition in `logMgr.c`.
- **Effect:** linker no longer reports `multiple definition of '_logLevel'`.
- **Benefit:** all instrument logs still default to `LOG_LEVEL_INFO`.

#### D. `#include "logMgr.h"` in `socket_client.c`

- **Reason:** GCC 14 forbids implicit `LOG_ERR`.
- **Effect:** OTDR emu Unix-socket client compiles.
- **Benefit:** same socket path `/tmp/ii_vi_otdr_emu` when emu exists later.

#### E. Prototype `int SFPInterfaceInit(void);` in `otdr_interface.c`

- **Reason:** 15.05 had `sfp_interface.h` **commented out** (mraa include cycle). GCC 4.8 allowed implicit declaration.
- **Change:** prototype only; still no include (avoids cycle).
- **Effect:** OTDR init still calls SFP init in `libi2cinterface` at **load** time.
- **Benefit:** no header cycle, GCC 14 happy.

#### F. `<sys/select.h>` and `<sys/time.h>` in `sfp_fw_upgrade.c`

- **Reason:** musl does not leak `select` / `struct timeval` from `termios.h`.
- **Effect:** SFP firmware helper compiles (do **not** run `sfp_fw` unless you mean to write firmware).

Libraries with **no** `.c`/`.h` diff vs 15.05: HwEventCallback, ledinterface, batterymanagement, crc, common, powermanagement, freescaleinterface.

### 6.4 Build plumbing (not product C)

| Makefile change | Reason | Effect |
| --- | --- | --- |
| No `PKG_BUILD_DIR` override | OpenWrt 25 owns the build dir | Packages compile under `build_dir/` |
| `Build/InstallDev` on libs | Staging headers/libs for dependents | `ossdn-test` finds `mraa` / `logMgr` |
| Inner `$(CC) $(CFLAGS) $(LDFLAGS)` | Cross gcc, not host gcc | musl `ld-musl-mipsel.so.1` on device |
| `libwebsockets` 15.05 Makefile **renamed** `.disabled` | Packages feed already has 4.4.1 | No duplicate library clash |

### 6.5 Effect / output of phase 3

On the board after `apk add ossdntest-*.apk`:

```text
file /bin/ossdn-test
# MIPS, interpreter ld-musl-mipsel.so.1   (not ld-uClibc)

ossdn-test
# prints usage banner — CLI works
```

`productinfo` without a cache file:

```text
productinfo error: 1201
and msg:
```

That is **expected** (same as 15.05 if `/tmp/product_info.json` is missing). Not a failed port.

### Benefit

The product test program **runs on the new OS**. Hardware commands can be tried; failures are now **environment**, not “binary will not start”.

**Install:** [ossdn-test-install.md](./ossdn-test-install.md) · **Build:** [ossdn-test.md](./ossdn-test.md).

---

## 7. Phase 4 — companions so slaves actually answer

**Story:** on 15.05, `ossdn-test` is not a product by itself. Boot init **calls** it, GPIO is exported, a **power daemon** owns `/tmp/powermgt_daemon`, I2C is a kernel module. Bringup adds those pieces **one at a time**.

Network / `wifiwait.sh` / `imageflash.sh` stay **off** (user reset the stack; imageflash writes U-Boot/golden).

### 7.1 `xmfh-init-script` — auto productinfo after reboot

**Problem:** `/tmp` is tmpfs. `productinfo` only **reads** `/tmp/product_info.json`. 15.05 init **writes** it via `boottimeproductinfo`. Without init → **1201** every boot.

**15.05 trap:** `test -x /etc/init.d/otdr_emu.sh || exit 0` runs **before** productinfo. `otdr_emu` is **blocked** on musl. Copying the 15.05 script unchanged would **never** create the JSON.

**Change (bringup script):** skip missing emu / gauge / wifiwait / imageflash; **do not exit**. Always seed JSON + `boottimeproductinfo`. `START=99`, `CONFIG_PACKAGE_xmfh-init-script=m`.

**Effect:** after install + enable + reboot, `productinfo` is **not** 1201. Keys may still be `""` until I2C/daemon exist.

**Benefit:** same operator habit as 15.05 — reboot, then read product info — without waiting for emu sources.

#### r1 mistake → r2 (do not put helpers in `/etc/init.d`)

**Problem:** r1 installed `wifiwait.sh` and `imageflash.sh` into `/etc/init.d/`. OpenWrt `apk` **starts every** init.d file. Those scripts are not `rc.common`, so `start` ran the **whole file**: U-Boot/golden `rm`, Wi-Fi delay.

**Change (r2):** only `xmfh-init-script` in `/etc/init.d/`. Helpers live in `/usr/lib/xmfh/`. Init **does not** call them.

**Effect:** `apk add` no longer prints `*****UBoot and GoldenImage*****` or “Broadcast of WiFi delayed”.

**Benefit:** installing an APK cannot accidentally flash golden or enable Wi-Fi.

#### r3 — GPIO export visible + GPIO 2

**Problem:** `eventTest` → `Can't open /sys/class/gpio/gpio14/value`. Init swallowed `export` errors (`2>/dev/null`). GPIO **2** (I2C interrupt) was never exported.

**Change:** `gpio_setup` helper; export **0** (slave enable pulse), **14** (power button), **17**, **2**; print failures on console.

**Effect:** if kernel 6.12 refuses a line, the console **says so**. If export works, `eventTest` can open gpio14 (full events still need `/dev/pcf857x` later).

**Benefit:** GPIO is debuggable instead of silently missing.

APK: `xmfh-init-script-1.0.0-r3.apk`.

### 7.2 USB kmods — APKs on a pendrive when SSH is down

**Problem:** CLI is `=m`; the board may have no SSH. Need a FAT32 stick.

**Change in `.config`:**

```
CONFIG_PACKAGE_kmod-usb-core=y
CONFIG_PACKAGE_kmod-usb-storage=y
CONFIG_PACKAGE_kmod-scsi-core=y
CONFIG_PACKAGE_kmod-fs-vfat=y
```

**Effect:** **next sysupgrade** can `mount /dev/sda1` and `apk --network=no add --allow-untrusted …`. Not on a board flashed **before** this selection.

**Benefit:** field install without network. U-Boot USB remains **firmware only**, not APKs.

### 7.3 I2C kmods — why battery/LED/diag all failed together

Packed unit with slaves attached still showed:

| Command | Code | Meaning |
| --- | --- | --- |
| `productinfo` | empty keys, not 1201 | File exists; slaves never filled it |
| `batterymanagement` | **1701** | `mraa_i2c_init(0)` NULL |
| `diagdata` | **1751** | same |
| `mirror` | **1801** then **1871** | LED init NULL, then Freescale init NULL |
| `powermgt` | **1028** | OTDR init also needs power **socket** |
| `osa_cal` | **1253** | OCM init: UART **and** power socket |
| `eventTest` | gpio14 | sysfs not exported |

**Cause (I2C):** 15.05 used `kmod-i2c-ralink`. On mt76x8 25.12.5 the driver is **`kmod-i2c-mt7628`**. Bringup image had both **not set** → no `/dev/i2c-0`.

**Change:**

```
CONFIG_PACKAGE_kmod-i2c-core=y
CONFIG_PACKAGE_kmod-i2c-mt7628=y
```

Kernel options `CONFIG_I2C=m`, `CONFIG_I2C_CHARDEV=m`, `CONFIG_I2C_MT7621=m`. APKs (kernel **6.12.94**):

```
linkit/bin/targets/ramips/mt76x8/packages/kmod-i2c-core-6.12.94-r1.apk
linkit/bin/targets/ramips/mt76x8/packages/kmod-i2c-mt7628-6.12.94-r1.apk
```

**Effect (after `apk add` on a matching kernel):** `/dev/i2c-0` exists; 1701/1751/1801 can go away; Hardware Rev / Serial can fill.

**Benefit:** one kernel adapter unblocks **all** I2C slaves (EEPROM, Freescale 0x21, LED, battery, diag ADC). Not seven separate C bugs.

**If apk rejects the kmod:** running image is not this kernel → **sysupgrade** (not done unless asked).

### 7.4 `powermgt-daemon` — 1028 / 1253

**Cause:** `OtdrInterfaceInit` / `OcmInterfaceInit` connect Unix socket **`/tmp/powermgt_daemon`**. No daemon → **1028** / **1253** even if UART `ttyS0`/`ttyS1` exist.

**Change:** copy already-migrated package from `openwrt25_12_5/mypackages/application/powermgt-daemon` into `linkit/mypackages`. `CONFIG_PACKAGE_powermgt-daemon=m`. APK built.

**Effect:** after install + start, `/tmp/powermgt_daemon` exists; `ossdn-test powermgt` can reach the menu; Freescale version in JSON can fill.

**Benefit:** OTDR/OCM **power** path matches 15.05 without rewriting `ossdn_test.c`.

### 7.5 Intentionally not done in phase 4

| Item | Why | Effect if skipped |
| --- | --- | --- |
| `otdr_emu` | uClibc binary, **no C sources** | OTDR scan / emu JSON keys; Unix socket `/tmp/ii_vi_otdr_emu` |
| `xmfhwxx` | same | boot daemon missing |
| `gaugeSet` | not copied yet | 15.05 `enable4` skipped; battery **CLI** can still work over I2C |
| `/dev/pcf857x` | 15.05 custom node | full `eventTest` after GPIO |
| Product web (`custom/` + `test.py`) | not in GitHub webui snapshot | LuCI / CGI MCU upgrade later |
| Wi-Fi / SSH | left reset | use UART **ttyS2 57600** |

---

## 8. Makefile pattern (every mypackage)

Applied once in the **completed** tree `openwrt25_12_5` (26 APKs); replayed in bringup **only** for packages we actually added.

| Rule | Why | Benefit |
| --- | --- | --- |
| `PKG_LICENSE` | apk metadata | Packages install |
| Empty `Build/Configure` unless autoconf | 15.05 leftover configure broke | Predictable compile |
| Pass `TARGET_CC` / `CFLAGS` / `LDFLAGS` + `GCC14_LEGACY_CFLAGS` | Cross musl, GCC 14 | Binary is musl, not host |
| Libs: `Build/InstallDev` | Staging for dependents | `ossdn-test` links |
| Inner make uses `$(CC)` not `gcc` | Avoid host compiler | Correct ABI |
| C++: `+libstdcpp` | libstdc++ not pulled otherwise | hellocpp runs |

**Benefit:** new packages are mechanical. Reviewers look for this checklist, not a new design each time.

---

## 9. Runtime troubleshooting journey (what the board taught us)

Do not treat these as compile failures.

| # | Symptom | Root cause | Fix | Output when fixed |
| --- | --- | --- | --- | --- |
| 1 | `productinfo` **1201**, empty `msg:` | No `/tmp/product_info.json` | Init seeds + `boottimeproductinfo` | JSON file exists after reboot |
| 2 | `apk add` runs U-Boot/golden and Wi-Fi delay | Helpers in `/etc/init.d` | r2 → `/usr/lib/xmfh/` | Install is quiet |
| 3 | Empty JSON keys; 1701/1751/1801; 1028; gpio14 | No `/dev/i2c-0`; no power socket; GPIO export hidden | I2C kmods + daemon APK + init r3 | See [slave doc](./ossdn-test-slave-peripherals.md) |

**Host-only lessons**

| Symptom | Cause | Fix |
| --- | --- | --- |
| `libdeflate-gzip: No such file` | `staging_dir` gitignored; no host tools | `make tools/install` then `toolchain/install` |
| `Ignoring feed packages` / `No feed for libmraa` | only `feeds update mypackages` | `feeds update packages` then `feeds install libmraa` |
| tools/toolchain **reset `.config`** | known OpenWrt side effect | restore `ossdntest=m` / libs `=y` / init `=m` |

**Benefit:** the team debugs **layers** (file → bus → daemon → blocked blob) instead of editing `ossdn_test.c` for every error code.

---

## 10. Git tags (milestones you can show)

| Tag | Date | Meaning |
| --- | --- | --- |
| `v0.0.1` | 21 Nov 2026 | Migration start |
| `v0.0.2` | 22 Nov 2026 | OpenWrt 25.12.5 bring-up (setup only) |
| `v0.0.3` | 22 Nov 2026 | helloworld + hellocpp modules |
| `v0.0.4` | 23 Nov 2026 | ossdn-test as add-on |
| `v0.0.5` | 26 Nov 2026 | init + USB (command ready; commit before push) |

Commands: [github-tags.md](./github-tags.md). Annotated tags only (`git tag -a`).

---

## 11. What “success” looks like (demo script)

UART **ttyS2 57600**. Packed XMF-H.

1. `ldd /bin/ossdn-test` — musl, XMF `.so` found.  
2. `ossdn-test` — usage banner.  
3. After init r3: `ls /tmp/product_info.json` — exists (not 1201).  
4. After I2C APKs: `ls /dev/i2c-0`; `ossdn-test batterymanagement 1 3` — not 1701.  
5. After power daemon: `ls /tmp/powermgt_daemon`; `ossdn-test powermgt` — menu, not 1028.  
6. `ossdn-test boottimeproductinfo` then `productinfo` — Hardware Rev / Serial / Freescale can fill. OTDR emu keys may stay `""`.

**Do not demo:** `otdr_fw`, `ocm_fw`, `sfp_fw`, `fslrst` (writes firmware / MCU reset).

---

## 12. Benefits of this journey (close the presentation here)

1. **OS upgrade without rewriting the instrument CLI** — `ossdn_test.c` untouched.  
2. **Small, installable pieces** — `=m` APKs; image stays lean; field update via USB/SSH.  
3. **Safe boot** — init does not exit on missing emu; does not auto-flash golden; does not force Wi-Fi.  
4. **Honest blockers** — emu / `xmfhwxx` wait on **original sources**, not fake musl binaries.  
5. **Repeatable engineering** — Makefile pattern, gcc14-legacy, feeds pin, tags, troubleshooting log.  
6. **Same hardware map** — I2C bus 0, Freescale 0x21, UART ttyS0/S1, console ttyS2, GPIO 0/14/17.  
7. **KT-friendly** — each failure maps to adapter / chip / daemon / file, so the next engineer does not re-port C.

---

## 13. Still open (honest backlog)

| Item | Status |
| --- | --- |
| Install I2C + init r3 + powermgt APKs on the **running** packed unit | **Next on the board** |
| Sysupgrade with USB+I2C `=y` if kmod apk does not match kernel | When asked |
| `gaugeSet` / flashers / firmware-files | Not copied into bringup yet |
| `otdr_emu` / `xmfhwxx` musl rebuild | **Blocked** — need sources |
| Product web GUI + `test.py` (python3) | Optional later |
| Wi-Fi / `apcli0` DHCP / SSH | Left reset |
| `libmraa-python3` | Not selected |

---

## 14. Document map (if someone asks “where is the detail?”)

| Question | Document |
| --- | --- |
| This journey (KT) | **this file** |
| Phase discussion | [project-phases.md](./project-phases.md) |
| Setup | [initial_setup.md](./initial_setup.md) |
| Hello packages | [helloworld_hellocpp.md](./helloworld_hellocpp.md) |
| CLI build/run | [ossdn-test.md](./ossdn-test.md) |
| Every `.c`/`.h` vs 15.05 | [ossdn-test-source-changes.md](./ossdn-test-source-changes.md) |
| What tests can pass | [ossdn-test-testplan.md](./ossdn-test-testplan.md) |
| Issue 1–3 log | [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) |
| Slave 1701/1028/gpio | [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md) |
| APK on device | [ossdn-test-install.md](./ossdn-test-install.md) |
| Why old websocket Makefile is disabled | [libwebsockets-disabled.md](./libwebsockets-disabled.md) |
| Tags | [github-tags.md](./github-tags.md) |
| Session memory | [CURSOR_UNDERSTANDING.md](./CURSOR_UNDERSTANDING.md) |

---

**OpenWrt:** v25.12.5 · **Board:** MediaTek LinkIt Smart 7688 · **Product:** XMF-H  
**Rule of thumb:** keep 15.05 behaviour; change only musl, GCC 14, apk, and kernel 6.12 plumbing.
