# Empty LinkIt → current bringup stage (issues 1–11)

[← Back to Main README](../README.md) · [Release bundle (APKs + firmware)](../release/RELEASE.md) · [Initial setup](./initial_setup.md) · [Install APKs](./ossdn-test-install.md) · [Troubleshooting](./ossdn-test-troubleshooting.md) · [Test plan](./ossdn-test-testplan.md)

Replay guide for a **new / empty LinkIt Smart 7688** (or a wiped board) up to the **2 December 2026** milestone: `ossdn-test` on OpenWrt **v25.12.5**, GPIO **512+N**, I2C `/dev/i2c-0`, power daemon, LED **1810** fix, OSA **1725** fix, productinfo **Firmware Ver** from `/etc/banner`.

This is **not** a 15.05 restore. Use the bringup tree and the APKs below. Do **not** copy `openwrt15.05` feeds or `.config`.

**Date:** 2 December 2026  
**Tree:** `openwrt25.12.5_bringup`  
**OpenWrt:** `v25.12.5` `r33051-f5dae5ece4` · kernel **6.12.94** · **apk** (not opkg) · musl · GCC **14.3.0**  
**CLI:** `/bin/ossdn-test` (package `ossdntest`)  
**`ossdn_test.c`:** not changed on this path

---

## 1. Precautions (read first)

- **Console is ttyS2 57600 8N1**, not 115200. Wrong baud looks like garbage, not a dead board.
- **Do not flash golden / U-Boot** (`imageflash.sh` is skipped on purpose). Product USB write of `lks7688.img` is **main** firmware only if you already know that menu.
- **Do not delete `wan.device`**. Network is left as reset. STA name on the lab unit was `amri_4155`; WAN iface is **`apcli0`**.
- **Do not enable `CONFIG_DEVMEM`**. I2C uses kernel pinctrl `/dev/i2c-0`. libmraa patch 040 makes mmap of `/dev/mem` non-fatal.
- **Do not invent musl rebuilds** of `otdr_emu` / `xmfhwxx` (uClibc leftovers, no C sources). Emulator Ver stays empty.
- **Do not restore 15.05 `src-cpy` / `for-15.05` feeds.** Only feed: `src-link mypackages ../mypackages` → `linkit/mypackages`.
- **Do not copy** `openwrt25_12_5/.config` or that tree’s `mypackages` into bringup unless asked.
- **Treat `openwrt15.05` as read-only.** Do not scan its `staging_dir` / `build_dir`.
- **apk `/etc` is config.** A live `/etc/init.d/xmfh-init-script` that differs becomes `.apk-new` and the old script keeps running. Use init **r5+** (body in `/usr/lib/xmfh/xmfh-boot`).
- **kmod APKs must match kernel 6.12.94.** If `apk` refuses a kmod, flash the sysupgrade from **this** tree; do not mix kernels.
- **`--allow-untrusted`** is required for local APKs. **`--network=no`** if WAN is down (expected). Cache warnings for `downloads.openwrt.org` / `packages.adb` are normal offline.
- **`--force-reinstall`** is required for libs that are already `=y` in squashfs (`libmraa`, `libi2cinterface`, `libledinterface`, …).
- **Do not create `/tmp/powermgt_daemon` by hand.** Start the daemon; it creates the socket.
- **`powermgt_daemon` is not rc.common.** Path is underscore. `enable` prints usage; use **`start`**.
- **`productinfo` only reads** `/tmp/product_info.json`. Hardware fill is `boottimeproductinfo` (init at START=99, or run by hand).
- **Do not rewrite `ossdn_test.c`** to fake slave data.
- First `apk add xmfh-init-script` on an old package **ran `imageflash` / `wifiwait`** (issue 2). Current r2+ **must not** put those in `/etc/init.d`.
- Image size limit **32448 KiB**. Do not pull the full 15.05 product set into squashfs on this bringup.

---

## 2. What “this stage” means

After this document, a packed XMF-H LinkIt should be here:

