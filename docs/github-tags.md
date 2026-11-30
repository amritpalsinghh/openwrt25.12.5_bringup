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

Work directory for the recreate commands below:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
```

`v0.0.1`–`v0.0.4` are **already on GitHub**. Recreate those only on another repo, or after deleting the tag (section 1). `v0.0.5` and `v0.0.6` are **not** on GitHub until you commit the matching milestone, run the command in that section, and push. An earlier draft of `v0.0.5` was docs-only; the body below (init + USB) is the one to use.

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

## 3. Next tag after `v0.0.6`

After the next milestone is **committed and pushed** on `main`:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup
git tag -l --sort=v:refname
git tag -a v0.0.7 -m "$(cat <<'EOF'
Title of the next milestone

- Bullet.
EOF
)"
git push origin v0.0.7
```

On GitHub: **Releases** → the tag appears after the push. Optional: **Draft a new release** from that tag if you want a download page; the tag itself is enough to mark the milestone.

---

**Repo:** `amritpalsinghh/openwrt25.12.5_bringup`  
**Tags recorded:** `v0.0.1` … `v0.0.4` on GitHub; `v0.0.5` (init + USB) and `v0.0.6` (ossdn-test issues) commands ready after those milestones are committed
