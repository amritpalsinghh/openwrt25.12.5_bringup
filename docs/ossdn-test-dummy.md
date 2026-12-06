# ossdn-test_dummy

[← Back to Main README](../README.md) · [ossdn-test (real CLI)](./ossdn-test.md) · [helloworld / hellocpp](./helloworld_hellocpp.md)

Dummy package that copies the **ossdn-test OpenWrt layout** and prints one line. It does **not** talk to I2C, UART, GPIO, or any XMF library. It does **not** replace `/bin/ossdn-test`.

**Tree:** `openwrt25.12.5_bringup`  
**Feed:** `linkit/mypackages` (`src-link ../mypackages`)  
**Package directory:** `linkit/mypackages/application/ossdn-test_dummy`  
**OpenWrt makefile name:** `ossdntest-dummy`  
**On the device:** `/bin/ossdn-test-dummy`

---

## 1. What this is

A teaching / smoke-test sibling of `ossdntest`. Same wrapper Makefile pattern, same inner `files/` + `files/src/` + `bin/` layout. The C program only prints:

```text
hello ossdn-test test
```

| Item | Real `ossdn-test` | This dummy |
| --- | --- | --- |
| Folder | `application/ossdn-test/` | `application/ossdn-test_dummy/` |
| PKG_NAME | `ossdntest` | `ossdntest-dummy` |
| Binary | `/bin/ossdn-test` | `/bin/ossdn-test-dummy` |
| Source | `files/src/ossdn_test.c` | `files/src/ossdn_test_dummy.c` |
| Inner make | `files/Makefile` → `bin/ossdn-test` | `files/Makefile` → `bin/ossdn-test-dummy` |
| DEPENDS | libmraa + XMF interface libs | **none** (no product libs) |
| Behaviour | product CLI (OTDR/OCM/LED/…) | one `printf` |

Use this to prove the feed, GCC 14 wrapper, and `apk add` path without hardware.

---

## 2. Architecture (matches ossdn-test)

```text
linkit/mypackages/application/ossdn-test_dummy/
├── Makefile                 # OpenWrt package wrapper (25.12.5)
└── files/
    ├── Makefile             # inner compile (bin/ + .obj/ + src/)
    └── src/
        └── ossdn_test_dummy.c
```

### 2.1 Outer Makefile (`Makefile`)

Same steps as `ossdn-test/Makefile`:

- `include $(TOPDIR)/rules.mk` then `package.mk` then `$(TOPDIR)/mypackages/gcc14-legacy.mk`
- `PKG_NAME` / `PKG_VERSION:=1.0.0` / `PKG_RELEASE:=1` / `PKG_LICENSE`
- Empty `Build/Configure`
- `Build/Prepare` copies `./files/.` into `$(PKG_BUILD_DIR)`
- `Build/Compile` runs inner make with `TARGET_CC`, `TARGET_CFLAGS`, `GCC14_LEGACY_CFLAGS`, `TARGET_LDFLAGS`
- `Package/.../install` puts the binary in `/bin/`

No `DEPENDS` on `libmraa` or the XMF `.so` files.

### 2.2 Inner Makefile (`files/Makefile`)

Same shape as `ossdn-test/files/Makefile`:

- `INCLUDES += -I./inc/`
- `TEST_BINDIR = bin`, `OBJDIR = .obj`
- `SRCS` → `.obj/%.o` from `src/%.c`
- `all: clean directories $(TEST_BIN)`
- Link with `$(CC) $(LDFLAGS) -std=gnu99`

`LIB` is empty (real ossdn-test links `-lmraa -locminterface …`).

### 2.3 C source

```c
#include <stdio.h>

int main(void)
{
	printf("hello ossdn-test test\n");
	return 0;
}
```

---

## 3. `.config`

Bringup uses **module / APK** (`=m`), same as `ossdntest`. Do not mix `=y` and `=m` for this package.

```
CONFIG_PACKAGE_ossdntest-dummy=m
```

Keep `CONFIG_PACKAGE_ossdntest=m` if you still want the real CLI.

To bake the dummy into squashfs instead:

```
CONFIG_PACKAGE_ossdntest-dummy=y
```

then `make defconfig` and a full image build (only if you ask for a firmware rebuild).

---

## 4. Feed install (once after adding the folder)

`feeds/` is gitignored. From `linkit/`:

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
./scripts/feeds update mypackages
./scripts/feeds install ossdntest-dummy
ls -l feeds/mypackages/application/ossdn-test_dummy
ls -l package/feeds/mypackages/ossdntest-dummy
```

The **make directory** is the folder name `ossdn-test_dummy`. The **APK name** is `ossdntest-dummy`.

---

## 5. Compile (APK only — no firmware rebuild)

```bash
cd /home/amrit/XMF_H/openwrt/openwrt25.12.5_bringup/linkit
make package/ossdn-test_dummy/compile V=s
ls -l bin/packages/mipsel_24kc/mypackages/ossdntest-dummy-*.apk
```

Expect `ossdntest-dummy-1.0.0-r1.apk`.

---

## 6. Install on the board

OpenWrt 25.12.5 uses **apk**, not opkg. Console **ttyS2 57600**. `--allow-untrusted` is required for a local APK. `--network=no` if WAN is down.

USB stick (lab path):

```sh
mkdir -p /mnt/usb
mount /dev/sda1 /mnt/usb
apk --network=no add --allow-untrusted /mnt/usb/GPIO/ossdntest-dummy-1.0.0-r1.apk
ossdn-test-dummy
```

SSH:

```bash
scp bin/packages/mipsel_24kc/mypackages/ossdntest-dummy-*.apk root@${BOARD}:/tmp/
ssh root@$BOARD 'apk add --allow-untrusted /tmp/ossdntest-dummy-*.apk && ossdn-test-dummy'
```

Expect:

```text
hello ossdn-test test
```

`ossdn-test` (no `-dummy`) is unchanged. `ldd /bin/ossdn-test-dummy` should show musl (`ld-musl-mipsel.so.1`), not uClibc.

---

## 7. Precautions

- This is **not** the product CLI. Do not point `xmfh-init-script` at it.
- Do not overwrite `/bin/ossdn-test`.
- Do not add XMF library `DEPENDS` “to look more real” — the point is a feed/apk smoke test.
- Do not copy this into `openwrt15.05`.
- Do not rebuild firmware unless you set `=y` and ask for an image.

---

**OpenWrt:** v25.12.5 bringup · **Package:** `ossdntest-dummy` · **Binary:** `/bin/ossdn-test-dummy`