| Area | Expected |
| --- | --- |
| Image | OpenWrt 25.12.5, LinkIt 7688, USB stick + I2C kmods in kernel |
| CLI | `ossdn-test` usage banner; musl `ldd` |
| GPIO | sysfs **512 / 514 / 526 / 529** (SoC 0 / 2 / 14 / 17); `/tmp/xmfh_gpio_base` = 512 |
| I2C | `/dev/i2c-0`; mraa opens bus 0 without `/dev/mem` |
| Power | `/tmp/powermgt_daemon` exists; `ossdn-test power_off_otdr` → `OTDR Powered off` |
| LED | on/off + brightness path compiled (install libmraa **r6** + libledinterface **r2**) |
| OSA | `osa_cal` inits OCM/OTDR/SFP; GPIO 37/3 via **549/515** (libi2cinterface **r2**) |
| productinfo | JSON exists (not **1201**); Hardware Rev / Serial / Package can fill; **Firmware Ver** from banner `: v25.12.5` |
| Still open | issue 8 electrical NACK of some slaves; **OTDR Emulator Ver** empty (`otdr_emu` blocked) |

Issue-by-issue log: [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md).

---

## 3. Prerequisites

### 3.1 Host PC

- Ubuntu Linux (lab used **24.04**)
- Git, internet (first clone / `feeds update` / `make download`)
- Disk for OpenWrt toolchain + `dl/` + `build_dir` (tens of GB)
- `sudo` only for host packages (`scripts/initial_setup.sh`), not for `make`
- Serial program: `picocom` or `screen`
- USB–UART adapter for the board console

```bash
sudo apt-get update
# if tools are missing, from the bringup repo root:
./scripts/initial_setup.sh
# or, tools already installed:
./scripts/initial_setup.sh --skip-deps
```

### 3.2 Hardware

- Packed **XMF-H** (LinkIt Smart 7688 + slaves), or a bare LinkIt (CLI runs; I2C/OTDR keys stay empty)
- USB–UART on **ttyS2**
- Optional: Ethernet (stock LAN **192.168.1.1**; after product uci-defaults **192.168.100.1**)
- Optional: FAT32 USB stick for APK copy (board USB host)
- Optional: USB stick at **U-Boot** only to flash **firmware**, not APKs

### 3.3 Accounts / network

- Board login: `root`, empty password unless you set one
- SSH may be down while Wi-Fi is left reset — **UART is the reliable path**
- Set `BOARD` only if ping works:

```bash
BOARD=192.168.100.1
ping -c 2 "$BOARD" || BOARD=192.168.1.1
ping -c 2 "$BOARD"
```

---

## 4. Where everything lives

### 4.1 Trees (do not mix)

| Role | Path | Rule |
| --- | --- | --- |
| **Work** | `/home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup` | GitHub bringup. Only feed: `linkit/mypackages` |
| OpenWrt source | `…/openwrt25.12.5_bringup/linkit/` | `make` here |
| Custom feed | `…/linkit/mypackages/` | `src-link ../mypackages` from `linkit/feeds/` |
| Previous migration | `…/openwrt25_12_5` | reference only |
| 15.05 product | `…/openwrt15.05` | **read-only** |

GitHub: `amritpalsinghh/openwrt25.12.5_bringup.git`

### 4.2 Source on the host (after clone)

| What | Path |
| --- | --- |
| Feed line | `linkit/feeds.conf` last line: `src-link mypackages ../mypackages` |
| gcc14 helper | `linkit/mypackages/gcc14-legacy.mk` |
| helloworld / hellocpp | `linkit/mypackages/application/{helloworld,hellocpp}` |
| ossdn-test | `linkit/mypackages/application/ossdn-test` |
| xmfh-init-script | `linkit/mypackages/application/xmfh-init-script` (boot body `files/xmfh-boot`, banner `files/banner`) |
| powermgt-daemon | `linkit/mypackages/application/powermgt-daemon` |
| XMF libs | `linkit/mypackages/libraries/{i2cinterface,ledinterface,otdrinterface,ocminterface,hweventcallback,batterymanagement,log_maker}` |
| Source-only (copied at build) | `libraries/{common,crc,freescaleinterface,powermanagement,transport}` |
| libmraa patches | `linkit/feeds/packages/libs/libmraa/patches/040-linkit-i2c-without-devmem.patch` and `041-i2c-raw-write-read-like-15.05.patch` |
| Board `.config` | `linkit/.config` |

