# GitHub tags — commands (this repo and any other)

[← Back to Main README](../README.md)

How this project tags GitHub, every tag created so far, and the same commands for **any other git repo**.

**This repo:** `openwrt25.12.5_bringup`  
**Remote:** `git@github.com:amritpalsinghh/openwrt25.12.5_bringup.git`  
**Convention:** annotated tags `v0.0.N` on `main`, then `git push origin <tag>`.

Do **not** use a lightweight tag (`git tag v0.0.N` with no `-a`). GitHub shows the message only for **annotated** tags (`-a -m`).

---

## 1. Same commands on any repository

From the repo root (must already have a commit you want to mark):

```bash
cd /path/to/the/repo
git status -sb          # working tree should be clean; push commits first
git remote -v           # confirm origin
```

**Create and publish one tag:**

```bash
# TAG=v0.0.N   (next unused number)
# First line = title. Blank line. Then bullets.

git tag -a "$TAG" -m "$(cat <<'EOF'
Title of this milestone

- Point one.
- Point two.
EOF
)"

git push origin "$TAG"
```

**See tags (local and GitHub):**

```bash
git fetch origin --tags
git tag -l --sort=v:refname
git tag -l -n99 --sort=v:refname
git show "$TAG"
```

**Fix a tag you have not shared yet:**

```bash
git tag -d "$TAG"
# recreate with git tag -a ... then push
```

**Fix a tag already on GitHub** (rewrites history of that tag; others who fetched it must re-fetch):

```bash
git tag -d "$TAG"
git push origin ":refs/tags/$TAG"
# recreate locally, then:
git push origin "$TAG"
```

**Tag a commit that is not HEAD:**

```bash
git tag -a "$TAG" <commit> -m "Title"
git push origin "$TAG"
```

Rules used here: commit and push `main` **before** tagging; one tag per milestone; keep the body high-level (what shipped), not build internals.

---

## 2. Tags on this repository (so far)

| Tag | Date | Meaning | Documentation |
| --- | --- | --- | --- |
| `v0.0.1` | 21 Nov 2026 | First migration start | [initial_setup.md](./initial_setup.md) |
| `v0.0.2` | 22 Nov 2026 | Minimal OpenWrt 25.12.5 bring-up (setup) | [initial_setup.md](./initial_setup.md), [migration.md](./migration.md) |
| `v0.0.3` | 22 Nov 2026 | helloworld + hellocpp as modules; image ~5.7 MB | [helloworld_hellocpp.md](./helloworld_hellocpp.md) |
| `v0.0.4` | 23 Nov 2026 | ossdn-test product CLI as add-on package | [ossdn-test.md](./ossdn-test.md) (enable) |
| `v0.0.5` | 26 Nov 2026 | xmfh-init-script bring-up + USB stick APK kmods | [project-phases.md](./project-phases.md), [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md), [ossdn-test-install.md](./ossdn-test-install.md), [ossdn-test-testplan.md](./ossdn-test-testplan.md), [ossdn-test.md](./ossdn-test.md) |
| `v0.0.6` | 30 Nov 2026 | ossdn-test issues, solutions, and companion changes | [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md), [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md), [ossdn-test-source-changes.md](./ossdn-test-source-changes.md), [migration-journey-kt.md](./migration-journey-kt.md) |
| `v0.0.7` | 1 Dec 2026 | GPIO 512+N, apk-new, I2C/libmraa r5, power daemon; remaining NACKs | [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) issues 4–8, [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md) |
| `v0.0.8` | 2 Dec 2026 | LED 1810, OSA cal 1725, productinfo Firmware Ver (issues 9–11) | [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) issues 9–11 |
| `v0.0.9` | 7 Dec 2026 | Empty-board replay, release bundle, dummy CLI, error-code catalog, daemons | [empty-linkit-bringup.md](./empty-linkit-bringup.md), [release/RELEASE.md](../release/RELEASE.md), [ossdn-test-dummy.md](./ossdn-test-dummy.md), [ossdn-test-error-codes.md](./ossdn-test-error-codes.md), [ossdn-test-daemons.md](./ossdn-test-daemons.md) |

