# ossdn-test troubleshooting (one issue at a time)

[← Back to Main README](../README.md) · [Build / run](./ossdn-test.md) · [Test plan](./ossdn-test-testplan.md) · [Source changes](./ossdn-test-source-changes.md) · [Slave / peripherals](./ossdn-test-slave-peripherals.md)

Living log of **runtime** `ossdn-test` problems on OpenWrt v25.12.5 bringup. Each issue is a numbered section: symptom → cause → steps to resolve → how to verify → leftover limits.

This is **not** the GCC 14 / musl compile list. Those edits are in [ossdn-test-source-changes.md](./ossdn-test-source-changes.md). `ossdn_test.c` itself was **not** changed for issue 1 or 2.

Add the next CLI failure as **issue 3**, then 4, … Do not mix issues in one section.

**Tree:** `openwrt25.12.5_bringup`  
**Device binary:** `/bin/ossdn-test` (APK `ossdntest`, `=m`)

---

## Issue 1 — `productinfo` error 1201 (empty `msg:`) and no auto file after reboot

**Status:** resolved on bringup by installing **`xmfh-init-script`** (does not require changing `ossdn_test.c`).  
**Date:** 24 November 2026

### 1.1 Symptom

```
ossdn-test productinfo
productinfo error: 1201
and msg:
```

After a reboot the same command failed again even if `boottimeproductinfo` had been run by hand earlier.

### 1.2 What 1201 means (do not change C for this)

| Item | Value |
| --- | --- |
| Code | **1201** = `PRODUCT_INFO_FAIL` in `libraries/i2cinterface/files/inc/product_info.h` |
| Call path | `ossdn-test productinfo` → `_productInfo()` → `ProductInfo()` in `common_i2c_operation.c` |
| What it does | **Only** `fopen("/tmp/product_info.json", "r")` and copy into a buffer |
| Empty `msg:` | On `fopen` failure the function sets 1201 and returns. The buffer stays zeros, so `%s` prints nothing |

Same as OpenWrt **15.05**. Not a musl/GCC bug. Do **not** edit `ossdn_test.c` to invent a JSON file.

`/tmp` is **tmpfs**. The cache is gone after every reboot unless something recreates it at boot.

### 1.3 Why it failed on bringup

On 15.05, `xmfh-init-script` (`START=99`) does two things that make `productinfo` work after reboot:

1. Seed a blank `/tmp/product_info.json`.
2. Run `ossdn-test boottimeproductinfo` (fills fields from I2C / instruments).

Bringup phase 3 had the CLI APK but **no init script**, so nothing ran those steps at boot.

A second trap: the **unmodified** 15.05 script has:

```sh
test -x /etc/init.d/otdr_emu.sh || exit 0
```

**before** `boottimeproductinfo`. `otdr_emu` is **blocked** on 25.12.5 (uClibc binary, no musl sources). Copying the 15.05 script unchanged would **exit** and still leave `productinfo` at 1201.

### 1.4 Steps to resolve

Do these in order. Do **not** rebuild or flash firmware unless you choose `=y` later.

#### Step A — Confirm it is 1201 (missing file), not a compile fail

On the **device** (UART **ttyS2 57600** if SSH is down):

```sh
which ossdn-test
ldd /bin/ossdn-test
ls -l /tmp/product_info.json
ossdn-test productinfo
```

| Result | Meaning |
| --- | --- |
| `ossdn-test: not found` | Install the CLI APK first ([ossdn-test-install.md](./ossdn-test-install.md)) |
| No `/tmp/product_info.json` and 1201 | This issue — continue |
| File exists but fields empty | Not 1201. `boottimeproductinfo` ran; a slave NACKed. Hardware / later issues |
| Segfault / musl missing `.so` | Compile/install, not this issue |

#### Step B — Prove the writer by hand (no reboot)

```sh
ossdn-test boottimeproductinfo
ls -l /tmp/product_info.json
cat /tmp/product_info.json
ossdn-test productinfo
```

**Expect:** file exists; `productinfo` prints JSON (not 1201). On a **bare LinkIt**, the file may still be the seed/sparse JSON and I2C errors are **N/A**. 1201 must be gone if the file is readable.

Reboot **without** init: the file is gone again. That is why auto-after-reboot needs step C.

#### Step C — Add boot init (`xmfh-init-script`)

Package path: `linkit/mypackages/application/xmfh-init-script`  
`.config`: `CONFIG_PACKAGE_xmfh-init-script=m` (APK, same as `ossdntest`)

Bringup script **keeps** 15.05 order, with only what 25.12.5 requires:

