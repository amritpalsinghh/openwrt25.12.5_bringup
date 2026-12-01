# ossdn-test — slave / peripheral readout (packed XMF-H)

[← Back to Main README](../README.md) · [Build / run](./ossdn-test.md) · [Troubleshooting log](./ossdn-test-troubleshooting.md) · [Test plan](./ossdn-test-testplan.md) · [Phase 4](./project-phases.md)

**Date:** 1 December 2026 (GPIO sysfs **base+N**; install init **r5** — r4 stayed as `.apk-new`)  
**Tree:** `openwrt25.12.5_bringup`  
**Board:** packed XMF-H (LinkIt + slaves). This is **not** a compile fail and **not** `ossdn_test.c`.

The CLI starts. Product JSON exists (so issue 1 / 1201 is gone). Commands that must **talk to slaves** still return empty fields or init errors until you **install** the pieces below on the running board.

Do not edit `ossdn_test.c` to invent slave data.

### Implemented in the bringup tree (30 Nov 2026)

| Piece | Status | Artifact |
| --- | --- | --- |
| GPIO 0 / 2 / 14 / 17 export as **gpiochip base + N** (6.12: 512/514/526/529); GPIO0 before `hwrev` | **Done** (`xmfh-init-script` **r6**; body in `/usr/lib/xmfh/xmfh-boot`) | `linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r6.apk` |
| `powermgt-daemon` + `pwrmgt_daemonstchk` | **Done** (`=m`) | `linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk` |
| I2C kmods `kmod-i2c-core` `kmod-i2c-mt7628` | **Selected `=y`**, kernel rebuilt so `/dev/i2c-0` can exist | `linkit/bin/targets/ramips/mt76x8/packages/kmod-i2c-*-6.12.94-r1.apk` |
| `otdr_emu` | **Not implemented** | uClibc, no musl sources |

**You still need to copy those APKs onto the board and install them.** I2C kmods must match kernel **6.12.94**. If `apk add` of a kmod refuses the version, a full sysupgrade is required (ask for that separately). Firmware image was **not** rebuilt.

---

## 1. What you saw

```text
ossdn-test productinfo
  → JSON with all keys empty (Firmware Ver, Hardware Rev, Freescale, Serial, OTDR, OCM)

ossdn-test powermgt
  → ERROR: otdr Init Error: 1028

ossdn-test i2c_read_timeout readTimeout
  → nothing useful (wrong arguments)

ossdn-test batterymanagement 1 3
  → ERROR: BatteryAPIInit Error no: 1701

ossdn-test diagdata
  → Error: GetDiagnosticsData Error No: 1751

ossdn-test osa_cal / osa_set_cal / osa_reset_cal
  → ERROR: OCMinit Error no: 1253
  → (cleanup) OTDRdeinit 1029

ossdn-test mirror 1
  → Failed to Initialize Error <1801>
  → API: LEDWifiMirroring status:1871

ossdn-test eventTest
  → ERROR!! Can't open :/sys/class/gpio/gpio14/value Ret:-1
  → Hardware Event Init Failed [1]
```

---

## 2. Map: command → code → what it actually needs

| Command | Code | Meaning | Bus / file | Why it failed on this image |
| --- | --- | --- | --- | --- |
| `productinfo` (empty keys, **not** 1201) | `ProductInfo()` reads `/tmp/product_info.json` | File exists; writer did not fill slaves | I2C EEPROM + Freescale + OTDR/OCM | Seed JSON from init. `boottimeproductinfo` cannot fill without I2C / UART / daemon |
| `powermgt` | `OtdrInterfaceInit()` first | **1028** `OTDR_INIT_FAILED` | UART `ttyS0` **and** Unix socket `/tmp/powermgt_daemon` | No `powermgt-daemon`. Init also needs serial. Missing emu is a later OTDR-scan issue |
| `batterymanagement` | `mraa_i2c_init(0)` | **1701** `BATTERYAPI_INIT_ERROR` | `/dev/i2c-0`, slave **0x21** | `kmod-i2c-core` / `kmod-i2c-mt7628` **not** in the running image |
| `diagdata` | `mraa_i2c_init(0)` | **1751** `DIAG_INIT_ERROR` | I2C **0x49** mux + **0x37** ADC | Same missing I2C adapter |
| `mirror` | `LEDInit()` then `LEDWifiMirroring()` | **1801** then **1871** | I2C bus 0, Freescale **0x21** | 1801 = `mraa_i2c_init` NULL. 1871 = LED context still NULL (`FSL_INIT_ERROR`) |
| `osa_cal` / set / reset | `OcmInterfaceInit()` | **1253** `OCM_INIT_ERROR` | UART `ttyS1` **and** `/tmp/powermgt_daemon` | Same power-socket gap as 1028. **1029** on cleanup = OTDR was never inited |
| `eventTest` | `open(gpio(base+14)/value)` | GPIO 14 missing | sysfs **gpio526** on 6.12 (also **514**, then `/dev/pcf857x`) | r3 exported 15.05 numbers 0/14/17 → kernel `invalid GPIO`. r4 uses 512+N |
| `i2c_read_timeout` | usage / numeric timeout | Not a slave read | config file only | Needs a **number**, not the word `readTimeout` |