### 4.3 Build outputs (PC)

| What | Path |
| --- | --- |
| Sysupgrade | `linkit/bin/targets/ramips/mt76x8/openwrt-ramips-mt76x8-mediatek_linkit-smart-7688-squashfs-sysupgrade.bin` |
| mypackages APKs | `linkit/bin/packages/mipsel_24kc/mypackages/` |
| libmraa APK | `linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r6.apk` |
| I2C / USB kmod APKs | `linkit/bin/targets/ramips/mt76x8/packages/` |

### 4.4 On the board (after install)

| What | Path |
| --- | --- |
| CLI | `/bin/ossdn-test` |
| Init wrapper | `/etc/init.d/xmfh-init-script` |
| Boot body | `/usr/lib/xmfh/xmfh-boot` |
| Banner snippet | `/usr/lib/xmfh/banner` |
| Product JSON | `/tmp/product_info.json` |
| GPIO base | `/tmp/xmfh_gpio_base` |
| Power socket | `/tmp/powermgt_daemon` |
| Daemon init | `/etc/init.d/powermgt_daemon` (underscore) |
| Daemon binary | `/bin/powermgt-daemon` |
| I2C | `/dev/i2c-0` |
| Console UART | `/dev/ttyS2` |
| OTDR UART | `/dev/ttyS0` |
| OCM UART | `/dev/ttyS1` |

---

## 5. Host: get the tree to this stage

Prefer **clone the bringup repo** (patches already in `mypackages` + libmraa patch files). Do not start from empty OpenWrt and re-derive Makefiles.

### 5.1 Clone

```bash
cd /home/amrit/XMF_H/openwrt
git clone git@github.com:amritpalsinghh/openwrt25.12.5_bringup.git
cd openwrt25.12.5_bringup
```

`feeds/`, `dl/`, `build_dir/`, `staging_dir/`, `bin/` are **gitignored**. After clone you must update feeds and build.

### 5.2 Confirm feed (must stay this)

```bash
tail -n 1 linkit/feeds.conf
# expect:
# src-link mypackages ../mypackages
```

### 5.3 Feeds + install

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
./scripts/feeds update -a
./scripts/feeds install -a
./scripts/feeds update mypackages
./scripts/feeds install -a -p mypackages
./scripts/feeds install libmraa
ls -l feeds/mypackages/application/ossdn-test
# -> .../linkit/mypackages/application/ossdn-test
```

### 5.4 `.config` symbols (this stage)

Board (required):

```
CONFIG_TARGET_ramips=y
CONFIG_TARGET_ramips_mt76x8=y
CONFIG_TARGET_ramips_mt76x8_DEVICE_mediatek_linkit-smart-7688=y
```

Bringup packages (current):

```
CONFIG_PACKAGE_ossdntest=m
CONFIG_PACKAGE_xmfh-init-script=m
CONFIG_PACKAGE_powermgt-daemon=m
CONFIG_PACKAGE_helloworld=m
CONFIG_PACKAGE_hellocpp=m
CONFIG_PACKAGE_libmraa=y
CONFIG_PACKAGE_liblog-maker=y
CONFIG_PACKAGE_libocminterface=y
CONFIG_PACKAGE_libotdrinterface=y
CONFIG_PACKAGE_libhweventcallback=y
CONFIG_PACKAGE_libi2cinterface=y
CONFIG_PACKAGE_libledinterface=y
CONFIG_PACKAGE_libbatterymanagement=y
CONFIG_PACKAGE_kmod-usb-core=y
CONFIG_PACKAGE_kmod-usb-storage=y
CONFIG_PACKAGE_kmod-scsi-core=y
CONFIG_PACKAGE_kmod-fs-vfat=y
CONFIG_PACKAGE_kmod-i2c-core=y
CONFIG_PACKAGE_kmod-i2c-mt7628=y
```

```bash
make defconfig
grep -E '^CONFIG_PACKAGE_(ossdntest|xmfh-init-script|powermgt-daemon|libmraa|kmod-i2c-mt7628|kmod-usb-storage)=' .config
```

`=y` = inside squashfs after **sysupgrade**. `=m` = APK you install after boot.  
`libmraa-python3` is **not** selected.

### 5.5 First firmware build

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make download -j"$(nproc)"
make -j"$(nproc)"
ls -l bin/targets/ramips/mt76x8/openwrt-ramips-mt76x8-mediatek_linkit-smart-7688-squashfs-sysupgrade.bin
```

