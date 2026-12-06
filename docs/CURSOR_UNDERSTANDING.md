# Cursor understanding — XMF-H OpenWrt (do not rediscover)

**Last updated:** 7 December 2026 (LED 1810 still: libmraa **r7** I2C_RDWR, issue 12)  
**Read this first** in every session. Do not scan `openwrt15.05/staging_dir` or `build_dir`. Do not re-derive Makefile rules from scratch.

Longer docs (only open if the task needs them):

| File | Use |
| --- | --- |
| `MYPACKAGES_MIGRATION_STATUS_AND_TEST.md` | done vs pending vs how to test |
| `MYPACKAGES_STEP_BY_STEP.md` | why each step + manual equivalent |
| `MYPACKAGES_MIGRATION_15.05_TO_25.12.5.md` | 15.05 → 25.12.5 rules |
| `OPENWRT_PROJECT_OVERVIEW.md` | board/image metadata (read-only origin) |
| `BUILD_FLASH_AND_USE.md` | build outputs, flash, use features on target |
| `IMAGE_TRIM_LIST.md` | unused packages to drop from ~30 MB image |
| `TESTCASES_INDEX.md` | test suite index |
| `TESTCASES_SETUP.md` | flash/setup cases + cmds |
| `TESTCASES_PRODUCT_FUNCTIONAL.md` | product CLI cases |
| `WEB_GUI_ARCHITECTURE.md` | how web GUI runs, files, flow, patching notes |
| `TESTCASES_WEB_GUI.md` | LuCI + LinkIt/XMF GUI cases |
| `FRESH_SETUP_25.12.5.md` | vanilla clone/setup of v25.12.5 in Scratch_new + replay map |
| `ossdn-test.md` | bringup CLI: feed, build, run, **§7 troubleshooting** (`productinfo` 1201) |
| `ossdn-test-dummy.md` | hello-only clone of ossdn-test layout: `ossdntest-dummy`, `/bin/ossdn-test-dummy` |
| `ossdn-test-error-codes.md` | all `ossdn-test` return codes by feature: meaning, depends-on, how to solve |
| `ossdn-test-daemons.md` | powermgt-daemon, pwrmgt_daemonstchk, xmfh-init-script: create, run, socket, boot order |
| `ossdn-test-source-changes.md` | every `.c`/`.h`/Makefile edit vs 15.05: problem, cause, fix (`ossdn_test.c` unchanged) |
| `ossdn-test-testplan.md` | bringup tests that can PASS now, steps/deps, what cannot yet and why |
| `ossdn-test-troubleshooting.md` | one issue at a time; issue 1 = productinfo 1201; issue 3 = empty JSON / slave inits |
| `ossdn-test-slave-peripherals.md` | packed unit: empty productinfo keys, 1701/1751/1801/1028/1253/gpio14; I2C vs power daemon |
| `empty-linkit-bringup.md` | **Replay:** empty LinkIt → current stage (prereqs, APKs, cmds, precautions, issues 1–11) |
| `../release/RELEASE.md` | Staged binaries (`release/firmware`, `apk`, `kmod`, `optional`, `patches`); source path + what each file enables |
| `ossdn-test-install.md` | APK not in image: find, SCP/SSH, USB stick, U-Boot USB firmware |
| `libwebsockets-disabled.md` | why 15.05 `additional_files/libwebsockets` Makefile is renamed; packages feed 4.4.1 |
| `github-tags.md` | annotated tag commands; `v0.0.1`–`v0.0.4` on GitHub; `v0.0.5` init+USB; `v0.0.6` ossdn-test issues; `v0.0.7` GPIO/I2C/libmraa/NACK; `v0.0.8` LED/OSA/productinfo issues 9–11; `v0.0.9` replay/release/dummy/error-codes; reuse on any git repo |
| `project-phases.md` | Phases 1–3 done; **phase 4** ossdn-test + 15.05 companion modules (discussion) |
| `migration-journey-kt.md` | End-to-end KT/presentation: phases, code diffs, reasons, effects, benefits |

Copies live in both `openwrt25_12_5/docs/` and `/home/amrit/XMF_H/openwrt/docs/`.

---

## 1. Trees (do not mix)