Work directory for the recreate commands below:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
```

`v0.0.1`–`v0.0.4` are **already on GitHub**. Recreate those only on another repo, or after deleting the tag (section 1). `v0.0.5`–`v0.0.9` are **not** on GitHub until you commit the matching milestone, run the command in that section, and push. An earlier draft of `v0.0.5` was docs-only; the body below (init + USB) is the one to use.

---

### v0.0.1 — migration start

```bash
git tag -a v0.0.1 -m "$(cat <<'EOF'
This is the basic step to start the Migration to OpenWrt25.12.5
EOF
)"
git push origin v0.0.1
```

---

### v0.0.2 — OpenWrt bring-up (setup)

```bash
git tag -a v0.0.2 -m "$(cat <<'EOF'
- OpenWrt v25.12.5 bring-up for MediaTek LinkIt Smart 7688
- Revision r33051-f5dae5ece4, target ramips/mt76x8
- Board: DEVICE_mediatek_linkit-smart-7688 in linkit/.config
- Setup only: pinned feeds, defconfig, prereq; no firmware make
- linkit/ vendored without upstream .git; docs and scripts in the parent repo
- Tracked: OpenWrt source, .config, feeds.conf (clone can rebuild)
- Ignored: bin/, build_dir/, dl/, staging_dir/, tmp/, feeds/, logs, keys
- After clone: cd linkit && ./scripts/feeds update -a && ./scripts/feeds install -a && make
- Host prep: ./scripts/initial_setup.sh (does not overwrite a valid linkit/)
- Next: menuconfig, image build, then 15.05 product migration
EOF
)"
git push origin v0.0.2
```

---

### v0.0.3 — helloworld / hellocpp

```bash
git tag -a v0.0.3 -m "$(cat <<'EOF'
helloworld and hellocpp module enable and build done.image size is 5.7MB
EOF
)"
git push origin v0.0.3
```

---

### v0.0.4 — ossdn-test

```bash
git tag -a v0.0.4 -m "$(cat <<'EOF'
ossdn-test — product test CLI enabled on the new OpenWrt image

- This is the same XMF-H test program used on the old 15.05 product, now running on 25.12.5.
- It talks to the instrument stack (OTDR, OCM, I2C, LEDs, battery, events).
- It is installed as an add-on package, not baked into the firmware image.
- The support libraries it needs are already in the image.
- Behaviour matches the old product; only the build was updated so it compiles on the new system.
- Extra old extras (web UI files, old websocket library, OTDR emulator binaries) are not part of this enable.
- The program starts on the board; commands that need real hardware still need that hardware attached.
- Product info is created at boot-time on the old product; here you may need to run that step once before reading product info.
- This is not a network or wireless change.
EOF
)"
git push origin v0.0.4
```

---

### v0.0.5 — xmfh-init-script bring-up and USB stick APK install

`v0.0.4` marked ossdn-test as an add-on. This tag is **boot init** (so product info is created after reboot) plus **USB kmods** so APKs can be copied from a pendrive. Commit and push `main` **before** tagging.

Docs in this tag:

| File | What it is for |
| --- | --- |
| [project-phases.md](./project-phases.md) | Phase 4: init slice after ossdn-test enable |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issue 1 productinfo 1201; issue 2 apk ran imageflash/wifiwait (r1→r2) |
| [ossdn-test-install.md](./ossdn-test-install.md) | APK not in image; SSH copy; USB stick after kmods |
| [ossdn-test-testplan.md](./ossdn-test-testplan.md) | Auto productinfo after reboot; what still cannot run |
| [ossdn-test.md](./ossdn-test.md) | CLI enable; USB kmods in config |

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup

git tag -a v0.0.5 -m "$(cat <<'EOF'
xmfh-init-script bring-up and USB stick APK install

Boot init (xmfh-init-script)
- START=99 seeds /tmp/product_info.json and runs boottimeproductinfo after reboot
- Missing otdr_emu / gauge / flashers skipped so productinfo still runs (no 15.05 emu exit)
- wifiwait and imageflash not started; network left as reset
- r2: those two scripts live in /usr/lib/xmfh/ (not /etc/init.d) so apk add does not run them

USB pendrive
- Image kmods: kmod-usb-core, kmod-usb-storage, kmod-scsi-core, kmod-fs-vfat (=y)
- Copy ossdntest / xmfh-init-script APKs on a FAT32 stick; mount /dev/sda1; apk --network=no add --allow-untrusted
- Needs a new sysupgrade for USB on the board; U-Boot USB still flashes firmware, not APKs

Docs
- Phases: docs/project-phases.md
- Init / productinfo 1201: docs/ossdn-test-troubleshooting.md (issues 1–2)
- USB copy: docs/ossdn-test-install.md
- Test plan: docs/ossdn-test-testplan.md
- CLI enable: docs/ossdn-test.md
EOF
)"

git push origin v0.0.5
```

---

### v0.0.6 — ossdn-test issues, solutions, and changes