1701 / 1751 / 1801 together mean: **libmraa never opened I2C bus 0**. Fix the kernel I2C adapter before chasing individual chips.

1028 / 1253 together mean: **OTDR/OCM init also requires the power-management socket**, even if UART nodes exist.

---

## 3. Two independent stacks (do not mix)

```text
                    ┌─ I2C /dev/i2c-0  (mraa bus 0)
                    │    EEPROM, Freescale 0x21, LED, battery, diag ADC,
                    │    IO expander, productinfo Hardware Rev / Serial
LinkIt 7688 ────────┤
                    │
                    └─ UART + Unix socket
                         ttyS0 = OTDR, ttyS1 = OCM, ttyS2 = console
                         /tmp/powermgt_daemon = powermgt-daemon
                         /tmp/ii_vi_otdr_emu  = otdr_emu  (blocked)
```

GPIO 0 (out, 1) is the 15.05 **slave enable / reset** line. GPIO 14 is the power button. GPIO 2 is the I2C interrupt used by `eventTest`. On kernel 6.12 those are sysfs **512 / 526 / 514** (gpiochip base 512). See [troubleshooting issue 4](./ossdn-test-troubleshooting.md#issue-4--kernel-612-gpio-sysfs-uses-chip-base-512-invalid-gpio-01417).

---

## 4. Prove it on the board (UART ttyS2 57600)

Run this **before** changing C. Classify missing **adapter** vs missing **chip** vs missing **daemon**.

```sh
# --- I2C adapter (must exist for 1701/1751/1801) ---
ls -l /dev/i2c-*
lsmod | grep -E 'i2c_dev|i2c_mt7621|i2c_mt7628'
dmesg | grep -i i2c | tail -20

# --- GPIO used by init + eventTest (6.12 = gpiochip base 512 + SoC line) ---
ls /sys/class/gpio/
cat /sys/class/gpio/gpiochip*/base
cat /tmp/xmfh_gpio_base
ls -l /sys/class/gpio/gpio512 /sys/class/gpio/gpio514 /sys/class/gpio/gpio526 /sys/class/gpio/gpio529
ls -l /dev/pcf857x

# --- UART + power daemon (must exist for 1028/1253) ---
ls -l /dev/ttyS0 /dev/ttyS1 /dev/ttyS2
ls -l /tmp/powermgt_daemon /tmp/ii_vi_otdr_emu
ps | grep -E 'powermgt|pwrmgt|otdr_emu'

# --- init actually ran ---
ls -l /etc/rc.d/S99xmfh-init-script /tmp/product_info.json
cat /tmp/product_info.json
logread | grep -i xmfh
```

| Check | What it means |
| --- | --- |
| No `/dev/i2c-0` | Image has **no** I2C kmods. `mraa_i2c_init(0)` is NULL → 1701 / 1751 / 1801. New sysupgrade required |
| `/dev/i2c-0` exists, still 1701 | Pinmux / GPIO0 / NACK. Run §6 then `ossdn-test hwrev` / `IO_EXP2` |
| No `/tmp/powermgt_daemon` | **1028** / **1253** until `powermgt-daemon` is installed and started |
| No `gpio512` / `gpio526` (only `gpiochip*`) | Kernel rejected 15.05 numbers, or r4 stayed as `.apk-new` (issue 5). Install init **r5**. Do **not** `echo 0` / `echo 14` |
| No `/dev/pcf857x` | `eventTest` still fails after GPIO (15.05 custom node; not in this kernel yet) |
| Empty JSON, file exists | 1201 is fixed. Fields wait on I2C + daemon + (OTDR emu for emu keys) |

---

## 5. Solution (do in this order)

Do **not** rebuild firmware until step B. Do **not** invent a musl `otdr_emu`.

### A. Init r5 + GPIO on the running board (kernel 6.12 numbers)

Install **r6** (GPIO **512+N**, pulse GPIO0 **before** `hwrev`, log `/dev/i2c-0`). Board already proved r5 numbering — [issue 6](./ossdn-test-troubleshooting.md#issue-6--gpio-512-works-remaining-codes-are-i2c-mraa--missing-power-daemon).

```
linkit/bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r6.apk
linkit/bin/packages/mipsel_24kc/mypackages/libhweventcallback-1.0-r2.apk
linkit/bin/packages/mipsel_24kc/mypackages/libotdrinterface-1.0-r2.apk
```

```sh
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/xmfh-init-script-1.0.0-r6.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/libhweventcallback-1.0-r2.apk
apk --network=no add --allow-untrusted --force-reinstall /mnt/usb/libotdrinterface-1.0-r2.apk
/etc/init.d/xmfh-init-script start
cat /tmp/xmfh_gpio_base
ls -d /sys/class/gpio/gpio512 /sys/class/gpio/gpio514 /sys/class/gpio/gpio526 /sys/class/gpio/gpio529
```

Or export by hand if you are not rebooting yet. **Do not** export 0/2/14/17 — kernel 6.12 rejects them (`invalid GPIO`).

```sh
echo 512 >/sys/class/gpio/export
echo out >/sys/class/gpio/gpio512/direction
echo 0  >/sys/class/gpio/gpio512/value
echo 1  >/sys/class/gpio/gpio512/value

echo 526 >/sys/class/gpio/export
echo in   >/sys/class/gpio/gpio526/direction
echo both >/sys/class/gpio/gpio526/edge

echo 529 >/sys/class/gpio/export
echo out >/sys/class/gpio/gpio529/direction
echo 1  >/sys/class/gpio/gpio529/value

echo 514 >/sys/class/gpio/export
echo in >/sys/class/gpio/gpio514/direction
```

If `export` prints `Device or resource busy`, the line is already claimed — `ls` the `gpioN` directory. `Invalid argument` on **0/14/17** is expected; use **512+N**.

Then the 15.05 bring-up **order** (skips Wi-Fi / imageflash):

```sh
ossdn-test hwrev
ossdn-test sw3_check
ossdn-test IO_EXP2 kl02
ossdn-test fslslavechk
ossdn-test IO_EXP2 powr607
ossdn-test op_sw_en
ossdn-test boottimeproductinfo
cat /tmp/product_info.json
ossdn-test productinfo
```

`i2c_read_timeout` is **not** a read of a slave. It only stores a millisecond timeout:

```sh
ossdn-test i2c_read_timeout 1000
# wrong:  ossdn-test i2c_read_timeout
# wrong:  ossdn-test i2c_read_timeout readTimeout
```

Without `/dev/i2c-0`, A cannot fill product JSON or pass battery / LED / diag. Go to B.

### B. I2C kmods (compiled; install on the board)

15.05 used `kmod-i2c-ralink`. On mt76x8 25.12.5 that driver is **`kmod-i2c-mt7628`** plus **`kmod-i2c-core`** (`/dev/i2c-0`). LinkIt DTS already has `&i2c { status = "okay"; }`.

Host APKs (same kernel **6.12.94** as this tree):

```
linkit/bin/targets/ramips/mt76x8/packages/kmod-i2c-core-6.12.94-r1.apk
linkit/bin/targets/ramips/mt76x8/packages/kmod-i2c-mt7628-6.12.94-r1.apk
```

On the **device** (USB stick or SCP; `--network=no` if offline):

```sh
apk --network=no add --allow-untrusted /mnt/usb/kmod-i2c-core-6.12.94-r1.apk
apk --network=no add --allow-untrusted /mnt/usb/kmod-i2c-mt7628-6.12.94-r1.apk
ls -l /dev/i2c-0
lsmod | grep i2c
ossdn-test batterymanagement 1 3
ossdn-test diagdata
ossdn-test mirror 0
ossdn-test boottimeproductinfo
ossdn-test productinfo
```

If apk says the kmod does not match the running kernel, this board was flashed from a **different** image — then you need a full sysupgrade (ask; not done here).

**Expect after B (packed unit):** 1701 / 1751 / 1801 gone if GPIO0 is high. Hardware Rev / Serial can fill. **Freescale Ver**, **OTDR**, **OCM** keys can still be empty until C.

### C. `powermgt-daemon` (compiled APK)

You **do not write** this daemon. It is the same 15.05 power-management program, already in the bringup feed and built as an APK. Install that APK; do not create the files by hand.

Three different names (easy to mix up):

| Name | What it is | You write it? | Where it is |
| --- | --- | --- | --- |
| `powermgt-daemon` | C program (the real daemon) | **No** | **Host source:** `openwrt25.12.5_bringup/linkit/mypackages/application/powermgt-daemon/` (copied from `openwrt25_12_5/mypackages/…`, originally 15.05). **Host APK:** `linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk`. **On the board after `apk add`:** `/bin/powermgt-daemon` |
| `/etc/init.d/powermgt_daemon` | small **start/stop** shell script (underscore, not hyphen) | **No** — inside the same APK (`files/config/powermgt_daemon`) | On the board only **after** `apk add`. `start` launches `/bin/powermgt-daemon` |
| `/etc/pwrmgt_daemonstchk` | loop that restarts the daemon if it dies | **No** — inside the same APK (`files/config/pwrmgt_daemonstchk`) | `/etc/pwrmgt_daemonstchk` after install. `xmfh-init-script` starts it at boot **if this file exists** |
| `/tmp/powermgt_daemon` | **Unix socket**, not a script | **No** | Appears **only while the daemon process is running**. `ossdn-test powermgt` connects here. If `ls` says missing, the process is not up |

On a board that has **only** `ossdntest` today, **none** of these are present until you install the APK. Check:

```sh
ls -l /bin/powermgt-daemon /etc/init.d/powermgt_daemon /etc/pwrmgt_daemonstchk /tmp/powermgt_daemon
# before apk: all "No such file"
```

Package path: `linkit/mypackages/application/powermgt-daemon` (`CONFIG_PACKAGE_powermgt-daemon=m`). APK:

```
linkit/bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk
```

If that APK is missing on the host, compile (already done once in this tree):

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/powermgt-daemon/compile
ls -l bin/packages/mipsel_24kc/mypackages/powermgt-daemon-*.apk
```

Install **after** I2C kmods (the daemon talks I2C + UART):

```sh
apk --network=no add --allow-untrusted /mnt/usb/powermgt-daemon-1.0.0-r1.apk
ls -l /bin/powermgt-daemon /etc/init.d/powermgt_daemon /etc/pwrmgt_daemonstchk
/etc/init.d/powermgt_daemon start
/etc/pwrmgt_daemonstchk >/dev/null 2>&1 &
ls -l /tmp/powermgt_daemon
```

Then:

```sh
ls -l /tmp/powermgt_daemon
ossdn-test fslslavechk
ossdn-test powermgt          # should reach the 1/2/3/0 menu, not 1028
ossdn-test boottimeproductinfo
ossdn-test productinfo       # Freescale Ver / Package can fill
```

OCM cal still needs a live OCM on **ttyS1**. Do not run `osa_set_cal` / `osa_reset_cal` unless you intend to write calibration.

### D. Still blocked or later

| Item | Commands | Why |
| --- | --- | --- |
| `otdr_emu` | OTDR scan, emu keys in JSON, `/tmp/ii_vi_otdr_emu` | uClibc binary, **no musl sources**. Do not rewrite |
| `gaugeSet enable4` | 15.05 battery enable path | Package not in bringup; battery **CLI** can still work over I2C after B |
| `/dev/pcf857x` | full `eventTest` (SFP / MF after GPIO14) | 15.05 custom node. In-tree `kmod-gpio-pcf857x` is a gpiochip, **not** that device node |
| Network / SSH | Wi-Fi | Left reset; use UART |

---

## 6. After each layer — what “right information” looks like

| Layer | `productinfo` | I2C CLIs | OTDR/OCM CLIs | `eventTest` |
| --- | --- | --- | --- | --- |
| Now (file only) | JSON exists, keys `""` | 1701 / 1751 / 1801 | 1028 / 1253 | gpio14/gpio526 missing until r4 |
| B I2C in image + GPIO0 as **gpio512** | Hardware Rev / Serial can fill | battery / diag / LED / mirror | still 1028 / 1253 | gpio526 maybe; `/dev/pcf857x` still missing |
| C power daemon | Freescale Ver / Package | same | `powermgt` menu; OCM if ttyS1 live | same |
| emu sources (not invented) | OTDR Firmware / Emulator / FPGA | — | OTDR scan like 15.05 | — |

---

## 7. What this is **not**

- Not issue 1 (1201 / missing JSON). That is already the empty seed file.
- Not a musl/GCC bug in `ossdn_test.c`.
- Not “slaves are disconnected” until `/dev/i2c-0` exists — you cannot tell NACK from no adapter until B.
- Not a reason to run `otdr_fw` / `ocm_fw` / `sfp_fw` / `fslrst`.

---

## 8. Related

| File | Use |
| --- | --- |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issue 1 = 1201; issue 2 = init r1/r2; issue 3 = I2C/daemon; **issue 4** = GPIO base 512 |
| [ossdn-test-testplan.md](./ossdn-test-testplan.md) | What can PASS vs NOT YET |
| [project-phases.md](./project-phases.md) | Phase 4 companion order |
| [ossdn-test.md](./ossdn-test.md) | Build, APK, §7 |

**OpenWrt:** v25.12.5 bringup  
**Status:** I2C kmods selected in `.config`; **not** in the running image until sysupgrade. Power daemon and emu still later / blocked.