| Role | Path | Rule |
| --- | --- | --- |
| New work | `/home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup` | GitHub bringup. **Only feed:** `linkit/mypackages` (`src-link ../mypackages` from `linkit/feeds/`). No wrapper `mypackages`. Apps under `linkit/mypackages/application/` (`helloworld`, `hellocpp`, `ossdn-test`, `ossdn-test_dummy`, `xmfh-init-script`, `powermgt-daemon`). `ossdntest=m` `ossdntest-dummy=m` `xmfh-init-script=m` `powermgt-daemon=m` + min libs + `libmraa` **=y**. `helloworld=m` `hellocpp=m`. USB pendrive: `kmod-usb-core` `kmod-usb-storage` `kmod-scsi-core` `kmod-fs-vfat` **=y**. I2C: `kmod-i2c-core` `kmod-i2c-mt7628` **=y** (APKs in `bin/targets/ramips/mt76x8/packages/`). Doc: `docs/ossdn-test.md`, `docs/ossdn-test-slave-peripherals.md`. |
| Prior scratch (moved) | `openwrt25_12_5_Scratch_new` | no longer under this workspace; do not use as active tree |
| Previous migration | `/home/amrit/XMF_H/openwrt/openwrt25_12_5` | completed 15.05→25.12.5 feed (26 APKs). Reference; do not copy `.config` into scratch |
| Reference | `/home/amrit/XMF_H/openwrt/openwrt15.05` | **read-only**; never edit |
| Custom feed (old tree) | `openwrt25_12_5/mypackages` | product packages already migrated there |

`feeds.conf` last line (must stay absolute `src-link`, not 15.05 `src-cpy` / `for-15.05`):

```
src-link mypackages /home/amrit/XMF_H/openwrt/openwrt25_12_5/mypackages
```

Workspace root `/home/amrit/XMF_H/openwrt` holds both trees. After a folder rename, `/home/amrit/XMF_H/openwrt/mypackages` is invalid.

---

## 2. How the user wants work done

- Stepwise. State **why**, then **what to change if doing it manually**, then do that step.
- Do not skip ahead. Do not invent musl rebuilds of binaries that have no source.
- Do **not** rebuild firmware or flash unless asked.
- Do **not** commit unless asked.
- Educational: leave 15.05 behaviour unless 25.12.5 requires a change.
- User could not find docs at repo root → always write docs into **both** `openwrt25_12_5/docs/` and `/home/amrit/XMF_H/openwrt/docs/`.

---

## 3. Platform facts (settled)

- OpenWrt **25.12.5** `r33051-f5dae5ece4`, **apk** not ipk, musl, GCC **14.3.0**, kernel **6.12.94**
- Target: `ramips` / `mt76x8` / `DEVICE_mediatek_linkit-smart-7688` / `mipsel_24kc`
- Target symbol: `@TARGET_ramips_mt76x8_DEVICE_mediatek_linkit-smart-7688` (not 15.05 `@TARGET_ramips_mt7688_LinkIt7688`)
- Console: **ttyS2 57600** (not 115200)
- After uci-defaults: hostname **`xmf-h`**, LAN **`192.168.100.1`**
- Image limit **32448 KiB**
- libmraa **2.2.0** from packages feed; headers `$(STAGING_DIR)/usr/include/mraa`
- Wi-Fi: in-tree `kmod-mt7603` + `wpad-basic-mbedtls` (no `mtk-sdk-wifi`)
- Samba: samba4 (not samba36)
- Python: **3** (not 2.7)
- `/bin/shutdown` is **xmfhshutdown** (halts the product)

---

## 4. Status (17 Nov 2026)

| Layer | Status |
| --- | --- |
| Compile migration of all mypackages | **DONE** (26 APKs in `bin/packages/mipsel_24kc/mypackages/`) |
| `.config` XMF packages `=y`, `libmraa=y`, `python3-light=y` | **DONE** |
| Fresh sysupgrade containing 17 Nov APKs | **PENDING** (16 Nov image stale; 17 Nov `make` failed apk `wps` clash — **fixed**, rebuild needed) |
| Board flash / hardware test | **NOT STARTED** |
| `otdr_emu` / `xmfhwxx` run on musl | **BLOCKED** (uClibc prebuilts, no C sources in feed) |
| `libmraa-python3` | **NOT selected** (`update_ref_val.py` `import mraa` blocked) |
| XMF-H Communication web (`custom/` + `cgi-bin/test.py`) | **NOT installed** (webui ships MediaTek GitHub `app/` only) |
| yunbridge / Arduino | **dropped on purpose** |
| Init converted to procd | **not done** (legacy `rc.common` kept) |
| Libraries stop copying sibling sources | **not done** (still 15.05 `cp -r`; plus `Build/InstallDev`) |

`make -j$(nproc)` is required before any board test that needs the new packages.

---

