pkgdatadir = $(datadir)/@PACKAGE@/templates/wizard/plugins

dist_pkgdata_DATA = logo.png \
		wizard.png \
		wizard.xrc \
		wizard.script \
		README.macos.md

templatesdir = $(pkgdatadir)/templates

dist_templates_DATA = $(srcdir)/templates/*.cpp \
		 $(srcdir)/templates/*.h \
		 $(srcdir)/templates/*.xml

macosdir = $(pkgdatadir)/macos

dist_macos_DATA = macos/verify-plugin-host-sdk.sh

windir = $(pkgdatadir)/win

dist_win_DATA = win/verify-plugin-host-sdk.bat

EXTRA_DIST = generate-plugin-sdk-tree.sh \
		generate-plugin-sdk-tree.bat \
		generate-plugin-sdk-metadata.bat \
		win/verify-plugin-host-sdk.bat \
		win/maintainer/w1-plugin-sdk-offtree-verify.bat \
		win/maintainer/w2-plugin-sdk-runtime-verify.bat \
		win/maintainer/w3-plugin-wizard-contract-verify.bat \
		win/maintainer/w2/W2ToolTest.cpp \
		win/maintainer/w2/W2ToolTest.h \
		win/maintainer/w2/manifest.xml \
		win/maintainer/w2/W2ToolTest.zip \
		win/maintainer/w2/w2-e2-startup.script \
		win/maintainer/w2/build_w2_tooltest_zip.py \
		win/maintainer/w2/regenerate-w2-tooltest-zip.bat

PLUGIN_SDK_GENERATOR = $(abs_srcdir)/generate-plugin-sdk-tree.sh
PLUGIN_SDK_BUILDDIR = $(abs_builddir)/sdk
CB_SDK_INCLUDEDIR = $(includedir)/codeblocks

# Built during 'make' / 'make install'; installed to templates/wizard/plugins/sdk/
plugin_sdk_stamp = $(PLUGIN_SDK_BUILDDIR)/.stamp

$(plugin_sdk_stamp): $(PLUGIN_SDK_GENERATOR) \
		$(wildcard $(top_srcdir)/src/include/*.h) \
		$(wildcard $(top_srcdir)/src/include/autorevision.h)
	@rm -rf "$(PLUGIN_SDK_BUILDDIR)"
	@$(MKDIR_P) "$(PLUGIN_SDK_BUILDDIR)"
	$(PLUGIN_SDK_GENERATOR) \
		--output "$(PLUGIN_SDK_BUILDDIR)" \
		--cb-include-dir "$(CB_SDK_INCLUDEDIR)" \
		--wx-config "$(WX_CONFIG_PATH)" \
		--cb-version "$(VERSION)" \
		--top-srcdir "$(abs_top_srcdir)"
	@touch "$(plugin_sdk_stamp)"

all-local: $(plugin_sdk_stamp)

install-data-local: $(plugin_sdk_stamp)
	$(MKDIR_P) "$(DESTDIR)$(pkgdatadir)/sdk"
	rsync -a --delete "$(PLUGIN_SDK_BUILDDIR)/" "$(DESTDIR)$(pkgdatadir)/sdk/"

clean-local:
	-rm -rf "$(PLUGIN_SDK_BUILDDIR)"

CLEANFILES = $(plugin_sdk_stamp)