# Daemons and boot services that support ossdn-test

[← Back to Main README](../README.md) · [Empty board replay](./empty-linkit-bringup.md) · [Error codes](./ossdn-test-error-codes.md) · [Troubleshooting](./ossdn-test-troubleshooting.md) · [Slave / peripherals](./ossdn-test-slave-peripherals.md) · [Release APKs](../release/RELEASE.md)

What runs **in the background** so `/bin/ossdn-test` can talk to OTDR, OCM/CTM, and SFP on OpenWrt **v25.12.5** bringup. The CLI itself is **not** a daemon: each `ossdn-test …` is a short process that **connects** to these services.

**Tree:** `openwrt25.12.5_bringup`  
**Date:** 7 December 2026

---

## 1. What actually has to be running

`ossdn-test` uses three kinds of background support. Only the first is a long-lived Unix-socket **daemon**.

| Kind | Name | Process / path | Needed for |
| --- | --- | --- | --- |
| **Daemon** | `powermgt-daemon` | `/bin/powermgt-daemon` · socket `/tmp/powermgt_daemon` | OTDR / OCM / SFP **power on/off** (codes **1028**, **1253**, **1055**) |
| **Watchdog script** | `pwrmgt_daemonstchk` | `/etc/pwrmgt_daemonstchk` (loop) | Restarts the daemon if it dies |
| **Boot service** | `xmfh-init-script` | `/etc/init.d/xmfh-init-script` → `/usr/lib/xmfh/xmfh-boot` | GPIO 512+N, seed JSON, start the watchdog, `boottimeproductinfo` |
| **Not on this image** | `otdr_emu` | would be `/etc/init.d/otdr_emu.sh` · socket `/tmp/ii_vi_otdr_emu` | SPEED_MODE / Emulator Ver — **blocked** (no musl sources) |

I2C (`/dev/i2c-0`), GPIO sysfs, and UART (`ttyS0` / `ttyS1`) are **kernel nodes**, not daemons. Without them the daemon still **starts** and still **binds the socket**, but power rails will not switch.

```text
  boot (START=99)
       │
       ▼
  /etc/init.d/xmfh-init-script
       │  (thin wrapper)
       ▼
  /usr/lib/xmfh/xmfh-boot
       │  GPIO 512+N, hwrev, …
       │  launches  /etc/pwrmgt_daemonstchk  (background)
       │                 │
       │                 │  every 5s: pidof powermgt-daemon
       │                 ▼
       │           /etc/init.d/powermgt_daemon start
       │                 │
       │                 ▼
       │           /bin/powermgt-daemon
       │                 bind/listen  /tmp/powermgt_daemon
       │
       ▼
  ossdn-test  (CLI, not a daemon)
       connect() → /tmp/powermgt_daemon
       send "otdron" / "otdroff" / "ctmon" / "sfpon" / …
```

---

## 2. How they are created (packages)

| Package | Source | APK | What it installs |
| --- | --- | --- | --- |
| `powermgt-daemon` | `linkit/mypackages/application/powermgt-daemon/` | `powermgt-daemon-1.0.0-r1.apk` | `/bin/powermgt-daemon`, `/etc/init.d/powermgt_daemon`, `/etc/pwrmgt_daemonstchk` |
| `xmfh-init-script` | `linkit/mypackages/application/xmfh-init-script/` | `xmfh-init-script-1.0.0-r8.apk` | `/etc/init.d/xmfh-init-script`, `/usr/lib/xmfh/{xmfh-boot,wifiwait.sh,imageflash.sh,banner}` |
| `libmraa` | packages feed + patches 040/041 | `libmraa-2.2.0-r6.apk` | I2C for the daemon (`PCF8575` **0x27**) |
| `liblog-maker` | feed library | built-in / APK | `/var/log/POWER.log` from the daemon |
| `ossdntest` | `application/ossdn-test/` | CLI client | connects to the socket; **does not** start the daemon |

`.config`: `CONFIG_PACKAGE_powermgt-daemon=m` and `CONFIG_PACKAGE_xmfh-init-script=m`.