`v0.0.5` covered boot init + USB. This tag is **runtime ossdn-test failures** on a packed unit and the companions that fix them **without changing `ossdn_test.c`**. Commit and push `main` **before** tagging.

Docs in this tag:

| File | What it is for |
| --- | --- |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issue 1 productinfo 1201; issue 2 apk imageflash; issue 3 empty JSON / slave inits |
| [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md) | 1701 / 1751 / 1801 / 1028 / 1253 / gpio14; I2C vs power daemon |
| [ossdn-test-source-changes.md](./ossdn-test-source-changes.md) | Library musl / GCC 14 diffs; CLI source unchanged |
| [migration-journey-kt.md](./migration-journey-kt.md) | Full journey for KT / presentation |

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git status -sb
git tag -a v0.0.6 -m "$(cat <<'EOF'
ossdn-test issues classified and fixed without changing ossdn_test.c.
Boot cache, I2C bus, GPIO, and power daemon now match 15.05 enough for slaves to answer.

Issues
- productinfo 1201 / empty msg: /tmp/product_info.json missing after reboot
- JSON exists but all keys empty: slaves never filled the cache
- batterymanagement 1701, diagdata 1751, mirror 1801/1871: mraa I2C bus 0 missing
- powermgt 1028 and osa_cal 1253: no /tmp/powermgt_daemon socket
- eventTest: /sys/class/gpio/gpio14/value not exported
- apk add r1 ran imageflash/wifiwait (helpers wrongly in /etc/init.d)