| 15.05 | Bringup |
| --- | --- |
| `test -x otdr_emu.sh \|\| exit 0` | **Skip** emu if missing; **do not exit** |
| Start `wifiwait.sh` | **Not started** (network left reset) |
| Start `imageflash.sh` | **Not started** (would write U-Boot / golden) |
| `gaugeSet`, flashers, `pwrmgt_daemonstchk` | Run only if the binary exists |
| GPIO export | Errors ignored (kernel 6.12 may already own the line) |
| Seed JSON + `boottimeproductinfo` | **Always** (if `ossdn-test` is installed) |

On the **build host**:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
./scripts/feeds update mypackages
./scripts/feeds update packages
./scripts/feeds install libmraa
./scripts/feeds install -a -p mypackages
make defconfig
grep CONFIG_PACKAGE_xmfh-init-script .config
# expect: CONFIG_PACKAGE_xmfh-init-script=m

# Host tools + toolchain are not in git (staging_dir is gitignored).
make -j"$(nproc)" tools/install
make -j"$(nproc)" toolchain/install

grep -E '^CONFIG_PACKAGE_xmfh-init-script=' .config
# must be =m (or =y). If "# is not set", tools/toolchain reset .config — restore and make defconfig.

make package/xmfh-init-script/compile V=s
ls -l bin/packages/mipsel_24kc/mypackages/xmfh-init-script-*.apk
```

`libdeflate-gzip: No such file` while compiling lua host is **missing host tools**, not a bug in the init script. See [ossdn-test.md §7.5](./ossdn-test.md#75-libdeflate-gzip-no-such-file-while-compiling-a-package).

If you skip `feeds update packages`, you will see `Ignoring feed 'packages' - index missing` and `No feed for package 'libmraa' found`. `xmfh-init-script` still installs from mypackages. That is explained in [ossdn-test.md §7.4](./ossdn-test.md#74-feeds-install-warnings-libmraa--index-missing).

On the **device** (CLI APK must already be installed):

```sh
# from the PC, if SSH works:
# scp bin/packages/mipsel_24kc/mypackages/xmfh-init-script-*.apk root@BOARD:/tmp/

apk add --allow-untrusted /tmp/xmfh-init-script-*.apk
/etc/init.d/xmfh-init-script enable
ls -l /etc/rc.d/S99xmfh-init-script
/etc/init.d/xmfh-init-script enabled && echo enabled
```

`postinst` already runs `enable`. Check the symlink anyway.

No SSH: copy the APK on a USB stick the same way as [ossdn-test-install.md](./ossdn-test-install.md), then `apk add` on the UART shell.

#### Step D — Reboot and test auto `productinfo`

```sh
reboot
# after login (UART):
ls -l /tmp/product_info.json
cat /tmp/product_info.json
ossdn-test productinfo
logread | grep -i xmfh
# console should also show: XMF-H init script completed. Execution time was N seconds.
```

**PASS:** `/tmp/product_info.json` exists **without** typing `boottimeproductinfo`. `productinfo` is **not** 1201.

**FAIL — still 1201:**

```sh
which ossdn-test
/etc/init.d/xmfh-init-script enabled
ls -l /etc/rc.d/S99xmfh-init-script
/etc/init.d/xmfh-init-script start
ls -l /tmp/product_info.json
```

| Check | Fix |
| --- | --- |
| `ossdn-test` missing | Install `ossdntest` APK, reboot again |
| Init not enabled | `/etc/init.d/xmfh-init-script enable` then reboot |
| Init not installed | Step C |
| `start` creates the file, reboot does not | Enable failed; rc.d symlink missing |
| File exists, 1201 gone, fields empty | Success for this issue. Empty OTDR/MCU keys wait on emu / power daemon |

### 1.5 What this does **not** fix

- OTDR / emulator version in the JSON (`otdr_emu` still blocked).
- Freescale / MCU version (`powermgt-daemon` not in bringup yet).
- Battery `gaugeSet enable4` (skipped until that package exists).
- Wi-Fi / SSH (network left reset).
- I2C NACK on a **bare** LinkIt (N/A, same as 15.05).

Do not run `ossdn-test otdr_fw` / `ocm_fw` / `sfp_fw` / `fslrst` as part of this issue.

### 1.6 Files touched for this issue

| Path | Role |
| --- | --- |
| `linkit/mypackages/application/xmfh-init-script/` | New package |
| `linkit/.config` | `CONFIG_PACKAGE_xmfh-init-script=m` |
| `ossdn_test.c` | **unchanged** |

---

## Issue 2 — `apk add xmfh-init-script` runs U-Boot/golden `rm` and starts Wi-Fi delay

**Status:** fixed in package **`xmfh-init-script` 1.0.0-r2**.  
**Date:** 26 November 2026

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

### 2.2 Cause

r1 installed **three** files under `/etc/init.d/`:

| File | Kind |
| --- | --- |
| `xmfh-init-script` | real `rc.common` (`START=99`) |
| `wifiwait.sh` | plain `#!/bin/sh` (not rc.common) |
| `imageflash.sh` | plain `#!/bin/sh` (not rc.common) |