First build takes a long time (toolchain). Later APK-only compiles are minutes.

### 5.6 Compile / refresh APKs used on the board (this stage)

`make` directory names ≠ APK names (`ossdn-test` vs `ossdntest`).

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit

make package/ossdn-test/compile V=s
make package/xmfh-init-script/compile V=s
make package/powermgt-daemon/compile V=s
make package/i2cinterface/compile V=s
make package/ledinterface/compile V=s
make package/hweventcallback/compile V=s
make package/otdrinterface/compile V=s
make package/libmraa/compile V=s

ls -l bin/packages/mipsel_24kc/mypackages/*.apk
ls -l bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r6.apk
```

Expect at least:

| APK | Why |
| --- | --- |
| `ossdntest-1.0.0-r1.apk` | CLI (`=m`) |
| `xmfh-init-script-1.0.0-r8.apk` | GPIO 512, banner `: v`, wait for daemon |
| `powermgt-daemon-1.0.0-r1.apk` | `/tmp/powermgt_daemon` |
| `libmraa-2.2.0-r6.apk` | patch 040 + 041 (no `/dev/mem`; raw I2C write) |
| `libledinterface-1.0-r2.apk` | LED 1810 |
| `libi2cinterface-1.0-r2.apk` | OSA GPIO 1725 |
| `libhweventcallback-1.0-r2.apk` | gpio 512+14 / 512+2 |
| `libotdrinterface-1.0-r2.apk` | gpio 512+17 UART switch |

---

## 6. Board: console on an empty LinkIt

On the **PC**:

```bash
# adapter node may be ttyUSB0 / ttyACM0
picocom -b 57600 /dev/ttyUSB0
# or:
screen /dev/ttyUSB0 57600
```

- Login: `root`
- Prompt may still be `root@OpenWrt` until uci-defaults run (`xmf-h`)

If you see nothing: check **57600**, USB–UART wiring, and that you are on the LinkIt console (ttyS2), not ttyS0/S1 (OTDR/OCM).

---

## 7. Flash firmware (empty board / wrong kernel)

Need a **new sysupgrade** when:

- Board is still 15.05 / other OpenWrt
- Running kernel is **not** 6.12.94 from this tree
- `/dev/i2c-0` missing and kmod apk is refused
- USB stick does not mount (`vfat` unknown)

### 7.1 From running Linux (if you already have a shell)

Copy the sysupgrade onto the board (USB stick or `scp`), then:

```sh
sysupgrade -n /tmp/openwrt-ramips-mt76x8-mediatek_linkit-smart-7688-squashfs-sysupgrade.bin
```

`-n` wipes overlay config. Console stays **57600**.

### 7.2 From U-Boot USB (no Linux)

PC: copy the **sysupgrade .bin** (not an APK) to a FAT stick; short name e.g. `sysupgrade.bin`.

U-Boot (interrupt autoboot):

```
usb start
usb storage
fatls usb 0:1
```

Then use **this board’s** USB write for **main** firmware only. Do **not** write golden. U-Boot **cannot** `apk add`.

### 7.3 First boot checks (before APKs)

```sh
uname -a
# Linux ... 6.12.94 ...

cat /etc/openwrt_release
ls /dev/i2c-0
ls /dev/ttyS0 /dev/ttyS1 /dev/ttyS2
ls /sys/class/gpio/gpiochip*
cat /sys/class/gpio/gpiochip512/base
# expect 512
```

If `/dev/i2c-0` is missing on an image that was built **with** `kmod-i2c-mt7628=y`, the flash is not this image. Stop and flash again. Do not chase mraa yet.

---

## 8. Copy APKs onto the board

Use a FAT32 stick, APKs in a folder (lab used `/GPIO` on the stick → `/mnt/usb/GPIO/`).

### 8.1 On the PC

```bash
STICK=/media/$USER/USB   # your mount
mkdir -p "$STICK/GPIO"
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit

cp bin/packages/mipsel_24kc/mypackages/ossdntest-*.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/xmfh-init-script-1.0.0-r8.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/powermgt-daemon-1.0.0-r1.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/libi2cinterface-1.0-r2.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/libledinterface-1.0-r2.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/libhweventcallback-1.0-r2.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/mypackages/libotdrinterface-1.0-r2.apk "$STICK/GPIO/"
cp bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r6.apk "$STICK/GPIO/"

sync
umount "$STICK"
```

Optional: `helloworld-*.apk` `hellocpp-*.apk`.

### 8.2 On the board (UART)

```sh
dmesg | tail
ls /dev/sd*
mkdir -p /mnt/usb
mount /dev/sda1 /mnt/usb
ls /mnt/usb/GPIO/
```

### 8.3 SSH alternative (if LAN answers)

```bash
scp linkit/bin/packages/mipsel_24kc/mypackages/*.apk \
    linkit/bin/packages/mipsel_24kc/packages/libmraa-2.2.0-r6.apk \
    root@${BOARD}:/tmp/
```

Then `apk add` from `/tmp/` instead of `/mnt/usb/GPIO/`.

---

## 9. Install order (every apk command)

Work **offline**. Order: CLI → patched libs → init → daemon. Then start services.

```sh
cd /mnt/usb/GPIO

apk --network=no add --allow-untrusted \
  ./ossdntest-1.0.0-r1.apk

apk --network=no add --allow-untrusted --force-reinstall \
  ./libmraa-2.2.0-r6.apk \
  ./libledinterface-1.0-r2.apk \
  ./libi2cinterface-1.0-r2.apk \
  ./libhweventcallback-1.0-r2.apk \
  ./libotdrinterface-1.0-r2.apk

apk --network=no add --allow-untrusted --force-reinstall \
  ./xmfh-init-script-1.0.0-r8.apk

apk --network=no add --allow-untrusted --force-reinstall \
  ./powermgt-daemon-1.0.0-r1.apk
```

Confirm versions (not leftover r1 libs / r7 init):

```sh
apk info libmraa libledinterface libi2cinterface xmfh-init-script powermgt-daemon ossdntest
ls -l /usr/lib/xmfh/xmfh-boot /usr/lib/xmfh/banner
ls -l /etc/init.d/xmfh-init-script /etc/init.d/xmfh-init-script.apk-new
# .apk-new must not be the live script (issue 5)
```

If `.apk-new` exists:

```sh
mv -f /etc/init.d/xmfh-init-script.apk-new /etc/init.d/xmfh-init-script
chmod 755 /etc/init.d/xmfh-init-script /usr/lib/xmfh/xmfh-boot
```

---

## 10. Start init and power daemon

```sh
# not rc.common — enable prints usage
/etc/init.d/powermgt_daemon start
ls -l /tmp/powermgt_daemon
ps | grep powermgt

/etc/init.d/xmfh-init-script enable
/etc/init.d/xmfh-init-script start
```

`start` runs GPIO export, `hwrev`, `boottimeproductinfo`, `power_off_otdr`. That can take tens of seconds and may flash LEDs.

Watch console for:

- `gpiochip bank0 base=512`
- `SoC GPIO 0 -> sysfs gpio512`
- `/dev/i2c-0 present`
- `appended XMF-H firmware version` (first time only)
- `/tmp/powermgt_daemon present`

---

## 11. Banner + rewrite product JSON (issue 11, no reboot)

apk does **not** rewrite `/tmp/product_info.json` until init runs. After r8:

```sh
grep -q ': v' /etc/banner || cat /usr/lib/xmfh/banner >> /etc/banner
grep ': v' /etc/banner
# expect: XMF-H FIRMWARE VERSION      : v25.12.5

ls -l /tmp/powermgt_daemon
ossdn-test boottimeproductinfo
ossdn-test productinfo
```

---

## 12. Prove the board (commands and what they mean)

### 12.1 GPIO (issues 4–6)

```sh
cat /tmp/xmfh_gpio_base
# 512

ls -d /sys/class/gpio/gpio512 /sys/class/gpio/gpio514 \
      /sys/class/gpio/gpio526 /sys/class/gpio/gpio529

cat /sys/class/gpio/gpio512/value
# slave enable, expect 1

# proven sysfs map (do not echo 0/14/17):
# echo 514 > export  → GPIO2
# echo 526 > export  → GPIO14
# echo 529 > export  → GPIO17
```

Fail: `invalid GPIO 0` → old init still running (issue 5).

### 12.2 I2C + mraa (issues 6–7)

```sh
ls -l /dev/i2c-0
lsmod | grep -E 'i2c'
dmesg | grep -i i2c | tail
```

Init-NULL codes **2251 / 1720 / 1801 / 1701 / 1740** after `/dev/i2c-0` exists means **libmraa r5/r6 not installed** (mmap `/dev/mem`). Install `libmraa-2.2.0-r6.apk`.

### 12.3 CLI smoke

```sh
which ossdn-test
ldd /bin/ossdn-test
# interpreter ld-musl-mipsel.so.1  (not ld-uClibc)

ossdn-test
ossdn-test hwrev
ossdn-test fslslavechk
ossdn-test productinfo
```

| Result | Meaning |
| --- | --- |
| `productinfo error: 1201` empty `msg:` | JSON missing — init did not seed (issue 1) |
| JSON all keys `""` | writer ran; slaves did not fill (issue 3 / 8) |
| Hardware Rev / Serial / Package filled, Firmware Ver `""` | banner (issue 11) |
| Firmware Ver `25.12.5` | banner OK |

### 12.4 Power / OTDR init (issue 6)

```sh
ls -l /tmp/powermgt_daemon
ossdn-test power_off_otdr
# expect: OTDR Powered off.  (not 1028)
```

### 12.5 LED (issue 9)

```sh
ossdn-test led 1
```

- On/off of BAT/PWR/WIFI can work while **1810** hits enable + ALL brightness + ALM.
- After r6+r2: **1810** should go. **1813** is still NACK (issue 8).

### 12.6 OSA (issue 10)

```sh
ossdn-test osa_cal
```

- `OCM/OTDR/SFP Initialized Successfully` then **1725** → GPIO 37 not mapped; need libi2cinterface **r2**.
- After r2: **1725** gone. **1786** = optical-switch I2C NACK. **1726/1727** = dir/write after init_raw.

Optional:

```sh
ls /sys/class/gpio/gpio515 /sys/class/gpio/gpio549 2>/dev/null
```

### 12.7 Freescale version (productinfo key)

```sh
ossdn-test fslver
ossdn-test fslpackage
```

Package can fill while Ver stays empty — paste `fslver` error if so.

### 12.8 Issue 8 probe (bus open, slaves NACK)

```sh
cat /sys/class/gpio/gpio512/value
# expect 1; if 0: echo 1 > /sys/class/gpio/gpio512/value

ls /sys/kernel/debug/pinctrl 2>/dev/null
cat /sys/kernel/debug/pinctrl/*/pinmux-pins 2>/dev/null | grep -iE 'i2c|gpio4|gpio5'
```

If gpio512=1 and pinmux is i2c and **2751 / 1786 / 1813 / 1718** remain: electrical / harness — do not add more C.

---

## 13. Packages vs issues (cheat sheet)

| Need | Package / file | Action |
| --- | --- | --- |
| CLI exists | `ossdntest` APK | `apk add` |
| JSON after reboot | `xmfh-init-script` **r8** | install; `start` or reboot |
| GPIO 0/14/17 valid | same init (512+N) | never `echo 0` into export |
| apk not `.apk-new` | init r5+ `/usr/lib/xmfh/xmfh-boot` | `--force-reinstall`; check live path |
| USB stick | kmods `=y` **in image** | sysupgrade; then `mount /dev/sda1` |
| `/dev/i2c-0` | `kmod-i2c-core` `kmod-i2c-mt7628` **in image** | sysupgrade if missing |
| mraa opens I2C | `libmraa` **r6** | `--force-reinstall` |
| LED brightness | `libledinterface` **r2** + libmraa r6 | `--force-reinstall` |
| OSA GPIO 37/3 | `libi2cinterface` **r2** | `--force-reinstall` |
| eventTest gpio14 | `libhweventcallback` **r2** | `--force-reinstall` |
| OTDR UART gpio17 | `libotdrinterface` **r2** | `--force-reinstall` |
| 1028 / OCM init | `powermgt-daemon` | `start` (not `enable`) |
| Firmware Ver | `/etc/banner` `: v` | r8 appends; then `boottimeproductinfo` |
| Emulator Ver | `otdr_emu` | **blocked** — skip |

---

## 14. Optional helloworld (phase 2 check)

```sh
apk --network=no add --allow-untrusted /mnt/usb/GPIO/helloworld-*.apk
apk --network=no add --allow-untrusted /mnt/usb/GPIO/hellocpp-*.apk
helloworld
hellocpp
```

---

## 15. Reboot check

```sh
reboot
```

After login:

```sh
ls -l /tmp/product_info.json /tmp/xmfh_gpio_base /tmp/powermgt_daemon /dev/i2c-0
cat /tmp/xmfh_gpio_base
grep ': v' /etc/banner
ossdn-test productinfo
```

Init is START=99; wait for `XMF-H init script completed` on console.

---

## 16. Still not this stage (do not paper over)

- **`otdr_emu` / `gaugeSet` / flashers** — missing musl binaries; init **skips** them so productinfo still runs
- **Issue 8 NACK** — not a missing APK if gpio512=1 and `/dev/i2c-0` works
- **XMF-H Communication web GUI** — `custom/` + `cgi-bin/test.py` not installed
- **`libmraa-python3`** — not selected
- **Wi-Fi / SSH / `apcli0` DHCP** — left reset; use UART
- **Hostname `xmf-h` / LAN 192.168.100.1** — only after LinkIt uci-defaults; stock image may stay `OpenWrt` / `192.168.1.1`

---

## 17. One-page command list (board, after APKs on stick)

```sh
mkdir -p /mnt/usb
mount /dev/sda1 /mnt/usb
cd /mnt/usb/GPIO

