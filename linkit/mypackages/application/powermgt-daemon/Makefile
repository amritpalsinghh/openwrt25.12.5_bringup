include $(TOPDIR)/rules.mk

PKG_NAME:=powermgt-daemon
PKG_VERSION:=1.0.0
PKG_RELEASE:=1

PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/package.mk
include $(TOPDIR)/mypackages/gcc14-legacy.mk

define Package/powermgt-daemon
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=powermgt-daemon - controls the OTDR,CTM and SFP
  DEPENDS:=+libmraa +liblog-maker +libpthread
endef

define Package/powermgt-daemon/description
  Power management daemon for OTDR, CTM and SFP.
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)/inc/mraa
	$(CP) $(CURDIR)/../../libraries/log_maker/files/. $(PKG_BUILD_DIR)/
	$(CP) ./files/. $(PKG_BUILD_DIR)/
	$(CP) $(STAGING_DIR)/usr/include/mraa/*.h $(PKG_BUILD_DIR)/inc/mraa/
endef

define Build/Configure
endef

define Build/Compile
	$(MAKE) -C $(PKG_BUILD_DIR) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include -I$(PKG_BUILD_DIR)/inc $(GCC14_LEGACY_CFLAGS)" \
		LDFLAGS="$(TARGET_LDFLAGS) -L$(STAGING_DIR)/usr/lib"
endef

define Package/powermgt-daemon/install
	$(INSTALL_DIR) $(1)/bin
	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/bin/powermgt-daemon $(1)/bin/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/config/powermgt_daemon $(1)/etc/init.d/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/config/pwrmgt_daemonstchk $(1)/etc/
endef

$(eval $(call BuildPackage,powermgt-daemon))
