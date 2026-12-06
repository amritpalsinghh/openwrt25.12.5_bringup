include $(TOPDIR)/rules.mk

PKG_NAME:=ossdntest-dummy
PKG_VERSION:=1.0.0
PKG_RELEASE:=1

PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/package.mk
include $(TOPDIR)/mypackages/gcc14-legacy.mk

define Package/ossdntest-dummy
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=ossdn-test_dummy - hello-only clone of ossdn-test layout
endef

define Package/ossdntest-dummy/description
  Dummy CLI with the same package layout as ossdntest. Prints
  "hello ossdn-test test" and links no XMF interface libraries.
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) ./files/. $(PKG_BUILD_DIR)/
endef

define Build/Configure
endef

define Build/Compile
	$(MAKE) -C $(PKG_BUILD_DIR) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -I$(STAGING_DIR)/usr/include -I$(PKG_BUILD_DIR)/inc $(GCC14_LEGACY_CFLAGS)" \
		LDFLAGS="$(TARGET_LDFLAGS) -L$(STAGING_DIR)/usr/lib"
endef

define Package/ossdntest-dummy/install
	$(INSTALL_DIR) $(1)/bin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/bin/ossdn-test-dummy $(1)/bin/
endef

$(eval $(call BuildPackage,ossdntest-dummy))
