# ossdn-test troubleshooting (one issue at a time)

[← Back to Main README](../README.md) · [Error codes (all)](./ossdn-test-error-codes.md) · [Daemons](./ossdn-test-daemons.md) · [Empty board replay](./empty-linkit-bringup.md) · [Build / run](./ossdn-test.md) · [Test plan](./ossdn-test-testplan.md) · [Source changes](./ossdn-test-source-changes.md) · [Slave / peripherals](./ossdn-test-slave-peripherals.md)

Living log of **runtime** `ossdn-test` problems on OpenWrt v25.12.5 bringup. Each issue uses the same six parts: **symptom → what the issue is → why it happened → what we changed (and why) → actions (install / rebuild) → what should be good after the change**.

This is **not** the GCC 14 / musl compile list. Those edits are in [ossdn-test-source-changes.md](./ossdn-test-source-changes.md). `ossdn_test.c` itself was **not** changed for any of these issues.

**Tree:** `openwrt25.12.5_bringup`  
**Device binary:** `/bin/ossdn-test` (APK `ossdntest`, `=m`)  
**Backup of this file before the 2 December 2026 rewrite:** `ossdn-test-troubleshooting.md.bak-2026-12-02`

| Issue | Short name | Status |
| --- | --- | --- |
| [1](#issue-1--productinfo-error-1201-empty-msg-and-no-auto-file-after-reboot) | `productinfo` **1201** (missing JSON) | resolved by `xmfh-init-script` |
| [2](#issue-2--apk-add-xmfh-init-script-runs-ubootgolden-rm-and-starts-wi-fi-delay) | apk ran `imageflash` / `wifiwait` | fixed in init **r2** |
| [3](#issue-3--packed-unit-empty-product-json-and-slave-init-errors-1701--1751--1801--1028--1253--gpio14) | packed-unit slave inits | classified; later issues implement the pieces |
| [4](#issue-4--kernel-612-gpio-sysfs-uses-chip-base-512-invalid-gpio-01417) | `invalid GPIO 0/14/17` | GPIO **512+N** (r4 logic, r5 packaging) |
| [5](#issue-5--apk-left-r4-as-apk-new-live-init-script-still-exports-gpio-01417) | apk `.apk-new` | fixed in init **r5** |
| [6](#issue-6--gpio-512-works-remaining-codes-are-i2c-mraa--missing-power-daemon) | GPIO OK; I2C + daemon | init **r6** + `powermgt-daemon` |
| [7](#issue-7--devi2c-0-exists-but-mraa_i2c_init0-is-still-null-no-devmem) | mraa needs `/dev/mem` | libmraa **r5** patch 040 |
| [8](#issue-8--libmraa-opens-i2c-every-slave-nacks-2751--1786--1813--1718--1743) | bus open, all slaves NACK | classified; gpio512 / pinmux |
| [9](#issue-9--ossdn-test-led-onoff-works-brightness-fails-with-1810) | LED brightness **1810** | first fix r6 `write()`; board still 1810 → issue 12 |
| [10](#issue-10--ossdn-test-osa_cal-inits-ok-then-osacalibration-fails-1725) | OSA cal **1725** | libi2cinterface **r2** (`mraa_gpio_init_raw` 512+N) |
| [11](#issue-11--ossdn-test-productinfo-json-present-but-version-keys-empty) | productinfo incomplete | init **r8** (`/etc/banner` `: v` + re-run writer) |
| [12](#issue-12--ossdn-test-led-1-still-1810-on-enable-and-every-brightness) | LED **1810** after r6 (all colours) | libmraa **r7** `I2C_RDWR` like 15.05 |

---

## Issue 1 — `productinfo` error 1201 (empty `msg:`) and no auto file after reboot

**Status:** resolved on bringup by installing **`xmfh-init-script`**.  
**Date:** 24 November 2026  
**`ossdn_test.c`:** not changed.

### 1.1 Symptom

```
ossdn-test productinfo
productinfo error: 1201
and msg:
```

After a reboot the same command failed again even if `boottimeproductinfo` had been run by hand earlier.

### 1.2 What the issue is

| Item | Value |
| --- | --- |
| Code | **1201** = `PRODUCT_INFO_FAIL` in `libraries/i2cinterface/files/inc/product_info.h` |
| Call path | `ossdn-test productinfo` → `_productInfo()` → `ProductInfo()` in `common_i2c_operation.c` |
| What it does | **Only** `fopen("/tmp/product_info.json", "r")` and copy into a buffer |
| Empty `msg:` | On `fopen` failure the function sets 1201 and returns. The buffer stays zeros, so `%s` prints nothing |

Same as OpenWrt **15.05**. Not a musl/GCC bug. Do **not** edit `ossdn_test.c` to invent a JSON file.

`/tmp` is **tmpfs**. The cache is gone after every reboot unless something recreates it at boot.

If the file **exists** but JSON keys are empty, that is **not** this issue (see issue 3).

### 1.3 Why it happened

On 15.05, `xmfh-init-script` (`START=99`) does two things that make `productinfo` work after reboot:

1. Seed a blank `/tmp/product_info.json`.
2. Run `ossdn-test boottimeproductinfo` (fills fields from I2C / instruments).

Bringup phase 3 had the CLI APK but **no init script**, so nothing ran those steps at boot.

A second trap: the **unmodified** 15.05 script has:

```sh
test -x /etc/init.d/otdr_emu.sh || exit 0
```

**before** `boottimeproductinfo`. `otdr_emu` is **blocked** on 25.12.5 (uClibc binary, no musl sources). Copying the 15.05 script unchanged would **exit** and still leave `productinfo` at 1201.

### 1.4 What we changed (and why)

| File | Why |
| --- | --- |
| `linkit/mypackages/application/xmfh-init-script/` | New package: seed JSON + `boottimeproductinfo` at `START=99` |
| `linkit/.config` | `CONFIG_PACKAGE_xmfh-init-script=m` (APK, same as `ossdntest`) |
| Bringup `start()` vs 15.05 | **Skip** missing `otdr_emu` instead of `exit 0`; do **not** start `wifiwait` / `imageflash`; run `gaugeSet` / flashers / `pwrmgt_daemonstchk` only if present |
| `ossdn_test.c` | **unchanged** — `productinfo` is a file reader; the missing writer is init |

### 1.5 Actions (install / rebuild)

Do **not** rebuild or flash firmware unless you later set the package `=y`.

**On the device** (UART **ttyS2 57600** if SSH is down), confirm it is 1201:

```sh
which ossdn-test
ldd /bin/ossdn-test
ls -l /tmp/product_info.json
ossdn-test productinfo
```

| Result | Meaning |
| --- | --- |
| `ossdn-test: not found` | Install the CLI APK first ([ossdn-test-install.md](./ossdn-test-install.md)) |
| No `/tmp/product_info.json` and 1201 | This issue |
| File exists but fields empty | Not 1201 — issue 3 |
| Segfault / musl missing `.so` | Compile/install, not this issue |

Prove the writer by hand (no reboot):

```sh
ossdn-test boottimeproductinfo
ls -l /tmp/product_info.json
cat /tmp/product_info.json
ossdn-test productinfo
```

**Host** (package only):

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/xmfh-init-script/compile V=s
ls -l bin/packages/mipsel_24kc/mypackages/xmfh-init-script-*.apk
```

`libdeflate-gzip: No such file` while compiling lua host is **missing host tools**, not a bug in the init script. See [ossdn-test.md §7.5](./ossdn-test.md#75-libdeflate-gzip-no-such-file-while-compiling-a-package).

**Device:**

```sh
apk add --allow-untrusted /tmp/xmfh-init-script-*.apk
/etc/init.d/xmfh-init-script enable
ls -l /etc/rc.d/S99xmfh-init-script
reboot
ls -l /tmp/product_info.json
ossdn-test productinfo
```

No SSH: copy the APK on a USB stick ([ossdn-test-install.md](./ossdn-test-install.md)), then `apk add` on UART.

### 1.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `productinfo` **1201**, empty `msg:` | JSON printed, **not** 1201 |
| File gone after reboot | `/tmp/product_info.json` exists **without** typing `boottimeproductinfo` |
| Console | `XMF-H init script completed. Execution time was N seconds.` |

**Still not this issue:** empty OTDR / MCU keys (`otdr_emu` blocked; `powermgt-daemon` was not in bringup yet — issues 3+); Wi-Fi / SSH (network left reset); I2C NACK on a bare LinkIt.

Do not run `ossdn-test otdr_fw` / `ocm_fw` / `sfp_fw` / `fslrst` as part of this issue.

---

## Issue 2 — `apk add xmfh-init-script` runs U-Boot/golden `rm` and starts Wi-Fi delay

**Status:** fixed in package **`xmfh-init-script` 1.0.0-r2**.  
**Date:** 26 November 2026  
**`ossdn_test.c`:** not changed.

### 2.1 Symptom

On the device (USB stick, no network):

```sh
apk --network=no add --allow-untrusted /mnt/usb/xmfh-init-script-1.0.0-r1.apk
```

Install **did** proceed (`Installing xmfh-init-script (1.0.0-r1)`). Then console showed:

```text
*****UBoot and GoldenImage*****
U-boot is upto date
rm: can't remove '/root/MCU/uboot.bin': No such file or directory
Golden Image is upto date
rm: can't remove '/root/MCU/lks7688_G.img': ...
Config is upto date
rm: can't remove '/root/MCU/update_ref_val.py': ...
*************END*************** 3 seconds.
Broadcast of WiFi delayed.
```

`imageflash.sh` ran **twice**. `wifiwait.sh` started (60s wait, then `wifi up radio0`).

The `WARNING: opening from cache https://downloads.openwrt.org/.../packages.adb` lines with `--network=no` are **harmless**. There is no online index; the local APK still installs with `--allow-untrusted`.

### 2.2 What the issue is

r1 installed **three** files under `/etc/init.d/`:

| File | Kind |
| --- | --- |
| `xmfh-init-script` | real `rc.common` (`START=99`) |
| `wifiwait.sh` | plain `#!/bin/sh` (not rc.common) |
| `imageflash.sh` | plain `#!/bin/sh` (not rc.common) |

`apk` post-install runs OpenWrt **`default_postinst`**, which **enables and starts every** `/etc/init.d/*` the package shipped. For a non-`rc.common` script, `enable` / `start` **runs the whole file**.

So `imageflash.sh` ran even though `start()` of `xmfh-init-script` never calls it. It always does `fw_setenv boot_success 1`, then `rm` of `/root/MCU/*` when env already says U-Boot/golden/config are current. If env had **not** matched, it would have tried `mtd write` of missing blobs.

`wifiwait.sh` then delayed and would enable the AP — against the network reset.

### 2.3 Why it happened

15.05 put helper scripts in `/etc/init.d/` and **opkg** did not auto-start every file there the same way. 25.12.5 **apk** `default_postinst` treats every file in `/etc/init.d/` as an init script.

Helpers are not `rc.common`. apk’s `enable`/`start` therefore executed them as a normal shell script from top to bottom.

Not a bug in `ossdn_test.c`.

### 2.4 What we changed (and why)

| File | Why |
| --- | --- |
| `xmfh-init-script/Makefile` | `PKG_RELEASE` **1 → 2**; install helpers to **`/usr/lib/xmfh/`** so apk does not start them |
| `files/xmfh-init-script` | helper paths updated to `/usr/lib/xmfh/` |
| `start()` | still does **not** call `wifiwait` / `imageflash` (network left reset; no golden flash) |

### 2.5 Actions (install / rebuild)

**If r1 is already on the board:**

```sh
killall wifiwait.sh 2>/dev/null || true
rm -f /etc/init.d/wifiwait.sh /etc/init.d/imageflash.sh
ls /etc/init.d/xmfh-init-script /etc/rc.d/S99xmfh-init-script
```

Leave `xmfh-init-script` itself. U-Boot env was only touched with `boot_success 1` if `fw_setenv` succeeded; the `rm` lines failed because those files were missing.

**Host:**

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/xmfh-init-script/compile V=s
ls -l bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r2.apk
```

**Device** (USB stick):

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r2.apk
ls /etc/init.d/wifiwait.sh /etc/init.d/imageflash.sh
# expect: not found
ls /usr/lib/xmfh/wifiwait.sh /usr/lib/xmfh/imageflash.sh
# expect: present
```

After r2, delete leftover `/etc/init.d/wifiwait.sh` and `imageflash.sh` if they remain from r1.

No firmware rebuild.

### 2.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| apk add prints `*****UBoot and GoldenImage*****` | no U-Boot / golden / `rm` during apk |
| `Broadcast of WiFi delayed` | Wi-Fi stays as you left it |
| Helpers in `/etc/init.d/` | helpers only in `/usr/lib/xmfh/` |
| Reboot | `productinfo` still as in issue 1; no golden/U-Boot flash |

**Still not this issue:** empty OTDR / MCU JSON (emu / power daemon); `packages.adb` cache warnings with `--network=no` — ignore them.

---

## Issue 3 — packed unit: empty product JSON and slave init errors (1701 / 1751 / 1801 / 1028 / 1253 / gpio14)

**Status:** classified 30 November 2026. Pieces were implemented in issues 4–7. Full map: [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md).  
**Date:** 30 November 2026  
**`ossdn_test.c`:** not changed.

### 3.1 Symptom

Packed XMF-H, slaves attached. CLI starts. JSON file exists (issue 1 is gone). Commands that **talk to hardware** fail:

| Command | Result |
| --- | --- |
| `productinfo` | JSON present, **all keys empty** (not 1201) |
| `powermgt` | `otdr Init Error: 1028` |
| `batterymanagement` | `BatteryAPIInit` **1701** |
| `diagdata` | `GetDiagnosticsData` **1751** |
| `mirror` | LED init **1801**, then mirroring **1871** |
| `osa_cal` / set / reset | `OCMinit` **1253** (cleanup may print OTDR **1029**) |
| `eventTest` | cannot open `/sys/class/gpio/gpio14/value` |
| `i2c_read_timeout readTimeout` | not a hardware fail — needs a **number** (`ossdn-test i2c_read_timeout 1000`) |

### 3.2 What the issue is

This is **not** one C bug. Three independent stacks, all missing on the running image:

| Codes | Stack | What the code needs |
| --- | --- | --- |
| **1701 / 1751 / 1801** | I2C | `mraa_i2c_init(0)` → `/dev/i2c-0` |
| **1028 / 1253** | UART + Unix socket | `ttyS0`/`ttyS1` **and** `/tmp/powermgt_daemon` |
| gpio14 | GPIO sysfs | `/sys/class/gpio/gpio14/value` (later: **gpio526** — issue 4) |

Empty product JSON keys are the **result**: `boottimeproductinfo` ran and wrote a file, but EEPROM / Freescale / OTDR never filled it.

`i2c_read_timeout readTimeout` is wrong arguments, not a slave fail.

### 3.3 Why it happened

Bringup image enabled the CLI (`ossdntest=m`) and min libs, but:

1. **I2C kmods** `kmod-i2c-core` / `kmod-i2c-mt7628` were **not set**, so `/dev/i2c-0` did not exist. 15.05 used `kmod-i2c-ralink`.
2. **`powermgt-daemon`** was not in the image / not installed, so the Unix socket never appeared. OTDR/OCM init connects to that socket even if UART nodes exist.
3. **GPIO 14** was never exported as a sysfs node the CLI could open (and on 6.12 the number is wrong anyway — issue 4).

Do **not** invent slave data in `ossdn_test.c`.

### 3.4 What we changed (and why)

Issue 3 was **classification**. The feed already had the 15.05 programs; bringup then:

| Piece | Why | Later issue |
| --- | --- | --- |
| Select `kmod-i2c-core` `kmod-i2c-mt7628` `=y` | create `/dev/i2c-0` (needs matching kernel) | 6–7 |
| Package `powermgt-daemon` `=m` | create `/tmp/powermgt_daemon` | 6 |
| Init GPIO export | `eventTest` / slave enable | 4–6 |
| `otdr_emu` | **not** implemented | blocked (no musl sources) |

### 3.5 Actions (install / rebuild)

Copy APKs to the board (USB / SCP). Order:

1. I2C kmods (must match kernel **6.12.94**): `kmod-i2c-core-6.12.94-r1.apk` then `kmod-i2c-mt7628-6.12.94-r1.apk` from `linkit/bin/targets/ramips/mt76x8/packages/`. Confirm `/dev/i2c-0`.
2. Init with GPIO 512+N: later `xmfh-init-script-1.0.0-r6.apk` / r7, then `/etc/init.d/xmfh-init-script start` (issues 4–6).
3. `powermgt-daemon-1.0.0-r1.apk` then `/etc/init.d/powermgt_daemon start` (underscore; **not** rc.common — `enable` prints usage). Confirm `/tmp/powermgt_daemon`.
4. `ossdn-test boottimeproductinfo` then re-run the CLIs.

If a kmod apk refuses the running kernel, that image is not 6.12.94 from this tree — then a **sysupgrade** is required (ask). Do **not** write `/tmp/powermgt_daemon` by hand; the process creates the socket.

Details: [slave / peripherals](./ossdn-test-slave-peripherals.md).

### 3.6 What should be good after the change

| Before | After (expected, once issues 4–7 are also applied) |
| --- | --- |
| 1701 / 1751 / 1801 | gone when `/dev/i2c-0` exists **and** mraa can open it (issue 7) |
| 1028 | `OTDR Powered off.` when the daemon socket exists |
| gpio14 open fail | gpio**526** after issue 4 |
| JSON keys all empty | keys fill only when slaves ACK (issue 8 if still empty) |
| `productinfo` 1201 | stays gone (issue 1) |

**Still blocked:** `otdr_emu` / `gaugeSet`. `i2c_read_timeout` still needs a **number**.

---

## Issue 4 — kernel 6.12 GPIO sysfs uses chip base 512 (`invalid GPIO 0/14/17`)

**Status:** GPIO offset is in the package (**r4** logic, **r5** packaging). r4 apk did **not** replace the live init script — see **issue 5**.  
**Date:** 1 December 2026  
**`ossdn_test.c`:** not changed.

### 4.1 Symptom

UART after `/etc/init.d/xmfh-init-script start`:

```
EEPROM Hardware Revision Failed. Return Value: 2103
export_store: invalid GPIO 0
can't create /sys/class/gpio/gpio0/direction: nonexistent directory
ERROR: Failed to communicate with PwrMgtMCU's Slave Device , Status: 2251
Optical Switch Enable Failed. Returned:1720
export_store: invalid GPIO 14
export_store: invalid GPIO 17
pwrmgt_daemonstchk not installed; skip
Failed to Initialize Error <1801>
ERROR: BatteryAPIInit Error no: 1701
Boottime Productinfo error: 1740
OTDR Power off failed. Returned:1028
```

Board proof that GPIO **is** there:

```
ls /sys/class/gpio/
  export  gpiochip512  gpiochip544  gpiochip576  unexport

echo 0 >/sys/class/gpio/export     → invalid GPIO 0
echo 514 >/sys/class/gpio/export   → gpio514 (SoC GPIO 2)
echo 526 >/sys/class/gpio/export   → gpio526 (SoC GPIO 14)
echo 529 >/sys/class/gpio/export   → gpio529 (SoC GPIO 17)
```

`/sys/class/i2c-dev/` can already exist. That is **not** this issue.

### 4.2 What the issue is

OpenWrt **15.05** (kernel 3.18) exported SoC line numbers **0, 2, 14, 17**. The first gpiochip base was **0**, so sysfs nodes were `/sys/class/gpio/gpio0` … `gpio17`.

OpenWrt **25.12.5** (kernel **6.12**) still has `CONFIG_GPIO_SYSFS=y`, but Linux now assigns a **global** number = `gpiochip.base + line`. On LinkIt mt7688:

| Chip | Base | Lines | Role |
| --- | --- | --- | --- |
| `gpiochip512` | **512** | 32 (SoC 0–31) | bank0 — XMF-H product GPIOs |
| `gpiochip544` | 544 | 32 | bank1 |
| `gpiochip576` | 576 | 32 | bank2 |

SoC GPIO **N** must be exported as **512+N**. Exporting `0`, `14`, or `17` is out of range.

| 15.05 SoC line | 6.12 sysfs | Direction | Used for |
| --- | --- | --- | --- |
| 0 | **512** | out, pulse 0 then 1 | slave enable / reset |
| 2 | **514** | in | I2C interrupt (`eventTest`) |
| 14 | **526** | in, edge both | power button (`eventTest`) |
| 17 | **529** | out, 1 | OTDR UART select |

### 4.3 Why it happened

Init r3 and the libraries still wrote 15.05 numbers. Kernel 6.12 gpiochip base is **512**, so:

- GPIO0 never pulsed → slaves can stay in reset even with `/dev/i2c-0`
- GPIO14/2 never existed for `eventTest`
- GPIO17 never existed for OTDR UART mux

Cascade from missing GPIO0: I2C slaves can NACK or mraa can still fail later → **2103** EEPROM, **2251** Freescale, **1720** optical switch, **1801** LED, **1701** battery, **1740** ADC. **1028** is still the missing power daemon (issue 3).

### 4.4 What we changed (and why)

`ossdn_test.c` is **not** changed. Only the 15.05 hardcoded sysfs numbers.

| File | Why |
| --- | --- |
| `xmfh-init-script` (`gpio_setup`) | Export **base+N**; detect lowest `gpiochip*` with `ngpio >= 18`; write `/tmp/xmfh_gpio_base` |
| `xmfh-init-script` Makefile | `PKG_RELEASE` **3 → 4** (later **r5** for packaging — issue 5) |
| `HardwareEventCallback.c` | `eventTest` opened `gpio14` / `gpio2`; now `gpio(base+14)` / `gpio(base+2)`. Makefile **1 → 2** |
| `otdr_interface.c` | `OtdrSwitchUart()` wrote `gpio17`; now `gpio(base+17)`. Makefile **1 → 2** |

Libraries read `/tmp/xmfh_gpio_base` first, else `gpiochip512/base`, else `0`.

### 4.5 Actions (install / rebuild)

Packages only, not firmware:

```sh
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/xmfh-init-script/compile V=s
make package/HwEventCallback/compile V=s
make package/otdrinterface/compile V=s
```

On the board use **r5+** init (issue 5), not r4:

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r5.apk
linkit/bin/packages/mipsel_24kc/mypackages/libhweventcallback-1.0-r2.apk
linkit/bin/packages/mipsel_24kc/mypackages/libotdrinterface-1.0-r2.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r5.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/libhweventcallback-1.0-r2.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/libotdrinterface-1.0-r2.apk
/etc/init.d/xmfh-init-script start
```

Libs are `=y` in the image; `--force-reinstall` overlays `/usr/lib`. If apk refuses, a sysupgrade that includes these libs is required (ask).

Still required: `powermgt-daemon` (issue 3 / 6).

### 4.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `invalid GPIO 0/14/17` | `SoC GPIO 0 -> sysfs gpio512` (and 526 / 514 / 529) |
| no `/tmp/xmfh_gpio_base` | file contains **512** |
| `echo 0 > export` works on 15.05 | still **fails** on 6.12 (correct) |
| gpio512 value | **1** after the init pulse |

Then `ossdn-test hwrev` / `boottimeproductinfo`. **2103 / 1701 / 1801** can still appear until I2C/mraa/daemon are fixed (issues 6–8). `eventTest` can open gpio526; full eventTest still needs `/dev/pcf857x`. **1028** stays until the power daemon.

---

## Issue 5 — apk left r4 as `.apk-new`; live init script still exports GPIO 0/14/17

**Status:** fixed in tree 1 December 2026 (`xmfh-init-script` **r5**).  
**Date:** 1 December 2026  
**`ossdn_test.c`:** not changed.

### 5.1 Symptom

After installing r4 from USB:

```
apk ... xmfh-init-script-1.0.0-r4.apk
  (1/1) Upgrading xmfh-init-script (1.0.0-r3 -> 1.0.0-r4)
  Installing file to etc/init.d/xmfh-init-script.apk-new

/etc/init.d/xmfh-init-script start
  export_store: invalid GPIO 0
  /etc/rc.common: line 35: can't create /sys/class/gpio/gpio0/direction
cat /tmp/xmfh_gpio_base
  cat: can't open '/tmp/xmfh_gpio_base': No such file or directory
```

Package manager said **r4**. The running script was still the **old** one (line 35 = `gpio0/direction`, no `/tmp/xmfh_gpio_base`).

### 5.2 What the issue is

apk treats files under `/etc/` as **config**. If the on-board `/etc/init.d/xmfh-init-script` differs from the package, the new file is installed as:

```
/etc/init.d/xmfh-init-script.apk-new
```

and the live path is left unchanged. `default_postinst` then **starts** that old script, so you still see `invalid GPIO 0`.

`libhweventcallback` r2 / `libotdrinterface` r2 **did** replace (they live under `/usr/lib`, not `/etc`).

### 5.3 Why it happened

Every GPIO edit changed `/etc/init.d/xmfh-init-script`. apk preserves a modified conffile and writes `.apk-new`. Same class of bug as init **r1** running `imageflash` because helpers sat in `/etc/init.d/` (issue 2).

### 5.4 What we changed (and why)

| File | Why |
| --- | --- |
| `files/xmfh-boot` | Full START=99 body (GPIO **512+N**) in **`/usr/lib/xmfh/xmfh-boot`**. apk always overwrites `/usr/lib`. |
| `files/xmfh-init-script` | Thin wrapper: `start()` runs `/usr/lib/xmfh/xmfh-boot start`. |
| Makefile | `PKG_RELEASE` **4 → 5**. `preinst` deletes the live `/etc/init.d/xmfh-init-script` so apk extracts onto the real path instead of `.apk-new`. `postinst` still `mv`s `.apk-new` if it appears. |

Libs r2 unchanged.

### 5.5 Actions (install / rebuild)

**Immediate workaround** if r4 is already on the stick:

```sh
ls -l /etc/init.d/xmfh-init-script*
mv -f /etc/init.d/xmfh-init-script.apk-new /etc/init.d/xmfh-init-script
chmod 755 /etc/init.d/xmfh-init-script
grep XMFH_GPIO_BASE /etc/init.d/xmfh-init-script
/etc/init.d/xmfh-init-script start
cat /tmp/xmfh_gpio_base
# expect 512
```

**Preferred:** install **r5** (no firmware rebuild):

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r5.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r5.apk
ls -l /usr/lib/xmfh/xmfh-boot /etc/init.d/xmfh-init-script
grep XMFH_GPIO_BASE /usr/lib/xmfh/xmfh-boot
/etc/init.d/xmfh-init-script start
cat /tmp/xmfh_gpio_base
```

If apk `post-upgrade` still prints `invalid GPIO 0` **during** the upgrade, that is the old script starting before `preinst` finishes — run `start` once more after apk returns OK.

### 5.6 What should be good after the change

| Check | Pass |
| --- | --- |
| `apk info xmfh-init-script` | `1.0.0-r5` (or later r6/r7) |
| `head /etc/init.d/xmfh-init-script` | wrapper mentioning `/usr/lib/xmfh/xmfh-boot` |
| `/tmp/xmfh_gpio_base` | `512` |
| `ls /sys/class/gpio/gpio512` | directory exists |
| kernel | no new `invalid GPIO 0` after the post-apk `start` |

**1028** / `pwrmgt_daemonstchk not installed` stay until `powermgt-daemon` (issue 6).

---

## Issue 6 — GPIO 512 works; remaining codes are I2C mraa + missing power daemon

**Status:** GPIO path (issues 4–5) **verified on the board** 1 December 2026. Remaining errors are a different stack. Init **r6** pulses GPIO0 *before* `hwrev` and logs `/dev/i2c-0`.  
**Date:** 1 December 2026  
**`ossdn_test.c`:** not changed.

### 6.1 Symptom

r5 log (GPIO **pass**):

```
xmfh-init: gpiochip bank0 base=512
xmfh-init: SoC GPIO 0 -> sysfs gpio512 (base=512)
xmfh-init: SoC GPIO 14 -> sysfs gpio526 (base=512)
xmfh-init: SoC GPIO 2 -> sysfs gpio514 (base=512)
xmfh-init: SoC GPIO 17 -> sysfs gpio529 (base=512)
```

Still failing on the same start:

| Console | Code |
| --- | --- |
| EEPROM Hardware Revision Failed | **2103** |
| PwrMgtMCU Slave Device | **2251** |
| Optical Switch Enable Failed | **1720** |
| Failed to Initialize Error | **1801** |
| BatteryAPIInit | **1701** |
| Boottime Productinfo error | **1740** |
| OTDR Power off failed | **1028** |
| `pwrmgt_daemonstchk not installed` | — |

`grep XMFH_GPIO_BASE` showing `XMFH_GPIO_BASE=0` is the **default** at the top of `xmfh-boot`; `start()` overwrites it with 512. That line is not a bug.

### 6.2 What the issue is

Two remaining stacks (do not mix):

```
A. mraa I2C bus 0   → 2103 / 2251 / 1720 / 1801 / 1701 / 1740
   needs: /dev/i2c-0  +  GPIO0 high (gpio512)  +  ACK from 0x56 / 0x21 / …

B. powermgt-daemon   → 1028  and  pwrmgt_daemonstchk skip
   APK: powermgt-daemon-1.0.0-r1.apk
```

| Console | Code | Real meaning |
| --- | --- | --- |
| EEPROM 2103 | **2103** | `getEEPROMHardRev()` **rewrites every** `EEPROMPageRead` failure to 2103 (can be init **2100**, NACK **2104**, or a real read fail) |
| PwrMgtMCU | **2251** | `FreescaleInit()`: `mraa_i2c_init(0)` returned **NULL** |
| Optical switch | **1720** | `set_bits()`: `mraa_i2c_init(0)` **NULL** |
| LED | **1801** | `LEDInit()`: `mraa_i2c_init` NULL |
| Battery | **1701** | `mraa_i2c_init(0)` NULL |
| Productinfo | **1740** | `GetADCVcc()`: `mraa_i2c_init(0)` NULL |
| OTDR | **1028** | `OtdrInterfaceInit` needs UART **and** `/tmp/powermgt_daemon` |

### 6.3 Why it happened

r5 still ran **`hwrev` before GPIO0**. On 15.05, `gpio0` already existed so EEPROM could be live. On 6.12 the slave-enable pin is not driven until we export **512**. EEPROM/hwrev ran while slaves were still in reset.

`/dev/i2c-0` might also be missing on an older flash. **1028** is simply the daemon APK not installed. `enable` on `powermgt_daemon` prints usage because that script is **not** rc.common.

### 6.4 What we changed (and why)

| File | Why |
| --- | --- |
| `files/xmfh-boot` | Pulse SoC GPIO 0 **before** `hwrev`; `sleep 1`; print whether `/dev/i2c-0` exists |
| Makefile | `PKG_RELEASE` **5 → 6** |
| `powermgt-daemon` package | 15.05 companion so OTDR power-off can connect to the socket |

No product CLI C changes. `ossdn_test.c` still maps all EEPROM fails to 2103.

### 6.5 Actions (install / rebuild)

No firmware rebuild for the init/daemon APKs. I2C kmods in a **running** kernel that never had them may need a sysupgrade (ask).

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r6.apk
linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/xmfh-init-script-1.0.0-r6.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/powermgt-daemon-1.0.0-r1.apk
/etc/init.d/powermgt_daemon start
ls -l /tmp/powermgt_daemon
/etc/init.d/xmfh-init-script start
```

Do **not** use `enable` on `powermgt_daemon` (not rc.common). Classify:

```sh
ls -l /dev/i2c-0
lsmod | grep -E 'i2c_dev|i2c_mt762'
cat /sys/class/gpio/gpio512/value
ls -l /tmp/powermgt_daemon
```

| Result | Next |
| --- | --- |
| No `/dev/i2c-0` | I2C kmod not in this **running** kernel — matching kmod APKs or sysupgrade |
| `/dev/i2c-0` exists, still 2251/1701 | mraa still NULL — issue 7 (`/dev/mem`) |
| `/dev/i2c-0` + gpio512=1, 2103 but **not** 2251 | I2C open works; EEPROM 0x56 NACK — issue 8 |
| `/tmp/powermgt_daemon` missing | 1028 until daemon is running |

### 6.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `hwrev` before GPIO0 | `SoC GPIO 0 -> sysfs gpio512` **then** `/dev/i2c-0 present` **then** `hwrev` |
| 1028 / `pwrmgt_daemonstchk not installed` | socket exists; **OTDR Powered off.** |
| gpio512 | value **1** |

**2251 / 1701 / 1801** with `/dev/i2c-0` present → issue 7. Do not treat 2103 as a unique EEPROM failure until mraa opens the bus.

---

## Issue 7 — `/dev/i2c-0` exists but `mraa_i2c_init(0)` is still NULL (no `/dev/mem`)

**Status:** GPIO + I2C node + power socket **verified**. 1028 is gone (`OTDR Powered off.`). Remaining 2103/2251/1720/1801/1701/1740 were libmraa, not missing `/dev/i2c-0`.  
**Date:** 1 December 2026  
**`ossdn_test.c`:** not changed.

### 7.1 Symptom

```
xmfh-init: SoC GPIO 0 -> sysfs gpio512
xmfh-init: /dev/i2c-0 present
ls -l /dev/i2c-0     → crw------- 89,0
ls -l /tmp/powermgt_daemon  → srwxr-xr-x
OTDR Powered off.    → 1028 gone
```

Same start still printed **2251 / 1720 / 1801 / 1701 / 1740 / 2103**.

`/etc/init.d/powermgt_daemon enable` printing `Usage: ... {start|stop}` is expected.

### 7.2 What the issue is

libmraa 2.2.0 `mtk_common()` (LinkIt) **opens `/dev/mem`** and mmaps GPIOMODE **before** it will even describe I2C bus 0. If that mmap fails, `mraa_mtk_linkit()` returns NULL → platform is `Unknown` with **zero I2C buses** → `mraa_i2c_init(0)` is NULL.

That is **1801 / 1701 / 2251 / 1720 / 1740** (all init-NULL). **2103** still masks EEPROM init **2100**.

The kernel node `/dev/i2c-0` can exist the whole time. mraa never opened it.

### 7.3 Why it happened

This kernel has **`CONFIG_DEVMEM is not set`**. There is no `/dev/mem`. 15.05 had it, so old libmraa remuxed GPIO4/5 through mmap.

I2C pins are already muxed in DTS (`&i2c { status = "okay"; pinctrl-0 = <&i2c_pins>; }`, GPIO4 SCL / GPIO5 SDA). mraa does **not** need `/dev/mem` to `open("/dev/i2c-0")`.

Do **not** enable `CONFIG_DEVMEM` unless you ask for a kernel rebuild.

### 7.4 What we changed (and why)

| File | Why |
| --- | --- |
| `feeds/packages/libs/libmraa/patches/040-linkit-i2c-without-devmem.patch` | If `/dev/mem` mmap fails, still build the LinkIt board with I2C bus 0. Pinmux mmap becomes a no-op. |
| `feeds/packages/libs/libmraa/Makefile` | `PKG_RELEASE` **4 → 5** |

Without this, every I2C CLI looks like “no adapter” even when `ls /dev/i2c-0` succeeds.

### 7.5 Actions (install / rebuild)

Overlay only (libs are `=y` in squashfs). No firmware rebuild.

```
linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r5.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/libmraa-2.2.0-r5.apk
ls -l /dev/mem /dev/i2c-0
/etc/init.d/xmfh-init-script start
logread | grep -i mraa | tail
```

### 7.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| 2251 `FSCALE_INIT` | gone (or becomes **2751** NACK — issue 8) |
| 1720 `OP_SW_INIT` | gone (or **1786** NACK) |
| 1801 `LED_INIT` | gone (or **1813** NACK) |
| 1701 `BatteryAPIInit` | gone (or **1718** NACK) |
| 1740 `ADC_INIT` | gone (or **1743** read fail) |
| 1028 | still gone (`OTDR Powered off.`) |
| `/dev/mem` | still missing (by design) |

2103 remaining after that is a real EEPROM path (masked NACK 2104), not mraa NULL. `otdr_emu` / `gaugeSet` still skipped.

---

## Issue 8 — libmraa opens I2C; every slave **NACKs** (2751 / 1786 / 1813 / 1718 / 1743)

**Status:** issue 7 **verified** on the board (libmraa 2.2.0-r5). Init-NULL codes are **gone**. New codes are NACK/read after a successful bus open.  
**Date:** 1 December 2026  
**`ossdn_test.c`:** not changed.

### 8.1 Symptom

```
EEPROM Hardware Revision Failed. Return Value: 2103
ERROR: Failed to communicate with PwrMgtMCU's Slave Device , Status: 2751
Optical Switch Enable Failed. Returned:1786
Failed to Enable the LED Controller Error <1813>
ERROR: GetBatteryChargeCycle Error no: 1718
Boottime Productinfo error: 1743
OTDR Powered off.
```

GPIO 512+N, `/dev/i2c-0`, and `/tmp/powermgt_daemon` remain good.

### 8.2 What the issue is

This is **progress**. Software opens the bus and sets a 7-bit address. Nothing on the wire **ACKs**.

| Before libmraa r5 | After r5 | Meaning |
| --- | --- | --- |
| 2251 `FSCALE_INIT` | **2751** `DEVICE_I2C_NACK_ERROR` | Freescale init **worked**; slave **0x21** NACKed |
| 1720 `OP_SW_INIT` | **1786** `OP_NACK_ERROR` | optical-switch open **worked**; NACK |
| 1801 `LED_INIT` | **1813** `LED_NACK_ERROR` | `LEDInit` **worked**; enable NACK |
| 1701 `BATTERYAPI_INIT` | **1718** `BATTERYAPI_NACK_ERROR` | battery init **worked**; charge/temp NACK |
| 1740 `ADC_INIT` | **1743** `ADC_READ_WORD_ERROR` | ADC init **worked**; word read failed |
| 2103 EEPROM | 2103 still | `getEEPROMHardRev` **rewrites** every fail (including **2104** NACK) to 2103 |
| 1028 OTDR | **OTDR Powered off.** | still good |

Same 15.05 addresses: EEPROM **0x56**, Freescale **0x21**, LED chip **0x2b**.

### 8.3 Why it happened

Typical reasons, in order:

1. **Slaves held in reset / unpowered** — SoC GPIO0 (sysfs **gpio512**) is the 15.05 slave-enable pulse. If value is **0**, every address NACKs.
2. **I2C pins not in I2C mode** — 15.05 libmraa remuxed GPIO4/5 via `/dev/mem`. This kernel has no `/dev/mem`; DTS `&i2c { pinctrl-0 = <&i2c_pins>; }` must hold. If pinctrl did not apply, SDA floats and every address NACKs.
3. Real empty bus / disconnected packed-unit harness (less likely if this unit worked on 15.05).

Do **not** change `ossdn_test.c`. Do **not** enable `CONFIG_DEVMEM` unless you ask for a kernel rebuild.

### 8.4 What we changed (and why)

| File | Why |
| --- | --- |
| `xmfh-boot` | After GPIO0 pulse: `sleep 2`; print `gpio512` value (expect **1**) so the log shows whether enable stuck |
| `xmfh-init-script` Makefile | `PKG_RELEASE` **6 → 7** |

This is **diagnostics**, not a C rewrite that invents ACK. If gpio512 is 1 and pinmux is i2c, leftover is electrical (enable / harness).

### 8.5 Actions (install / rebuild)

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r7.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/xmfh-init-script-1.0.0-r7.apk
/etc/init.d/xmfh-init-script start
cat /sys/class/gpio/gpio512/value
# expect 1

ls /sys/kernel/debug/pinctrl 2>/dev/null
cat /sys/kernel/debug/pinctrl/*/pinmux-pins 2>/dev/null | grep -iE 'i2c|gpio4|gpio5'
dmesg | grep -i i2c | tail
```

| Result | Next |
| --- | --- |
| gpio512 is **0** | `echo 1 > /sys/class/gpio/gpio512/value` then `ossdn-test hwrev` |
| gpio512 is **1**, pinmux not i2c | DTS/pinctrl fix (ask; may need a new image) |
| gpio512 is **1**, pinmux is i2c, still 2751/1718 | slaves still NACK: power/harness/address |

No firmware rebuild unless pinmux proves DTS is wrong.

### 8.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| Unknown why all NACKs | console prints `gpio512 value=1` (or 0) |
| Init-NULL 2251/1801/1701 | stay **gone** (issue 7) |
| 2751 / 1786 / 1813 / 1718 / 1743 | clear only when slaves ACK |

If gpio512=1 and pinmux is i2c and NACKs remain, do not add more C. Later LED **1810** (issue 9) is a **write-path** problem, not this all-slave NACK.

---

## Issue 9 — `ossdn-test led`: on/off works, brightness fails with **1810**

**Status:** fix compiled (`libmraa` **2.2.0-r6**, `libledinterface` **1.0-r2**). Not yet verified on the board.  
**Date:** 2 December 2026  
**`ossdn_test.c`:** not changed.

### 9.1 Symptom

```
ossdn-test led 1
Failed to Enable the LED Controller Error <1810>
LED :Turn on all LEDs white
Failed to set LED Brightness Error <1810>
… (RED / BLUE / GREEN / YELLOW / off: same 1810) …
LED :Turn battery LED YELLOW
LED :Turn power LED GREEN
LED :Turn power WIFI LED BLUE
LED :Turn ALM LED RED
Failed to set LED Brightness Error <1810>
```

Individual BAT / PWR / WIFI colours print with **no** error (those LEDs look like on/off). Enable + **all-LED** brightness + **ALM** print **1810**.

### 9.2 What the issue is

| Code | Name | Meaning |
| --- | --- | --- |
| **1801** | `LED_INIT_ERROR` | `mraa_i2c_init` NULL (issue 7, already gone) |
| **1813** | `LED_NACK_ERROR` | Freescale **0x21** NACK on the wire (`errno` ENXIO) — issue 8 |
| **1810** | `LED_WRITE_ERROR` | `device_write()` failed for any **other** reason |

`ossdn-test led` always uses I2C (no GPIO on/off path):

1. `LEDInit()` — open bus 0, address Freescale **0x21**
2. `LEDEnableController(1)` — write LED chip **0x2b** register **0x00=0x40** then **0x02=0x00** (this is what actually turns PWM brightness on)
3. `LEDBrightness(LED_ID_ALL, …)` — 3-byte PWM writes to registers **0x18 / 0x15 / 0x12 / 0x0F** (BAT, PWR, WIFI, ALM)
4. then the four single-LED colours

ALL fails as soon as **any** of the four PWM writes fail. ALM is last (register **0x0F**), so BAT/PWR/WIFI can succeed inside ALL and the function still returns 1810. That is why on/off of three LEDs can look fine while “brightness” (white/red/…/all) looks broken.

Without a successful **enable** (0x40 at 0x00), the LED controller is not in PWM mode. PWM registers may still ACK; the colour cycle does not look like 15.05.

### 9.3 Why it happened

Two ABI changes vs 15.05 libmraa, plus one mapping bug:

1. **`mraa_i2c_write` in 2.2.0 uses SMBus `I2C_SMBUS_I2C_BLOCK_DATA`**, not a raw i2c-dev `write()`. 15.05 sent the Freescale frame as `START + 0x21 + [len][seq]['w'][0x2b][reg][data…][crc] + STOP`. SMBus block write is a different transaction. Enable (7-byte frame) is the gate for brightness; some 9-byte PWM writes still looked OK.
2. **`mraa_i2c_read` in 2.2.0 returns `-1` unless the exact length is read.** 15.05 returned **0** on error. `i2c_uC_comm` stored that in a `size_t` and only treated `len == 0 && errno == 6` as NACK. `-1` became a huge length → **2711** `I2C_MRAA_READ_ERROR` / **2714** invalid length, both remapped to **1810**. Kernel 6.12 mt7621 NACK is still ENXIO (6); EIO/EREMOTEIO were ignored.
3. Freescale **protocol** NACK (status byte 4 → **2704**) was **not** `DEVICE_I2C_NACK_ERROR` **2751**, so LED printed **1810** instead of **1813**.

Do **not** change `ossdn_test.c`. The CLI already calls the right APIs.

### 9.4 What we changed (and why)

| File | Why |
| --- | --- |
| `feeds/packages/libs/libmraa/patches/041-i2c-raw-write-read-like-15.05.patch` | Raw `write()`; read returns 0 on error (15.05 ABI). `PKG_RELEASE` **5 → 6** |
| `libraries/crc/src/i2c_uC_comm.c` | `int` not `size_t`; treat `-1` like 0; ENXIO/EIO/EREMOTEIO as NACK; map protocol **2704** → **2751** |
| `libraries/ledinterface/files/src/led_control.c` | 100 kHz; re-set address 0x21; retry enable 5×. `PKG_RELEASE` **1 → 2** |

### 9.5 Actions (install / rebuild)

No firmware rebuild.

```
linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r6.apk
linkit/bin/packages/mipsel_24kc/mypackages/libledinterface-1.0-r2.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall \
  /mnt/usb/GPIO/libmraa-2.2.0-r6.apk \
  /mnt/usb/GPIO/libledinterface-1.0-r2.apk
ossdn-test led 1
```

apk cache warnings for `downloads.openwrt.org` / `packages.adb` are expected with `--network=no`.

### 9.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `LEDEnableController` **1810** | `LED Controller Enabled` (or **1813** if the LED chip 0x2b still NACKs) |
| ALL white/red/blue/green/yellow/off **1810** | colour cycle with no brightness error |
| BAT / PWR / WIFI already OK | still OK |
| ALM **1810** | ALM red OK if enable + PWM path match 15.05 |
| Visual: three LEDs on/off, no PWM cycle | full brightness / colour sequence like 15.05 |

If enable still fails, `/var/log/LED.log` has the **raw** `device_write` code **before** it is rewritten to 1810. **1813** means Freescale or LED 0x2b still NACKs (issue 8 electrical). **1810** after r6/r2 would be CRC/length/timeout — paste the log.

`otdr_emu` / `gaugeSet` still skipped.

---

## Issue 10 — `ossdn-test osa_cal`: inits OK, then `osaCalibration` fails **1725**

**Status:** fix compiled (`libi2cinterface` **1.0-r2**). Not yet verified on the board.  
**Date:** 2 December 2026  
**`ossdn_test.c`:** not changed.

### 10.1 Symptom

```
ossdn-test osa_cal

OCM Initialized Successfully
OTDR Initialized Successfully
SFP Initialized Successfully
osaCalibration Failed. Return Value:1725
OCM Deinitialized Successfully
OTDR Deinitialized Successfully
SFP Deinitialized Successfully
```

OCM / OTDR / SFP **init** now succeed (issues 6–7). Calibration itself returns **1725** immediately. Deinit of all three still succeeds.

### 10.2 What the issue is

**1725** is `GPIO_INIT_ERROR` in `common_i2c_operation.h` (`OPSWGPIOWrite`). It is **not** an OSA math / EEPROM / I2C NACK code.

`ossdn-test osa_cal` → `_osa_cal()` → `OCMInterfaceInit` / `OTDRInterfaceInit` / `SFPInterfaceInit` (those three lines you saw) → `osaCalibration(1, &sboc, &sbtc)` (type 1 = commit).

The first real hardware step inside `osaCalibration()` is `OSWcal()` in `osa_calibration.c`. That function drives the optical-switch GPIOs:

1. `OPSWGPIOWrite(37, 0)` — SoC GPIO **37** (bank 1)
2. `OPSWGPIOWrite(3, 1)` — SoC GPIO **3**

`OPSWGPIOWrite` called `mraa_gpio_init(i_i_gpio)`. On 15.05 that used SoC line **N** (sysfs `gpioN`, chip base 0). On 25.12.5:

- LinkIt mraa pin map is board pins **0–31**. Pin **37** is not a mapped pin → `mraa_gpio_init(37)` returns **NULL** → **1725** on the **first** call, before GPIO 3 is even tried.
- Even GPIO **3** would be wrong: kernel 6.12 sysfs needs the **global** number **512+N** (issue 4). `mraa_gpio_init(3)` would try to export sysfs `gpio3`, which is invalid.

Same class of bug as issue 4 (`invalid GPIO 0/14/17`), in a different library: optical-switch GPIO instead of init-script / UART / HwEvent.

Callers of `OPSWGPIOWrite(37,…)` / `OPSWGPIOWrite(3,…)`:

| Caller | What it does |
| --- | --- |
| `OSWcal()` | 37=0 then 3=1 (first step of `osa_cal`) |
| `OSWmeasure()` | 37=1 then 3=0 |
| optical-switch enable path in `common_i2c_operation.c` | 37=1 then 3=0 |

Fixing `OPSWGPIOWrite` covers all three.

### 10.3 Why it happened

| 15.05 (worked) | 25.12.5 before r2 |
| --- | --- |
| gpiochip base **0**; SoC line N = sysfs `gpioN` | gpiochip bases **512 / 544 / 576**; SoC N = **512+N** |
| `mraa_gpio_init(N)` = linux GPIO N | `mraa_gpio_init(N)` = **board pin** N (0–31). GPIO **37** is not in the map |
| GPIO 37 exported as `gpio37` | GPIO 37 must be **549** (`512+37` = gpiochip544 + 5) |
| GPIO 3 exported as `gpio3` | GPIO 3 must be **515** |

`mraa_gpio_init_raw(linux_number)` is the API that takes a kernel sysfs / chardev line, not a board pin. Init r5 already writes `/tmp/xmfh_gpio_base` (512). The same helper used in `otdr_interface.c` / `HardwareEventCallback.c` was missing from `OPSWGPIOWrite`.

OCM/OTDR/SFP init succeeding does **not** touch GPIO 37/3. That is why the three “Initialized Successfully” lines print and then cal dies at 1725.

### 10.4 What we changed (and why)

| File | Why |
| --- | --- |
| `libraries/i2cinterface/files/src/common_i2c_operation.c` | `xmfh_gpio_sysfs_base()` (same as otdr / HwEvent: `/tmp/xmfh_gpio_base` then `gpiochip512`). `OPSWGPIOWrite` uses `mraa_gpio_init_raw(base + SoC_line)` so GPIO 37 → 549 and GPIO 3 → 515 |
| `libraries/i2cinterface/Makefile` | `PKG_RELEASE` **1 → 2** so apk installs over the image’s `libi2cinterface` (`=y`) |

`osa_calibration.c` and `ossdn_test.c` were **not** changed. Callers still pass SoC numbers 37 and 3; only the write helper maps them.

### 10.5 Actions (install / rebuild)

No firmware rebuild.

```
linkit/bin/packages/mipsel_24kc/mypackages/libi2cinterface-1.0-r2.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall \
  /mnt/usb/GPIO/libi2cinterface-1.0-r2.apk
ossdn-test osa_cal
```

apk cache warnings for `downloads.openwrt.org` / `packages.adb` are expected with `--network=no`.

Optional check after install (mraa exports these on first write):

```sh
cat /tmp/xmfh_gpio_base
# expect 512
ls /sys/class/gpio/gpio515 /sys/class/gpio/gpio549 2>/dev/null
```

### 10.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `osaCalibration Failed. Return Value:1725` on the first GPIO | **1725 gone** — `mraa_gpio_init_raw(549)` / `(515)` succeed |
| Cal never starts (OSWcal aborts immediately) | `OSWcal` / `OSWmeasure` can run; `/root/CalReport.csv` and `/var/log/OSACAL.log` get further lines |
| OCM/OTDR/SFP init already OK | still OK |
| Optical-switch enable (`op_sw_en`) would also 1725 | same GPIO helper, so that path can export 549/515 too |

If the next failure is **1726** (`GPIO_DIR`) or **1727** (`GPIO_WRITE`), init_raw worked but direction/write failed — paste that code. If **1786** (`OP_NACK`), GPIO is good and the optical-switch I2C slave still NACKs (issue 8 electrical). If cal runs a long time then fails with another code, that is a later OSA step (EEPROM / OCM / SLD), not this GPIO map.

`otdr_emu` / `gaugeSet` still skipped.

---

## Issue 11 — `ossdn-test productinfo`: JSON present, but version keys empty

**Status:** fix compiled (`xmfh-init-script` **1.0.0-r8**). Not yet verified on the board.  
**Date:** 2 December 2026  
**`ossdn_test.c`:** not changed.

### 11.1 Symptom

```
ossdn-test productinfo

ProductInfo response:
{ "XMFH": { "Firmware Ver": "", "Hardware Rev": "P1.2", "Freescale Ver": "",
  "Freescale Package": "MKL02Z32CAF4R", "Serial Number": "H02070040",
  "OTDR": { "Firmware Ver": "", "Emulator Ver": "", "FPGA Ver": "" },
  "OCM": { "Firmware Ver": "" } } }
```

This is **not** issue 1 (**1201**, missing file). The JSON exists and EEPROM already filled **Hardware Rev**, **Serial Number**, and **Freescale Package**. Several version strings are still `""`.

### 11.2 What the issue is

`ossdn-test productinfo` only **reads** `/tmp/product_info.json`. It does not talk to hardware. The writer is `ossdn-test boottimeproductinfo` → `initialProductInfo()` in `common_i2c_operation.c`. Each JSON key has a different source:

| JSON key | Source | This log |
| --- | --- | --- |
| `Firmware Ver` | first `: v` in `/etc/banner` | empty — stock 25.12.5 banner has no `: v` |
| `Hardware Rev` | EEPROM | **P1.2** |
| `Serial Number` | EEPROM | **H02070040** |
| `Freescale Package` | `FslPackage()` I2C 0x66 / 0x02 | **MKL02Z32CAF4R** |
| `Freescale Ver` | `FslVerCmd()` I2C 0x66 / 0x01 | empty |
| `OTDR.Firmware Ver` / `FPGA Ver` | `OtdrGetVerFull` UART `ttyS0` (normal mode) | empty |
| `OTDR.Emulator Ver` | `OtdrGetVerFull` speed mode / `otdr_emu` | empty — **blocked** (no musl `otdr_emu`) |
| `OCM.Firmware Ver` | `OcmGetDREV` UART `ttyS1`; string must contain `Compiled` | empty |

The 25.12.5 software hole for **Firmware Ver** is the banner. 15.05 `/etc/banner` had `XMF-H FIRMWARE VERSION      : v4.1.4.38`. Bringup left the OpenWrt stock banner (`%D %V, %C …`), so `strstr(buf, ": v")` fails and the field stays `""`.

OTDR/OCM keys can also stay empty if `boottimeproductinfo` ran at boot **before** `/tmp/powermgt_daemon` existed. `osa_cal` later proving OCM/OTDR **init** does not rewrite the JSON.

### 11.3 Why it happened

| 15.05 | 25.12.5 before r8 |
| --- | --- |
| Product banner in `/etc/banner` includes `: v4.1.4.38` | Stock OpenWrt banner; `additional_files/banner` was never installed |
| `boottimeproductinfo` at START=99 after emu + daemon | emu skipped; daemon may not be ready after a fixed `sleep 3` |
| `otdr_emu` fills Emulator Ver | no musl sources — leave empty |

Do **not** invent version strings in `ossdn_test.c`. Hardware Rev / Serial / Package already prove EEPROM and Freescale I2C are up.

### 11.4 What we changed (and why)

| File | Why |
| --- | --- |
| `application/xmfh-init-script/files/banner` | Line `XMF-H FIRMWARE VERSION      : v25.12.5` so the existing `: v` parser fills **Firmware Ver**. Not the 15.05 `v4.1.4.38` (wrong tree). |
| `application/xmfh-init-script/files/xmfh-boot` | If `/etc/banner` has no `: v`, append that snippet (do not fight base-files’ conffile). Wait up to 15 s for `/tmp/powermgt_daemon` before `boottimeproductinfo` so OTDR/OCM queries can run. |
| `application/xmfh-init-script/Makefile` | Install `/usr/lib/xmfh/banner`. `PKG_RELEASE` **7 → 8**. |

`ossdn_test.c` / `initialProductInfo()` parser were **not** changed.

### 11.5 Actions (install / rebuild)

No firmware rebuild.

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r8.apk
```

Install, then **refresh the JSON now** (apk does not rewrite `/tmp/product_info.json` until next boot):

```sh
apk --network=no add --allow-untrusted --force-reinstall \
  /mnt/usb/GPIO/xmfh-init-script-1.0.0-r8.apk

grep -q ': v' /etc/banner || cat /usr/lib/xmfh/banner >> /etc/banner
grep ': v' /etc/banner
# expect: XMF-H FIRMWARE VERSION      : v25.12.5

ls -l /tmp/powermgt_daemon
ossdn-test boottimeproductinfo
ossdn-test productinfo
```

`boottimeproductinfo` talks to EEPROM / Freescale / LED / battery / OTDR / OCM (same as 15.05 boot). That is expected.

If **Freescale Ver** is still empty after that:

```sh
ossdn-test fslver
```

Paste the error number. Package already works, so this is the version command (register 0x01), not a missing bus.

### 11.6 What should be good after the change

| Before | After (expected) |
| --- | --- |
| `Firmware Ver`: `""` | `25.12.5` (from `/etc/banner`) |
| Hardware Rev / Serial / Freescale Package | unchanged (already filled) |
| `Freescale Ver`: `""` | fills if `ossdn-test fslver` prints a version; else stays empty (paste `fslver` error) |
| `OTDR.Firmware Ver` / `FPGA Ver` | can fill now that OCM/OTDR init works (`osa_cal`); need daemon socket |
| `OTDR.Emulator Ver` | stays `""` until musl `otdr_emu` exists |
| `OCM.Firmware Ver` | fills only if `OcmGetDREV` returns a string containing `Compiled` |

Next boot: r8 appends the banner once and waits for the daemon before writing JSON, so you should not need the manual `grep` / `cat` again.

`otdr_emu` / `gaugeSet` still skipped.

---

## Issue 12 — `ossdn-test led 1` still **1810** on enable and every brightness

**Status:** fix compiled (`libmraa` **2.2.0-r7**). Install on the board and re-run `ossdn-test led 1`.  
**Date:** 7 December 2026  
**`ossdn_test.c`:** not changed.

### 12.1 Symptom

```
ossdn-test led 1

Failed to Enable the LED Controller Error <1810>
LED :Turn on all LEDs white
Failed to set LED Brightness Error <1810>
… RED / BLUE / GREEN / YELLOW / off: same 1810 …
LED :Turn battery LED YELLOW
Failed to set LED Brightness Error <1810>
LED :Turn power LED GREEN
Failed to set LED Brightness Error <1810>
LED :Turn power WIFI LED BLUE
Failed to set LED Brightness Error <1810>
LED :Turn ALM LED RED
Failed to set LED Brightness Error <1810>
```

LED **init succeeded** (no **1801**). This is **not** the mixed log from issue 9 (there BAT / PWR / WIFI printed with no error). Now **every** PWM write, including those three, is **1810**.

### 12.2 What the issue is

**1810** is still `LED_WRITE_ERROR`: `device_write()` failed for a reason other than NACK **2751**. Enable writes LED chip **0x2b** through Freescale **0x21** (`0x00=0x40`, then `0x02=0x00`). Brightness writes 3-byte PWM to **0x18 / 0x15 / 0x12 / 0x0F**.

Issue 9 already got the bus open and remapped NACK. The remaining fail is **how libmraa 2.2.0 sends the Freescale frame**.

### 12.3 Why it happened

15.05 `mraa_i2c_write` used **`ioctl(I2C_RDWR)`** with one `i2c_msg` (slave address **0x21** + the whole `[len][seq]['w'][0x2b][reg][data][crc]` payload).

Issue 9 r6 replaced 2.2.0 SMBus `I2C_SMBUS_I2C_BLOCK_DATA` with a POSIX **`write()`** on `/dev/i2c-0`. That is **not** the 15.05 call. On kernel **6.12** mt7628:

- `write()` depends on `I2C_SLAVE` and I2C_FUNC_I2C
- SMBus block write (stock 2.2.0) could still complete some 9-byte PWM frames (BAT/PWR/WIFI looked OK)
- `write()` of the same 7-byte enable / 9-byte PWM fails → **2710** `I2C_MRAA_WRITE_ERROR` → printed **1810**

That is why the new log is **worse** than issue 9: r6 removed the SMBus path that partly worked, without matching 15.05 `I2C_RDWR`.

Do **not** change `ossdn_test.c`. The CLI already calls `LEDEnableController` / `LEDBrightness`.

### 12.4 What we changed (and why)

| File | Why |
| --- | --- |
| `feeds/packages/libs/libmraa/patches/041-i2c-raw-write-read-like-15.05.patch` | `mraa_i2c_write` now **I2C_RDWR** like 15.05 libmraa 0.8.0; keep read returning **0** on error. `PKG_RELEASE` **6 → 7** |

`libledinterface` **r2** is unchanged (retry / 100 kHz / NACK map). It needs **r7** underneath.

### 12.5 Actions (install / rebuild)

No firmware rebuild.

```
linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r7.apk
release/apk/libmraa-2.2.0-r7.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall \
  /mnt/usb/GPIO/libmraa-2.2.0-r7.apk
apk info libmraa
ossdn-test led 1
```

Keep `libledinterface-1.0-r2.apk` if it is already installed. After r7, `apk info libmraa` must show **2.2.0-r7**.

### 12.6 What should be good after the change

| Before (this log) | After (expected) |
| --- | --- |
| Enable **1810** | `LED Controller Enabled` (or **1813** if 0x21/0x2b still NACKs) |
| ALL colours **1810** | colour cycle with no brightness error |
| BAT / PWR / WIFI / ALM **1810** | those four lines with no **1810** |
| Visual: no PWM cycle | full brightness / colour sequence like 15.05 |

If enable still fails: `cat /var/log/LED.log` — **1813** is issue 8 electrical; leftover **1810** is CRC/length — paste the raw `device_write` code from the log.

`otdr_emu` / `gaugeSet` still skipped.

---

**OpenWrt:** v25.12.5 bringup  
**Related:** [error codes](./ossdn-test-error-codes.md) · [daemons](./ossdn-test-daemons.md) · [ossdn-test.md §7](./ossdn-test.md#7-troubleshooting) · [test plan](./ossdn-test-testplan.md) · [slave / peripherals](./ossdn-test-slave-peripherals.md)