apk --network=no add --allow-untrusted ./ossdntest-1.0.0-r1.apk
apk --network=no add --allow-untrusted --force-reinstall \
  ./libmraa-2.2.0-r6.apk ./libledinterface-1.0-r2.apk \
  ./libi2cinterface-1.0-r2.apk ./libhweventcallback-1.0-r2.apk \
  ./libotdrinterface-1.0-r2.apk
apk --network=no add --allow-untrusted --force-reinstall \
  ./xmfh-init-script-1.0.0-r8.apk ./powermgt-daemon-1.0.0-r1.apk

/etc/init.d/powermgt_daemon start
/etc/init.d/xmfh-init-script enable
/etc/init.d/xmfh-init-script start

grep -q ': v' /etc/banner || cat /usr/lib/xmfh/banner >> /etc/banner
ossdn-test boottimeproductinfo

ossdn-test
ossdn-test productinfo
ossdn-test led 1
ossdn-test osa_cal
ossdn-test power_off_otdr
```

---

## 18. Related documents

| Doc | Use |
| --- | --- |
| [initial_setup.md](./initial_setup.md) | Clone / `setup.sh` / first `linkit/` |
| [helloworld_hellocpp.md](./helloworld_hellocpp.md) | Phase 2 APKs |
| [ossdn-test.md](./ossdn-test.md) | Feed, `=m` vs `=y`, compile |
| [ossdn-test-install.md](./ossdn-test-install.md) | SCP / USB / U-Boot image |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issues 1–11 (why each APK exists) |
| [ossdn-test-error-codes.md](./ossdn-test-error-codes.md) | All CLI codes by feature: meaning, depends-on, how to solve |
| [ossdn-test-daemons.md](./ossdn-test-daemons.md) | powermgt-daemon, watchdog, boot init: create and run |
| [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md) | I2C vs UART vs daemon map |
| [ossdn-test-testplan.md](./ossdn-test-testplan.md) | What can PASS now |
| [github-tags.md](./github-tags.md) | `v0.0.1`–`v0.0.8` commands |
| [wireless_network.md](./wireless_network.md) | Network left reset |

---

**OpenWrt:** v25.12.5 bringup · **Board:** MediaTek LinkIt Smart 7688 · **Milestone:** issues 1–11 (2 Dec 2026)