Solutions and changes
- xmfh-init-script: seed JSON + boottimeproductinfo; skip missing emu (no 15.05 exit)
- r2: wifiwait/imageflash in /usr/lib/xmfh/; r3: GPIO 0/2/14/17 with console errors
- kmod-i2c-core + kmod-i2c-mt7628 APKs for /dev/i2c-0 (15.05 kmod-i2c-ralink)
- powermgt-daemon APK so OTDR/OCM init can connect
- Libraries only: termios, pthread_t=0, logMgr extern, GCC 14 prototypes; CLI source unchanged
- Docs: ossdn-test-troubleshooting.md (issues 1–3), ossdn-test-slave-peripherals.md, source-changes.md
EOF
)"
git push origin v0.0.6
```

---

### v0.0.7 — GPIO sysfs, I2C/libmraa, power daemon (bus opens; slaves NACK)

`v0.0.6` classified runtime failures. This tag is **kernel 6.12 GPIO numbers**, **apk not leaving `.apk-new`**, **I2C kmods + libmraa without `/dev/mem`**, and **powermgt-daemon**. After libmraa r5 the bus **opens**; remaining codes are **NACK**, not init-NULL. Commit and push `main` **before** tagging. `ossdn_test.c` still unchanged.

Docs in this tag:

| File | What it is for |
| --- | --- |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issues 4–8: GPIO 512, apk-new, GPIO0-before-hwrev, libmraa mmap, all-slave NACK |
| [ossdn-test-slave-peripherals.md](./ossdn-test-slave-peripherals.md) | EEPROM 0x56, Freescale 0x21, I2C vs power socket |

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git status -sb
git tag -l --sort=v:refname
git tag -a v0.0.7 -m "$(cat <<'EOF'
GPIO, I2C, and power-daemon bring-up on OpenWrt 25.12.5.
Bus and GPIO now open; remaining errors are slave NACKs, not init-NULL.

GPIO (kernel 6.12 sysfs)
- gpiochip bases are 512 / 544 / 576, not 0 as on 15.05
- SoC GPIO N maps to sysfs 512+N (proven: 512=GPIO0, 514=GPIO2, 526=GPIO14, 529=GPIO17)
- echo 0 / 14 / 17 failed with invalid GPIO; init r3 still used raw numbers
- init r4: gpio_setup exports gpiochip bank0 base + N and logs the mapping
- HardwareEventCallback r2: gpio14 / gpio2 via /tmp/xmfh_gpio_base (or gpiochip512)
- otdr_interface r2: OtdrSwitchUart writes gpio(base+17), not gpio17
- init r6: pulse GPIO0 (slave enable) low then high before ossdn-test hwrev
- init r7: sleep 2 after the enable pulse; print gpio512 value (expect 1)

Init script packaging (apk)
- apk treats /etc as config; r4 init landed as xmfh-init-script.apk-new
- live /etc/init.d/xmfh-init-script stayed the old script (still exported gpio0)
- r5: boot body moved to /usr/lib/xmfh/xmfh-boot; thin /etc/init.d wrapper
- preinst deletes the live init so apk does not keep .apk-new
- r2 already moved wifiwait / imageflash out of /etc/init.d (apk must not run them)
- PKG_RELEASE 4 through 7; install with --network=no --allow-untrusted --force-reinstall
- apk cache warnings for downloads.openwrt.org packages.adb are expected offline

I2C kernel
- kmod-i2c-core=y and kmod-i2c-mt7628=y (15.05 used kmod-i2c-ralink)
- DTS &i2c status okay; pinctrl i2c_pins is GPIO4 SCL / GPIO5 SDA
- board has crw------- /dev/i2c-0 after the I2C image / kmods
- 15.05 remuxed I2C through /dev/mem; this kernel has CONFIG_DEVMEM unset

libmraa 2.2.0
- LinkIt mtk_common() required /dev/mem mmap of GPIOMODE before describing I2C bus 0
- mmap failed so mraa_i2c_init(0) returned NULL
- that produced 2251 FSCALE_INIT, 1720 OP_SW_INIT, 1801 LED_INIT, 1701 BatteryAPIInit, 1740 ADC_INIT
- patch 040: mmap failure is non-fatal; mtk_set_pinmux no-ops if gpio_mmap_reg is NULL
- libmraa-2.2.0-r5.apk installed; those init-NULL codes are gone
- CONFIG_DEVMEM was not enabled; I2C uses kernel pinctrl /dev/i2c-0

Power management daemon
- 1028 OTDR_INIT was missing Unix socket /tmp/powermgt_daemon
- package powermgt-daemon 1.0.0-r1: /bin/powermgt-daemon
- init path is /etc/init.d/powermgt_daemon (underscore), not rc.common
- enable prints usage; start works and creates the socket
- after start: console shows OTDR Powered off (1028 gone)

Verified on the board after libmraa r5
- gpiochip bank0 base=512; SoC GPIO 0 / 2 / 14 / 17 map correctly
- /dev/i2c-0 present
- Freescale / LED / battery / ADC init succeed (no 2251 / 1801 / 1701 / 1740)
- 1028 gone; OTDR Powered off
- otdr_emu and gaugeSet still skipped (no musl sources)

Still open (issue 8 — all slaves NACK)
- 2103 EEPROM Hardware Revision Failed (getEEPROMHardRev masks 2100 / 2104 as 2103)
- 2751 DEVICE_I2C_NACK on PwrMgtMCU slave 0x21
- 1786 OP_NACK optical switch enable
- 1813 LED_NACK LED controller enable
- 1718 BATTERYAPI_NACK charge cycle and charger temp
- 1743 ADC_READ_WORD; IO expander data fail; empty boottime productinfo JSON
- next probe: cat /sys/class/gpio/gpio512/value (expect 1)
- next probe: pinctrl pinmux-pins for i2c / gpio4 / gpio5
- same 15.05 addresses: EEPROM 0x56, Freescale 0x21
- if gpio512=1 and pinmux is i2c, leftover is electrical (enable / harness), not C

Not changed
- ossdn_test.c unchanged
- otdr_emu / xmfhwxx not invented
- firmware not rebuilt only to turn on DEVMEM
- network left as reset; wan.device=apcli0 not deleted

Docs
- ossdn-test-troubleshooting.md issues 4 through 8
- ossdn-test-slave-peripherals.md
- github-tags.md this command
EOF
)"
git push origin v0.0.7
```

---

### v0.0.8 — LED brightness, OSA GPIO, productinfo versions (issues 9–11)

`v0.0.7` opened I2C and GPIO. This tag is **LED PWM 1810**, **osa_cal 1725**, and **productinfo Firmware Ver**. Commit and push `main` **before** tagging. `ossdn_test.c` still unchanged. `otdr_emu` still blocked (Emulator Ver stays empty).

Docs in this tag:

| File | What it is for |
| --- | --- |
| [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) | Issues 9–11: LED 1810, OSA 1725, productinfo `: v` banner |

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git status -sb
git tag -l --sort=v:refname
git tag -a v0.0.8 -m "$(cat <<'EOF'
LED, OSA GPIO, and productinfo versions on OpenWrt 25.12.5 (issues 9–11).

Issue 9 — LED brightness 1810
- on/off worked; enable + ALL/ALM brightness failed LED_WRITE_ERROR (1810)
- libmraa 2.2 SMBus I2C_BLOCK_DATA was not the 15.05 Freescale length/seq/'w' frame
- patch 041: raw write(); read returns 0 on error; libmraa 2.2.0-r6
- libledinterface r2: 100 kHz, re-set 0x21, retry enable 5×; i2c_uC_comm int not size_t