Compile:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/powermgt-daemon/compile V=s
make package/xmfh-init-script/compile V=s
```

Install on the board (USB / SCP):

```bash
apk add --allow-untrusted /tmp/powermgt-daemon-1.0.0-r1.apk
apk add --allow-untrusted /tmp/xmfh-init-script-1.0.0-r8.apk
```

`powermgt-daemon` **DEPENDS** `libmraa`, `liblog-maker`, `libpthread`. Install libmraa **r6** first if I2C bus 0 would otherwise stay NULL.

---

## 3. powermgt-daemon (the power socket)

### 3.1 What it is

Long-running process that **powers OTDR, CTM (OCM), and SFP** through I2C expander **PCF8575 at 0x27** on bus 0. Clients (`ossdn-test` libraries) send short ASCII commands on a **Unix domain socket**.

| Item | Value |
| --- | --- |
| Binary | `/bin/powermgt-daemon` |
| Init script | `/etc/init.d/powermgt_daemon` (**underscore**, not hyphen) |
| Socket | `/tmp/powermgt_daemon` (`SOCK_PATH` in `powermgt_daemon.c`) |
| Log | `/var/log/POWER.log` |
| I2C | `mraa_i2c_init(0)` · address **0x27** · 100 kHz |
| APK init style | **not** `/etc/rc.common` — only `{start\|stop}` |

### 3.2 How it is started

The init file is a classic SysV helper, **not** OpenWrt `rc.common`:

```bash
/etc/init.d/powermgt_daemon start
```

That runs:

```text
start-stop-daemon -q -S -b -x /bin/powermgt-daemon
```

`-b` backgrounds the binary. **`enable` prints usage** (`Usage: … {start|stop}`). There is **no** `/etc/rc.d` symlink from this script. Boot start happens only because **`xmfh-boot` launches `pwrmgt_daemonstchk`**, which calls `start` if `pidof powermgt-daemon` fails.

Manual stop:

```bash
/etc/init.d/powermgt_daemon stop
# or:
start-stop-daemon -K -x /bin/powermgt-daemon
```

### 3.3 What `main()` does

1. Installs signal handlers (SIGINT, SIGHUP, SIGTERM, …) that deinit I2C and close sockets.
2. `PowerManagementInit()` — open I2C 0, set 0x27, 100 kHz. **Failure here does not abort** — the process still binds the socket (so `ls /tmp/powermgt_daemon` can succeed while rails stay dead).
3. `socket(AF_UNIX)` → `unlink` old path → `bind` `/tmp/powermgt_daemon` → `listen(3)`.
4. Forever: `accept()` a client, **`fork()`** a child, child `recv()` commands and replies.
5. Child handles one connection until `exit` or disconnect.

**Do not `touch /tmp/powermgt_daemon`.** That creates a regular file; `connect()` then fails with **1055** `POWER_SOCKET_INIT_FAILED`. Only the binary may create that path (it is a socket inode).

If a stale **file** is left after a crash:

```bash
rm -f /tmp/powermgt_daemon
/etc/init.d/powermgt_daemon start
ls -l /tmp/powermgt_daemon    # should show "s" (socket), not "-"
```

### 3.4 Commands on the socket (ASCII)

Libraries write these strings; the daemon answers with a status string.

| Client string | Who sends it | Effect |
| --- | --- | --- |
| `otdron` | `otdr_interface.c` (OTDR init) | Power OTDR on (expander bit) |
| `otdrforceon` | same family | Force OTDR on |
| `otdroff` | `power_off_otdr` / deinit | Power OTDR off |
| `otdrstatus` | status query | Read OTDR rail |
| `ctmon` | `ocm_interface.c` (OCM init) | Power CTM/OCM on |
| `ctmoff` | OCM deinit | Power CTM off |
| `sfpon` / `sfpforceon` / `sfpoff` / `sfpstatus` | `sfp_interface.c` | SFP cage power |
| `pcfread` | debug | Raw PCF8575 read |
| `exit` | child shutdown | Close that client |

CLI that **need** this socket:

| CLI | If socket missing |
| --- | --- |
| `ossdn-test otdr …` / `powermgt` | **1028** `OTDR_INIT_FAILED` |
| `ossdn-test osa_cal` (OCM init) | **1253** `OCM_INIT_ERROR` |
| `ossdn-test sfp` (when init powers the cage) | **1601** / **1615** / **1055** |
| `ossdn-test power_off_otdr` | **1055** if no socket; **OTDR Powered off** if daemon is up |
| `ossdn-test boottimeproductinfo` | OTDR/OCM version keys stay empty |

I2C-only CLIs (`led`, `batterymanagement`, `hwrev`, `diagdata`) **do not** need this daemon. They need `/dev/i2c-0` + libmraa r6.

### 3.5 Verify

```bash
pidof powermgt-daemon
ls -l /tmp/powermgt_daemon          # type srwx…
ls -l /dev/i2c-0
cat /var/log/POWER.log | tail
ossdn-test power_off_otdr           # expect: OTDR Powered off
```

---

## 4. pwrmgt_daemonstchk (keep-alive loop)

Not a C daemon. A **shell infinite loop** shipped in the same APK as `/etc/pwrmgt_daemonstchk`.

```sh
while :
do
    POWERMGT_DAEMON_PID=`pidof powermgt-daemon`
    if [ $? != 0 ]; then
        echo "powermgt-daemon is not running"
        /etc/init.d/powermgt_daemon start
    fi
    sleep 5