`apk` post-install runs OpenWrt **`default_postinst`**, which **enables and starts every** `/etc/init.d/*` the package shipped. For a non-`rc.common` script, `enable` / `start` **runs the whole file**.

So `imageflash.sh` ran even though `start()` of `xmfh-init-script` never calls it. It always does `fw_setenv boot_success 1`, then `rm` of `/root/MCU/*` when env already says U-Boot/golden/config are current. If env had **not** matched, it would have tried `mtd write` of missing blobs.

`wifiwait.sh` then delayed and would enable the AP — against the network reset.

Not a bug in `ossdn_test.c`.

### 2.3 Steps to resolve

#### On the board **now** (r1 already installed)

Stop the Wi-Fi delay if it is still running, and remove the two scripts from init.d so reboot does not run them:

```sh
killall wifiwait.sh 2>/dev/null || true
rm -f /etc/init.d/wifiwait.sh /etc/init.d/imageflash.sh
ls /etc/init.d/xmfh-init-script /etc/rc.d/S99xmfh-init-script
```

`xmfh-init-script` itself stays. Reboot after that is safe for productinfo (issue 1). U-Boot env was only touched with `boot_success 1` if `fw_setenv` succeeded; the `rm` lines failed because those files were missing.

#### New APK (r2)

`wifiwait.sh` and `imageflash.sh` install to **`/usr/lib/xmfh/`**, not `/etc/init.d/`. Only `xmfh-init-script` is an init script. `start()` still does **not** call them.

On the **host**:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/xmfh-init-script/compile V=s
ls -l bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r2.apk
```

On the **device** (USB stick):

```sh
apk --network=no add --allow-untrusted /mnt/usb/xmfh-init-script-1.0.0-r2.apk
ls /etc/init.d/wifiwait.sh /etc/init.d/imageflash.sh
# expect: not found
ls /usr/lib/xmfh/wifiwait.sh /usr/lib/xmfh/imageflash.sh
# expect: present
```

If apk says the package is already installed, use:

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r2.apk
```

or `apk del xmfh-init-script` then add r2. After r2, delete leftover `/etc/init.d/wifiwait.sh` and `imageflash.sh` if they remain from r1.

### 2.4 Verify

```sh
# apk add of r2 must NOT print UBoot and GoldenImage or Broadcast of WiFi delayed
ls /etc/init.d/xmfh-init-script
test ! -e /etc/init.d/imageflash.sh
test ! -e /etc/init.d/wifiwait.sh
/etc/init.d/xmfh-init-script enabled && echo enabled
```

Reboot: `productinfo` still as in issue 1. No golden/U-Boot flash. Wi-Fi stays as you left it.

### 2.5 What this does **not** fix

- Empty OTDR / MCU JSON fields (emu / power daemon still missing).
- Network / SSH (left reset; `wifiwait.sh` is on disk but not started).
- `packages.adb` cache warnings with `--network=no` — ignore them.

### 2.6 Files touched

| Path | Role |
| --- | --- |
| `xmfh-init-script/Makefile` | `PKG_RELEASE:=2`; scripts → `/usr/lib/xmfh/` |
| `files/xmfh-init-script` | helper paths updated |
| `ossdn_test.c` | **unchanged** |

---

## Issue 3 — packed unit: empty product JSON and slave init errors (1701 / 1751 / 1801 / 1028 / 1253 / gpio14)

**Status:** classified 30 November 2026. Full map and steps: [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md).  
Do **not** change `ossdn_test.c`.

### 3.1 Symptom (packed XMF-H, slaves attached)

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

### 3.2 Cause (two stacks)

1. **I2C:** 1701 / 1751 / 1801 are all `mraa_i2c_init(0)` returning NULL. Bringup `.config` had `kmod-i2c-core` and `kmod-i2c-mt7628` **not set**, so `/dev/i2c-0` is missing. Empty product fields that come from EEPROM / Freescale I2C follow from that.
2. **UART + power socket:** 1028 / 1253 need `ttyS0`/`ttyS1` **and** `/tmp/powermgt_daemon`. `powermgt-daemon` is not in this image.
3. **GPIO:** `eventTest` opens sysfs **gpio14**. Init export errors are ignored. Full eventTest also needs gpio2 and `/dev/pcf857x`.

### 3.3 Steps

APKs are **built**. Copy to the board (USB stick / SCP) and install in this order — details in [slave / peripherals](./ossdn-test-slave-peripherals.md):

1. `kmod-i2c-core-6.12.94-r1.apk` then `kmod-i2c-mt7628-6.12.94-r1.apk` (from `linkit/bin/targets/ramips/mt76x8/packages/`). Confirm `/dev/i2c-0`.
2. `xmfh-init-script-1.0.0-r6.apk` then `/etc/init.d/xmfh-init-script start` (GPIO **512+N**, GPIO0 before hwrev — issues 4–6).
3. `powermgt-daemon-1.0.0-r1.apk` then start `/etc/init.d/powermgt_daemon`. Confirm `/tmp/powermgt_daemon`.
4. `ossdn-test boottimeproductinfo` then re-run the CLIs that failed.