## 5. What we changed (do not redo)

### Feed / shared

- Restored 25.12.5 `feeds.conf` pins + absolute `src-link mypackages`
- Added `mypackages/gcc14-legacy.mk` (`GCC14_LEGACY_CFLAGS`)
- Did **not** copy `additional_files/libwebsockets` (packages feed already has it)

### Every package Makefile (pattern — already applied)

- Omit `PKG_BUILD_DIR` override; add `PKG_LICENSE`
- Empty `Build/Configure` unless autoconf
- Pass `TARGET_CC` / `TARGET_CXX` / `TARGET_AR` / `CFLAGS` / `LDFLAGS`
- Recipe tabs; C++ gets `+libstdcpp`
- Libs get `Build/InstallDev`
- Inner Makefiles use `$(CC)` `$(CFLAGS)` `$(LDFLAGS)` `AR ?= ar` (inner compile rules also got `$(CFLAGS)` so json/mraa headers apply)

### Source / packaging fixes already in tree

| Change | Where |
| --- | --- |
| `termio.h` → `termios.h` | serial/socket/otdrtestapp headers (musl has no termio) |
| `pthread_t tid = 0` | `ocm_interface.c`, `sfp_interface.c` (GCC14; was `-1`) |
| `extern` `_logLevel` / `_logOutput` | `logMgr.h`; definitions in `logMgr.c` (`-fno-common`) |
| `#include "logMgr.h"` | `socket_client.c` |
| `int SFPInterfaceInit(void);` | `otdr_interface.c` |
| `#include <sys/select.h>` | `sfp_fw_upgrade.c` |
| `return 1` in `main` | `ispvm_ui.c` |
| `extra_provides` uClibc SONAMEs | `xmfhwxx`, `otdr-emu` (apk only; **not** a runtime fix) |
| shebang `python3` | `firmware-files` `update_ref_val.py` |
| helloworld | no `Configure-with-linux-headers` |
| hellocpp | `CXXFLAGS` (was `CXXLAGS`) |
| serialapp | `-o serialapp` (was `-o $1`) |
| xmfh-demo | `mkdir -p` (not `$(MKDIR)`) |

### mtk-linkit / webui (already applied)

- `DEPENDS`: samba4, python3-light, luci, curl, avahi kept; **safe-trim** dropped strace/avrdude/hidapi/extra NLS/luci-theme-openwrt/coreutils meta. `PKG_RELEASE:=3`.
- `51_linkit_config`: apk-safe (no opkg distfeeds sed); board_name `mediatek,linkit-smart-7688`
- `53_linkit_samba`: samba4-aware
- `mtk-linkit-webui`: `PKG_VERSION:=2015.07.07` `PKG_RELEASE:=1` (apk rejects git-hash versions); install `app/{build,css,font,img}` + `index_7688.html` only — GitHub snapshot has **no** `custom/` or `cgi-bin/`
- 15.05 product GUI files exist as `mypackages/additional_files/mtk-linkit-webui/index.html` (XMF-H Communication) but the **Makefile does not install that tree**
- **17 Nov image fail:** apk `mtk-linkit-1` tried to overwrite `etc/rc.button/wps` owned by `wifi-scripts`. Moved LinkIt handler to `files/etc/rc.wps/10-linkit` (25.12.5 dispatcher). Removed `files/etc/rc.button/wps`. `PKG_RELEASE:=2`. Rebuild `mtk-linkit` then `make` for a new sysupgrade.

### Product behaviour kept from 15.05

- `xmfh-init-script` START=99: wrapper `/etc/init.d/xmfh-init-script` → `/usr/lib/xmfh/xmfh-boot`. GPIO sysfs SoC 0/2/14/17 as **gpiochip base + N** (6.12: 512/514/526/529). r6: GPIO0 pulse **before** `hwrev`. `PKG_RELEASE:=6`. 2103 from `getEEPROMHardRev` masks all EEPROMPageRead errors including mraa init 2100.
- `wifiwait.sh`: wait 60s for `/tmp/_wifiStart` then `wifi up radio0`
- `linkit` init: copy `/www/index_7688.html` → `/www/index.html`; delay Wi-Fi
- SSID `XMF-H_<MAC>` unless U-Boot `wifi_ssid`

---

## 6. What we did **not** change / must not invent