done
```

**Who starts it:** `xmfh-boot` (not the powermgt init script):

```text
if [ -x /etc/pwrmgt_daemonstchk ]; then
    # if not already in ps:
    /etc/pwrmgt_daemonstchk > /dev/null 2>&1 &
fi
```

If the APK is missing, boot prints: `pwrmgt_daemonstchk not installed; skip` (troubleshooting issue 6). Then **1028** until you install and `start`.

**Stop:** `xmfh-init-script stop` runs `killall pwrmgt_daemonstchk` then `/etc/init.d/powermgt_daemon stop`.

---

## 5. xmfh-init-script (boot orchestrator, not a daemon)

OpenWrt **rc.common** service, `START=99`. It **runs once at boot** (and after `apk add` postinst `enable` + start). It does not stay in `ps` after `xmfh-boot start` returns.

| Path | Role |
| --- | --- |
| `/etc/init.d/xmfh-init-script` | Thin wrapper (`start` → `xmfh-boot start`) |
| `/usr/lib/xmfh/xmfh-boot` | Real body (GPIO, ossdn-test calls, daemon watchdog) |

**Why two files:** apk treats `/etc/` as config. A live init script that differs becomes `.apk-new` and the **old** script keeps running (issue 5). Boot logic lives under `/usr/lib/xmfh/` so upgrades replace GPIO numbering.

What `xmfh-boot start` does that the **daemons** depend on:

1. Export GPIO **512+N** (0, then 14, 2, 17). Pulse GPIO0 (slave enable) **before** `hwrev`.
2. If `/etc/pwrmgt_daemonstchk` exists, start it (that starts `powermgt-daemon`).
3. Wait up to **15 s** for `/tmp/powermgt_daemon`, then sleep 3.
4. `ossdn-test boottimeproductinfo` (OTDR/OCM keys need the socket).
5. `ossdn-test power_off_otdr`.

Enable / run:

```bash
/etc/init.d/xmfh-init-script enable    # rc.common — this one works
/etc/init.d/xmfh-init-script start
```

`wifiwait.sh` and `imageflash.sh` are **installed** under `/usr/lib/xmfh/` but **not started** on bringup (network left reset; U-Boot/golden not rewritten).

---

## 6. otdr_emu (15.05 daemon — not on 25.12.5)

15.05 ran an emulator process. Clients in SPEED_MODE connect to **`/tmp/ii_vi_otdr_emu`** (`socket_client.c`). Boot used `/etc/init.d/otdr_emu.sh`.

Bringup **skips** it: `otdr_emu not installed; skip (no musl sources)`. Productinfo **Emulator Ver** stays empty. Do not invent a musl rebuild.

Normal (hardware) OTDR uses **UART `ttyS0`**, not this socket. The **power** socket is still required.

---

## 7. Boot vs manual (what to run on an empty board)

**After flash + APKs, if you reboot** and `xmfh-init-script` is enabled:

- `xmfh-boot` starts `pwrmgt_daemonstchk`
- that starts `powermgt-daemon`
- socket should appear within ~15 s

**If you only `apk add` without reboot:**

```bash
/etc/init.d/powermgt_daemon start     # required; enable does nothing
/etc/init.d/xmfh-init-script start    # GPIO + productinfo; optional if you only need the socket
ls -l /tmp/powermgt_daemon
ps w | grep -E 'powermgt-daemon|pwrmgt_daemonstchk'
```

Order that matches 15.05 enough for CLI:

1. Kernel I2C: `/dev/i2c-0` (kmods in the **running** kernel).
2. libmraa r6.
3. GPIO512 high (`xmfh-init-script` r8 or export by hand).
4. `powermgt-daemon` **start**.
5. Then `ossdn-test otdr` / `osa_cal` / `sfp`.

---

## 8. Precautions

- **Path is underscore:** `/etc/init.d/powermgt_daemon`. The script’s usage line says `powermgt-daemon` (hyphen) — that path does **not** exist.
- **`enable` is not rc.common** on the power init. Use **`start`**. The **xmfh** script **is** rc.common — `enable` is correct there.
- **Do not create the socket by hand.**
- **Do not `kill -9` the daemon and leave a leftover socket file** — `rm` then `start`.
- Socket present ≠ rails working. Need `/dev/i2c-0`, libmraa r6, GPIO0=1, expander **0x27** ACK (issue 8 if NACK).
- `start-stop-daemon -b` means the process is detached; `powermgt-daemon` in foreground on a console is only for debug.
- `pwrmgt_daemonstchk` will **restart** the daemon every 5 s if you stop it and leave the watchdog running. Kill the watchdog first if you want it down.
- `ossdn-test-dummy` does **not** need any of these daemons.

---

## 9. What is *not* a supporting daemon

| Thing | Why people confuse it | Reality |
| --- | --- | --- |
| `ossdn-test` | long CLI | One-shot process per command |
| `libmraa` / `liblog-maker` | “must be running” | Shared libraries in the daemon **and** CLI |
| `kmod-i2c-*` | adapter | Kernel modules; create `/dev/i2c-0` |
| `wifiwait.sh` | 15.05 background Wi-Fi wait | Installed, **not started** |
| `imageflash.sh` | 15.05 U-Boot/golden | Installed, **not started** |
| `ubus` watchdog line in `xmfh-boot` | `ubus call system watchdog` | OpenWrt watchdog tweak, not XMF power |

---

## 10. Quick failure map

| Symptom | Check | Action |
| --- | --- | --- |
| 1028 / 1253 | `ls /tmp/powermgt_daemon` | `apk add powermgt-daemon`; **`start`** |
| 1055 | socket missing or is a regular file | `rm -f` if not type `s`; start daemon |
| Socket exists, rails still off | `ls /dev/i2c-0`; POWER.log; gpio512 | libmraa r6; init r8; issue 8 NACK on 0x27 |
| Daemon dies after a few seconds | watchdog not installed | install APK so `pwrmgt_daemonstchk` exists; or start by hand |
| After reboot, no daemon | init script never starts it | `xmfh-init-script enable` **and** powermgt APK present |
| `enable` prints Usage | you used powermgt init | use `start` |
| Emulator Ver empty | no `otdr_emu` | expected on 25.12.5 |

---

**Related:** [empty-linkit-bringup.md](./empty-linkit-bringup.md) (install cmds) · [ossdn-test-error-codes.md](./ossdn-test-error-codes.md) §12 · [ossdn-test-troubleshooting.md](./ossdn-test-troubleshooting.md) issue 6 · [release/RELEASE.md](../release/RELEASE.md)