Do **not** write these daemons yourself. They are the 15.05 programs, already in the feed and APK. Names and where they live: [slave / peripherals §C](./ossdn-test-slave-peripherals.md#c-powermgt-daemon-compiled-apk) (you do not write `/tmp/powermgt_daemon` either — that is a socket the process creates).

If a kmod apk refuses the running kernel, that image is not 6.12.94 from this tree — then a sysupgrade is required (ask). OTDR emu stays **blocked**.

### 3.4 Verify

After I2C is in the **running** image: `/dev/i2c-0` exists; battery / diag / LED no longer 1701/1751/1801. `powermgt` may still be 1028 until the daemon. `productinfo` 1201 stays gone; keys fill per layer in the slave doc.

---

## Issue 4 — kernel 6.12 GPIO sysfs uses chip base 512 (`invalid GPIO 0/14/17`)

**Status:** GPIO offset is in the package (**r4** logic, **r5** packaging). r4 apk did **not** replace the live init script — see **issue 5**. Do **not** change `ossdn_test.c`.  
**Date:** 1 December 2026

This is why init still failed **after** the new image and I2C kmods: sysfs GPIO is present, but the **numbers** 15.05 used are no longer valid.

### 4.1 Symptom (UART after `/etc/init.d/xmfh-init-script start`)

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

cat /sys/class/gpio/gpiochip*/base
  512
  544
  576

echo 0 >/sys/class/gpio/export     → invalid GPIO 0
echo 514 >/sys/class/gpio/export   → gpio514 appears (SoC GPIO 2)
echo 526 >/sys/class/gpio/export   → gpio526 (SoC GPIO 14)
echo 529 >/sys/class/gpio/export   → gpio529 (SoC GPIO 17)
```

`/sys/class/i2c-dev/` exists on this image (I2C kmods are in the flash). That is **not** this issue.

### 4.2 Cause

OpenWrt **15.05** (kernel 3.18) exported SoC line numbers **0, 2, 14, 17**. The first gpiochip base was **0**, so sysfs nodes were `/sys/class/gpio/gpio0` … `gpio17`.

OpenWrt **25.12.5** (kernel **6.12**) still has `CONFIG_GPIO_SYSFS=y`, but Linux now assigns a **global** number = `gpiochip.base + line`. On LinkIt mt7688:

| Chip | Base | Lines | Role |
| --- | --- | --- | --- |
| `gpiochip512` | **512** | 32 (SoC 0–31) | bank0 — XMF-H product GPIOs |
| `gpiochip544` | 544 | 32 | bank1 |
| `gpiochip576` | 576 | 32 | bank2 |

SoC GPIO **N** must be exported as **512+N**. Exporting `0`, `14`, or `17` is out of range → `export_store: invalid GPIO` and no `gpioN/` directory.

Init r3 still wrote those 15.05 numbers, so GPIO0 never pulsed (slave enable), GPIO14/2 never existed for `eventTest`, GPIO17 never existed for OTDR UART mux.

| 15.05 SoC line | 6.12 sysfs | Direction (same as 15.05) | Used for |
| --- | --- | --- | --- |
| 0 | **512** | out, pulse 0 then 1 | slave enable / reset |
| 2 | **514** | in | I2C interrupt (`eventTest`) |
| 14 | **526** | in, edge both | power button (`eventTest`) |
| 17 | **529** | out, 1 | OTDR UART select |

`cat /sys/kernel/debug/gpio` on the board matches this: `gpio-523` = SoC 11 (bootstrap), `gpio-550` = bank1 reset, `gpio-556` = wifi LED.

Cascade from missing GPIO0: I2C slaves can NACK even with `/dev/i2c-0` present → **2103** EEPROM, **2251** Freescale, **1720** optical switch, **1801** LED, **1701** battery, **1740** ADC/productinfo. **1028** is still the missing `powermgt-daemon` (issue 3). `pwrmgt_daemonstchk not installed` is the same.

### 4.3 Files affected and why

`ossdn_test.c` is **not** changed. Only the 15.05 hardcoded sysfs numbers.

| File | Why it had to change |
| --- | --- |
| `linkit/mypackages/application/xmfh-init-script/files/xmfh-init-script` | Boot exports GPIO 0/2/14/17. Must export **base+N** and write `gpio$(base+N)/{direction,value,edge}`. Detects lowest `gpiochip*` base with `ngpio >= 18` (512 on 6.12, 0 on 15.05). Writes `/tmp/xmfh_gpio_base` for the libraries. |
| `linkit/mypackages/application/xmfh-init-script/Makefile` | `PKG_RELEASE` **3 → 4** so apk can upgrade. |
| `linkit/mypackages/libraries/HwEventCallback/files/src/HardwareEventCallback.c` | `eventTest` opened `/sys/class/gpio/gpio14/value` and `gpio2/value`. Those nodes never exist on 6.12. Now opens `gpio(base+14)` / `gpio(base+2)` (`/tmp/xmfh_gpio_base` or `gpiochip512`). |
| `linkit/mypackages/libraries/HwEventCallback/Makefile` | `PKG_RELEASE` **1 → 2**. |
| `linkit/mypackages/libraries/otdrinterface/files/src/otdr_interface.c` | `OtdrSwitchUart()` did `echo … >/sys/class/gpio/gpio17/value`. Same offset for **17**. |
| `linkit/mypackages/libraries/otdrinterface/Makefile` | `PKG_RELEASE` **1 → 2**. |

Not changed: `ossdn_test.c`, I2C kmod `.config`, `powermgt-daemon` (still must be **installed** on the board).

### 4.4 What the tree now does

Init `gpio_setup N` exports sysfs **512+N** (on this board) and prints:

```
xmfh-init: gpiochip bank0 base=512
xmfh-init: SoC GPIO 0 -> sysfs gpio512 (base=512)
```

Libraries read `/tmp/xmfh_gpio_base` first, else `gpiochip512/base`, else `0`.

### 4.5 Install on the board (no full firmware rebuild)

After compiling the three packages (see below), copy APKs to USB/SCP:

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

Still required from issue 3: `powermgt-daemon-1.0.0-r1.apk` then `/etc/init.d/powermgt_daemon start`.

### 4.6 Verify

```sh
cat /tmp/xmfh_gpio_base
# expect 512

ls -d /sys/class/gpio/gpio512 /sys/class/gpio/gpio514 \
      /sys/class/gpio/gpio526 /sys/class/gpio/gpio529

cat /sys/class/gpio/gpio512/direction   # out
cat /sys/class/gpio/gpio512/value       # 1 after the init pulse
cat /sys/class/gpio/gpio514/direction   # in
cat /sys/class/gpio/gpio526/direction   # in
cat /sys/class/gpio/gpio529/direction   # out

# these must still fail:
echo 0 >/sys/class/gpio/export
```

Then `ossdn-test hwrev` / `boottimeproductinfo`. **2103 / 1701 / 1801** can clear once GPIO0 is high and I2C slaves ACK. **1028** stays until the power daemon. `eventTest` can open gpio526; full eventTest still needs `/dev/pcf857x`.

### 4.7 Compile (packages only, not firmware)

From `openwrt25.12.5_bringup/linkit`:

```sh
make package/xmfh-init-script/compile V=s
make package/HwEventCallback/compile V=s
make package/otdrinterface/compile V=s
```

---

## Issue 5 — apk left r4 as `.apk-new`; live init script still exports GPIO 0/14/17

**Status:** fixed in tree 1 December 2026 (`xmfh-init-script` **r5**).  
**Date:** 1 December 2026

### 5.1 Symptom (after installing r4 from USB)

```
apk ... xmfh-init-script-1.0.0-r4.apk
  (1/1) Upgrading xmfh-init-script (1.0.0-r3 -> 1.0.0-r4)
  Installing file to etc/init.d/xmfh-init-script.apk-new

/etc/init.d/xmfh-init-script start
  export_store: invalid GPIO 0
  /etc/rc.common: line 35: can't create /sys/class/gpio/gpio0/direction
  ...
cat /tmp/xmfh_gpio_base
  cat: can't open '/tmp/xmfh_gpio_base': No such file or directory
ls -d /sys/class/gpio/gpio512 ...
  No such file or directory
```

Package manager said **r4**. The running script was still the **old** one (line 35 = `gpio0/direction`, no `/tmp/xmfh_gpio_base`). That file is only written by the r4 GPIO-base code.

### 5.2 Cause

apk treats files under `/etc/` as config. If the on-board `/etc/init.d/xmfh-init-script` differs from the package (it does — every GPIO edit), the new file is installed as:

```
/etc/init.d/xmfh-init-script.apk-new
```

and the live path is left unchanged. `default_postinst` then **starts** that old script, so you still see `invalid GPIO 0`. `libhweventcallback` r2 / `libotdrinterface` r2 **did** replace (they live under `/usr/lib`, not `/etc`).

This is the same class of bug as init **r1** running `imageflash` because helpers sat in `/etc/init.d/`.

### 5.3 Immediate workaround (r4 already on the stick)

```sh
ls -l /etc/init.d/xmfh-init-script*
# expect: xmfh-init-script  and  xmfh-init-script.apk-new

mv -f /etc/init.d/xmfh-init-script.apk-new /etc/init.d/xmfh-init-script
chmod 755 /etc/init.d/xmfh-init-script
grep XMFH_GPIO_BASE /etc/init.d/xmfh-init-script
/etc/init.d/xmfh-init-script start
cat /tmp/xmfh_gpio_base
# expect 512
ls -d /sys/class/gpio/gpio512 /sys/class/gpio/gpio514 /sys/class/gpio/gpio526 /sys/class/gpio/gpio529
```

### 5.4 Files changed in r5 (so this does not happen again)

| File | Why |
| --- | --- |
| `files/xmfh-boot` | Full START=99 body (GPIO **512+N**). Installed to **`/usr/lib/xmfh/xmfh-boot`**. apk always overwrites `/usr/lib`. |
| `files/xmfh-init-script` | Thin wrapper: `start()` runs `/usr/lib/xmfh/xmfh-boot start`. |
| `Makefile` | `PKG_RELEASE` **4 → 5**. `preinst` deletes the live `/etc/init.d/xmfh-init-script` so apk extracts onto the real path instead of `.apk-new`. `postinst` still `mv`s `.apk-new` if it appears. |

`ossdn_test.c` unchanged. Libs r2 unchanged.

### 5.5 Install r5

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r5.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r5.apk
ls -l /usr/lib/xmfh/xmfh-boot /etc/init.d/xmfh-init-script
grep XMFH_GPIO_BASE /usr/lib/xmfh/xmfh-boot
/etc/init.d/xmfh-init-script start
cat /tmp/xmfh_gpio_base
# expect 512 and console: SoC GPIO 0 -> sysfs gpio512
```

If apk `post-upgrade` still prints `invalid GPIO 0` **during** the upgrade, that is the old script starting before `preinst` finishes — run `start` once more after apk returns OK.

### 5.6 Verify

| Check | Pass |
| --- | --- |
| `apk info xmfh-init-script` | `1.0.0-r5` |
| `head /etc/init.d/xmfh-init-script` | wrapper mentioning `/usr/lib/xmfh/xmfh-boot` |
| `/tmp/xmfh_gpio_base` | `512` |
| `ls /sys/class/gpio/gpio512` | directory exists |
| kernel | no new `invalid GPIO 0` after the post-apk `start` |

**1028** / `pwrmgt_daemonstchk not installed` stay until `powermgt-daemon` is installed (issue 3).

---

## Issue 6 — GPIO 512 works; remaining codes are I2C mraa + missing power daemon

**Status:** GPIO path (issues 4–5) **verified on the board** 1 December 2026. Remaining errors are a different stack. Init **r6** pulses GPIO0 *before* `hwrev` and logs `/dev/i2c-0`. Do **not** change `ossdn_test.c`.  
**Date:** 1 December 2026

### 6.1 What the r5 log actually proved (pass)

```
xmfh-init: gpiochip bank0 base=512
xmfh-init: SoC GPIO 0 -> sysfs gpio512 (base=512)
xmfh-init: SoC GPIO 14 -> sysfs gpio526 (base=512)
xmfh-init: SoC GPIO 2 -> sysfs gpio514 (base=512)
xmfh-init: SoC GPIO 17 -> sysfs gpio529 (base=512)
cat /tmp/xmfh_gpio_base   → 512
```

No `invalid GPIO 0/14/17`. apk installed r5 (not `.apk-new`). `grep XMFH_GPIO_BASE` showing `XMFH_GPIO_BASE=0` is the **default** at the top of `xmfh-boot`; `start()` overwrites it with 512. That line is not a bug.

### 6.2 What is still failing, and what each code really is

| Console | Code | Real meaning |
| --- | --- | --- |
| EEPROM Hardware Revision Failed | **2103** | `getEEPROMHardRev()` **rewrites every** `EEPROMPageRead` failure to 2103. So this is **not** proof of a successful I2C open. It can be `mraa_i2c_init(0)==NULL` (**2100**), NACK (**2104**), or a real read fail. |
| PwrMgtMCU Slave Device | **2251** | `FreescaleInit()`: `mraa_i2c_init(0)` returned **NULL** |
| Optical Switch Enable Failed | **1720** | `set_bits()`: `mraa_i2c_init(0)` returned **NULL** |
| Failed to Initialize Error | **1801** | `LEDInit()`: `mraa_i2c_init` NULL |
| BatteryAPIInit | **1701** | `mraa_i2c_init(0)` NULL |
| Failed to set the Address | (battery follow-on) | no I2C context |
| Health Check Bit Sign: 0 0 0 0 0 0 0 0 | — | every I2C peripheral failed |
| Boottime Productinfo error | **1740** | `GetADCVcc()`: `mraa_i2c_init(0)` NULL (`ADC_INIT_ERROR`) |
| empty product JSON | — | writers never filled slaves |
| OTDR Power off failed | **1028** | `OtdrInterfaceInit` needs UART **and** `/tmp/powermgt_daemon` |
| `pwrmgt_daemonstchk not installed` | — | `powermgt-daemon` APK still not on the board |

r5 still ran **`hwrev` before GPIO0**. On 15.05, `gpio0` already existed so EEPROM could be live. On 6.12 the slave-enable pin is not driven until we export **512**. That order is wrong for this kernel.

### 6.3 Two remaining stacks (do not mix)

```
A. mraa I2C bus 0   → 2103 / 2251 / 1720 / 1801 / 1701 / 1740
   needs: /dev/i2c-0  +  GPIO0 high (gpio512)  +  ACK from 0x56 / 0x21 / …

B. powermgt-daemon   → 1028  and  pwrmgt_daemonstchk skip
   APK: linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk
```

### 6.4 Files changed in r6

| File | Why |
| --- | --- |
| `files/xmfh-boot` | Pulse SoC GPIO 0 **before** `hwrev`; `sleep 1`; print whether `/dev/i2c-0` exists |
| `Makefile` | `PKG_RELEASE` **5 → 6** |

No C changes. `ossdn_test.c` unchanged (still maps all EEPROM fails to 2103).

### 6.5 Install r6 + power daemon

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r6.apk
linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/xmfh-init-script-1.0.0-r6.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/powermgt-daemon-1.0.0-r1.apk
/etc/init.d/powermgt_daemon enable
/etc/init.d/powermgt_daemon start
ls -l /tmp/powermgt_daemon
/etc/init.d/xmfh-init-script start
```

Expect console: `SoC GPIO 0 -> sysfs gpio512` **then** either `xmfh-init: /dev/i2c-0 present` or `MISSING`, **then** `hwrev`.

### 6.6 Classify on the board (run these)

```sh
ls -l /dev/i2c-0
ls /sys/class/i2c-dev
lsmod | grep -E 'i2c_dev|i2c_mt762'
cat /sys/class/gpio/gpio512/value
ls -l /tmp/powermgt_daemon
```

| Result | Next |
| --- | --- |
| No `/dev/i2c-0` | I2C kmod not in this **running** kernel. Image has `kmod-i2c-core` + `kmod-i2c-mt7628` selected `=y` in bringup `.config`; this flash may predate that. Need those kmods in the image (sysupgrade) or matching kmod APKs. |
| `/dev/i2c-0` exists, still 2251/1701 | mraa opened the adapter? Unlikely if 2251 is init NULL. Check `logread` / `dmesg \| grep -i i2c`. GPIO512 should be **1**. |
| `/dev/i2c-0` + gpio512=1, 2103 but **not** 2251 | I2C open works; EEPROM 0x56 NACK. Hardware / still-reset slave. |
| `/tmp/powermgt_daemon` missing | 1028 until daemon is running |

---

## Issue 7 — `/dev/i2c-0` exists but `mraa_i2c_init(0)` is still NULL (no `/dev/mem`)

**Status:** GPIO + I2C node + power socket **verified**. 1028 is gone (`OTDR Powered off.`). Remaining 2103/2251/1720/1801/1701/1740 are libmraa, not missing `/dev/i2c-0`.  
**Date:** 1 December 2026

### 7.1 What r6 + daemon proved

```
xmfh-init: SoC GPIO 0 -> sysfs gpio512
xmfh-init: /dev/i2c-0 present
ls -l /dev/i2c-0     → crw------- 89,0
ls -l /tmp/powermgt_daemon  → srwxr-xr-x  (Unix socket)
OTDR Powered off.    → 1028 gone
```

`/etc/init.d/powermgt_daemon enable` printing `Usage: ... {start|stop}` is expected: that script is **not** `rc.common`. `start` is the right command. The binary is running (socket exists).

### 7.2 Cause

libmraa 2.2.0 `mtk_common()` (LinkIt) **opens `/dev/mem`** and mmaps GPIOMODE before it will even describe I2C bus 0. If that mmap fails, `mraa_mtk_linkit()` returns NULL → platform is `Unknown` with **zero I2C buses** → `mraa_i2c_init(0)` is NULL.

This kernel has **`CONFIG_DEVMEM is not set`**. There is no `/dev/mem`. 15.05 had it.

I2C pins are already muxed in DTS (`&i2c { status = "okay"; pinctrl-0 = <&i2c_pins>; }`). mraa does **not** need `/dev/mem` to `open("/dev/i2c-0")`.

2103 is still a masked code (`getEEPROMHardRev` rewrites every EEPROM fail to 2103), including mraa init 2100.

### 7.3 Files changed

| File | Why |
| --- | --- |
| `feeds/packages/libs/libmraa/patches/040-linkit-i2c-without-devmem.patch` | If `/dev/mem` mmap fails, still build the LinkIt board with I2C bus 0. Pinmux mmap becomes a no-op. |
| `feeds/packages/libs/libmraa/Makefile` | `PKG_RELEASE` **4 → 5** |

Do **not** enable `CONFIG_DEVMEM` (that needs a full kernel/firmware rebuild). Do **not** change `ossdn_test.c`.

### 7.4 Install patched libmraa (overlay; libs are `=y` in squashfs)

```
linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r5.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/libmraa-2.2.0-r5.apk
ls -l /dev/mem /dev/i2c-0
/etc/init.d/xmfh-init-script start
logread | grep -i mraa | tail
```

Expect: no 2251/1701/1801 if mraa can open `/dev/i2c-0`. 2103 remaining after that would be a real EEPROM NACK (slave 0x56).

`otdr_emu` / `gaugeSet` still skipped.

---

## Issue 8 — libmraa opens I2C; every slave **NACKs** (2751 / 1786 / 1813 / 1718 / 1743)

**Status:** issue 7 **verified** on the board (libmraa 2.2.0-r5). Init errors 2251/1720/1801/1701/1740 are **gone**. New codes are NACK/read after a successful bus open.  
**Date:** 1 December 2026

### 8.1 What changed vs r4-era log (this is progress)

| Before libmraa r5 | After r5 | Meaning |
| --- | --- | --- |
| 2251 `FSCALE_INIT` (mraa_i2c_init NULL) | **2751** `DEVICE_I2C_NACK_ERROR` | Freescale init **worked**; slave 0x21 **NACKed** the transfer |
| 1720 `OP_SW_INIT` | **1786** `OP_NACK_ERROR` | optical-switch I2C open **worked**; NACK |
| 1801 `LED_INIT` | **1813** `LED_NACK_ERROR` | `LEDInit` **worked**; `LEDEnableController` NACK |
| 1701 `BATTERYAPI_INIT` | **1718** `BATTERYAPI_NACK_ERROR` | battery init **worked**; charge-cycle / charger-temp NACK |
| 1740 `ADC_INIT` | **1743** `ADC_READ_WORD_ERROR` | ADC init **worked**; word read failed |
| 2103 EEPROM | 2103 still | `getEEPROMHardRev` still **rewrites** every fail (including **2104** NACK) to 2103 |
| 1028 OTDR | **OTDR Powered off.** | still good |

GPIO 512+N, `/dev/i2c-0`, and `/tmp/powermgt_daemon` remain good.

### 8.2 Cause

Software can **open** `/dev/i2c-0` and set a 7-bit address. Nothing on the wire **ACKs**. Typical reasons, in order:

1. **Slaves held in reset / unpowered** — SoC GPIO0 (sysfs **gpio512**) is the 15.05 slave-enable pulse. Confirm `gpio512/value` is **1** after init.
2. **I2C pins not in I2C mode** — 15.05 libmraa remuxed GPIO4/5 via `/dev/mem`. This kernel has no `/dev/mem`; DTS `&i2c { pinctrl-0 = <&i2c_pins>; }` must hold. If pinctrl did not apply, SDA floats and every address NACKs.
3. Real empty bus / disconnected packed-unit harness (less likely if this unit worked on 15.05).

Do **not** change `ossdn_test.c`. Do **not** enable `CONFIG_DEVMEM` unless you ask for a kernel rebuild.

### 8.3 Files (init r7, diagnostics only)

| File | Why |
| --- | --- |
| `xmfh-boot` | After GPIO0 pulse: `sleep 2`; print `gpio512` value (expect **1**) |
| `xmfh-init-script` Makefile | `PKG_RELEASE` **6 → 7** |

### 8.4 Install r7 and classify on the board

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r7.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/GPIO/xmfh-init-script-1.0.0-r7.apk
/etc/init.d/xmfh-init-script start
cat /sys/class/gpio/gpio512/value
# expect 1

# pinmux: I2C should own GPIO4/5
ls /sys/kernel/debug/pinctrl 2>/dev/null
cat /sys/kernel/debug/pinctrl/*/pinmux-pins 2>/dev/null | grep -iE 'i2c|gpio4|gpio5'
dmesg | grep -i i2c | tail
```

| Result | Next |
| --- | --- |
| gpio512 is **0** | enable pulse did not stick; re-run `echo 1 > /sys/class/gpio/gpio512/value` then `ossdn-test hwrev` |
| gpio512 is **1**, pinmux not i2c | kernel pinctrl did not mux GPIO4/5 — that needs a DTS/pinctrl fix (ask; may need a new image) |
| gpio512 is **1**, pinmux is i2c, still 2751/1718 | slaves still NACK: power/harness/address. Same 15.05 addresses (EEPROM **0x56**, Freescale **0x21**) |

---

**OpenWrt:** v25.12.5 bringup  
**Related:** [ossdn-test.md §7](./ossdn-test.md#7-troubleshooting) · [test plan](./ossdn-test-testplan.md) · [slave / peripherals](./ossdn-test-slave-peripherals.md)