Issue 10 — osa_cal GPIO 1725
- OCM/OTDR/SFP init OK; osaCalibration failed GPIO_INIT_ERROR on first OSWcal write
- OPSWGPIOWrite(37) then (3): mraa_gpio_init(37) is not a LinkIt pin (map 0–31)
- kernel 6.12 sysfs is 512+N (549 / 515); use mraa_gpio_init_raw(base+N)
- libi2cinterface 1.0-r2 (same helper as OTDR / HwEvent)

Issue 11 — productinfo incomplete versions
- JSON present (not 1201); Hardware Rev / Serial / Freescale Package already filled
- Firmware Ver empty: stock /etc/banner has no ": v" (15.05 had : v4.1.4.38)
- init r8 appends : v25.12.5; wait for /tmp/powermgt_daemon; re-run boottimeproductinfo
- OTDR Emulator Ver stays empty (otdr_emu blocked); ossdn_test.c unchanged
EOF
)"
git push origin v0.0.8
```

---

### v0.0.9 — empty-board replay, release bundle, dummy CLI, error-code catalog, daemons

`v0.0.8` closed LED **1810**, OSA **1725**, and Firmware Ver. This tag is **how to replay an empty LinkIt**, the **release folder**, **ossdn-test_dummy**, the **error-code catalog**, and **supporting daemons**. Commit and push `main` **before** tagging. `ossdn_test.c` still unchanged. `otdr_emu` still blocked.

If `v0.0.9` already exists (local or GitHub), delete it first (commands in the chat / section 1), then recreate with the body below.

Docs in this tag:

| File | What it is for |
| --- | --- |
| [empty-linkit-bringup.md](./empty-linkit-bringup.md) | Empty board → current stage: prereqs, APKs, cmds, precautions |
| [release/RELEASE.md](../release/RELEASE.md) | Staged firmware + APKs; source path and what each file enables |
| [ossdn-test-dummy.md](./ossdn-test-dummy.md) | Hello-only clone of ossdn-test package layout |
| [ossdn-test-error-codes.md](./ossdn-test-error-codes.md) | All CLI codes by feature: meaning, depends-on, how to solve |
| [ossdn-test-daemons.md](./ossdn-test-daemons.md) | powermgt-daemon, watchdog, boot init: create and run |

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git status -sb
git tag -l --sort=v:refname
git tag -a v0.0.9 -m "$(cat <<'EOF'
Empty-board replay, release bundle, dummy CLI, error-code catalog, and supporting daemons on OpenWrt 25.12.5.

Replay — empty LinkIt to current stage
- empty-linkit-bringup.md: prereqs, APKs, every cmd, file locations, precautions
- issues 1–11 as category/subcategory bullets so a new board can catch this stage

Release — staged files for USB bring-up
- release/firmware, apk, kmod, optional, patches; RELEASE.md maps source path to what each file enables
- latest: ossdntest r1, init r8, powermgt r1, libmraa r6, led/i2c/hwevent/otdr r2

Dummy module — ossdn-test_dummy
- same 25.12.5 package layout; PKG_NAME ossdntest-dummy 1.0.0-r1
- /bin/ossdn-test-dummy prints hello ossdn-test test; no XMF lib DEPENDS

Error codes — feature catalog
- ossdn-test-error-codes.md: meaning, depends-on, how to solve by feature
- init-NULL vs NACK vs GPIO 512+N vs missing daemon; 2103/1810 masking noted

Daemons — how they are created and run
- ossdn-test-daemons.md: powermgt-daemon binds Unix socket /tmp/powermgt_daemon
- pwrmgt_daemonstchk keep-alive; xmfh-init-script START=99 starts the watchdog
- /etc/init.d/powermgt_daemon is not rc.common (start not enable); do not touch the socket
EOF
)"
git push origin v0.0.9
```

---

## 3. Next tag after `v0.0.9`

After the next milestone is **committed and pushed** on `main`:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git tag -l --sort=v:refname
git tag -a v0.0.10 -m "$(cat <<'EOF'
Title of the next milestone

- Bullet.
EOF
)"
git push origin v0.0.10
```

On GitHub: **Releases** → the tag appears after the push. Optional: **Draft a new release** from that tag if you want a download page; the tag itself is enough to mark the milestone.

---

**Repo:** `amritpalsinghh/openwrt25.12.5_bringup`  
**Tags recorded:** `v0.0.1` … `v0.0.4` on GitHub; `v0.0.5`–`v0.0.9` commands ready after those milestones are committed (`v0.0.9` = replay / release / dummy / error codes / daemons)