- Do not edit `openwrt15.05`
- Do not rewrite `otdr_emu` / `xmfhwxx` without original C sources
- Do not treat `extra_provides` as “they run on musl”
- Do not re-enable yunbridge unless user asks
- Do not convert init scripts to procd unless asked
- GPIO sysfs works on 6.12; **numbers changed**. `echo 0/14/17` → `invalid GPIO`. Use 512+N. Init r4 + HwEventCallback r2 + otdrinterface r2 + `OPSWGPIOWrite` (`libi2cinterface` r2, GPIO 3/37 → 515/549). Issue 4 and issue 10 in `ossdn-test-troubleshooting.md`.
- Do not copy 15.05 `feeds.conf` URLs
- OTDR blobs in `firmware-files` were already commented out in 15.05 — leave them
- Source-only dirs (no package): `libraries/common`, `crc`, `freescaleinterface`, `powermanagement`, `transport` — still copied into other packages

---

## 7. Package install paths (for tests / docs)

| Binary | Path |
| --- | --- |
| helloworld, hellocpp, serialapp | `/usr/bin/` |
| ossdn-test, otdrtestapp, powermgt-daemon, flashers, xmfh-demo, shutdown, amrit_package1 | `/bin/` |
| gaugeSet | `/root/fuelgauge_flags/gaugeSet` |
| otdr_emu, xmfhwxx | `/usr/bin/` (uClibc; will not exec) |
| pinmux | `/sbin/mt7688_pinmux` |

`ossdn-test` usage includes: otdr/ocm/occ/sfp/led/batterymanagement/powermgt/productinfo/eventTest/IO_EXP2 + init-only cmds `hwrev sw3_check fslslavechk op_sw_en boottimeproductinfo power_off_otdr`.  
`ossdn-test productinfo` returning **1201** (`PRODUCT_INFO_FAIL`) with empty `msg:` means `/tmp/product_info.json` is missing. That command only reads the file; `boottimeproductinfo` writes it. If the file exists but **keys are empty**, that is **not** 1201 — I2C adapter / slaves / power daemon; see `docs/ossdn-test-slave-peripherals.md`.  
`gaugeSet`: `ver`, `enable4`, `charger configCheck`.

---

## 8. Next work (when asked)

0. Bringup tree is `openwrt25.12.5_bringup`. GPIO 512, `/dev/i2c-0`, powermgt socket **verified**. LED **1810** after r6: libmraa **r7** (`I2C_RDWR` like 15.05) compiled (issue 12) — install `libmraa-2.2.0-r7.apk` + libledinterface **r2**, `ossdn-test led 1`. libi2cinterface **r2** compiled for OSA **1725** (issue 10) — install, `ossdn-test osa_cal`. xmfh-init-script **r8** compiled for productinfo **Firmware Ver** (issue 11) — install, append banner, `ossdn-test boottimeproductinfo`. Issue 8 NACK of other slaves still open. `otdr_emu` still blocked (Emulator Ver stays empty). Do not enable DEVMEM / rebuild firmware unless asked.
   Scratch `.gitignore`: **track** OpenWrt source (`include/`, `package/`, `target/`, `tools/`, `toolchain/`, `config/`, `.config`). **Ignore** `bin/`, `build_dir/`, `dl/`, `staging_dir/`, `tmp/`, `feeds/`, `*.log`, `*.pem`, `.config.old`, `scripts/config/*.o`. Do not use `*config*` / `*makefile*` / `*.json` globs. `setup.sh` writes that same ignore file. `dl/` was untracked with `git rm --cached` (not committed until asked).
1. Old tree: `cd openwrt25_12_5 && make -j$(nproc)` then flash new sysupgrade (`sysupgrade -n`, console 57600).
2. Optionally `CONFIG_PACKAGE_libmraa-python3=y`.
3. Optionally restore 15.05 `custom/` + `cgi-bin/test.py` into `mtk-linkit-webui` (python3 port).
4. Need original sources for `otdr_emu` and `xmfhwxx` before musl rebuild.
5. Hardware: GPIO sysfs on 6.12, I2C/mraa, product CLI, LuCI vs XMF GUI.
6. Image trim: **section 2 only**. 30 MB image is already **xz** squashfs (kernel ~2.1 MiB). 24 MiB without dropping Samba/Python/LuCI needs GoldenImage off squashfs (or ksmbd instead of samba4). See `IMAGE_TRIM_LIST.md` §8.

---

## 9. Token rule for later Cursor sessions

1. Read this file. Trust it.
2. Open one related doc if needed. Do not re-read all docs.
3. Do not grep `openwrt15.05/{staging_dir,build_dir,feeds}`.
4. If this file conflicts with the tree, the tree wins — then **update this file** in both docs dirs.
