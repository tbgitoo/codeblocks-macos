AM_CPPFLAGS = $(WX_CXXFLAGS) \
		-I$(top_srcdir)/src/include \
		-I$(top_srcdir)/src/sdk/wxscintilla/include

pluginlibdir = $(pkglibdir)/plugins

pluginlib_LTLIBRARIES = libarduino.la

libarduino_la_LDFLAGS = @MODULE_SHARED_LDFLAGS@ -version-info 0:1:0 -no-undefined -avoid-version

libarduino_la_LIBADD = ../../sdk/libcodeblocks.la $(WX_LIBS)

libarduino_la_SOURCES = \
	arduino.cpp \
	AvrFirmwareUploadRunner.cpp \
	ArduinoRunner.cpp \
	arduino_cli_shared.cpp \
	ArduinoMonitorProcess.cpp \
	ArduinoSerialMonitorPane.cpp \
	ArduinoSerialMonitorSession.cpp

noinst_HEADERS = \
	arduino.h \
	AvrFirmwareUploadRunner.h \
	ArduinoRunner.h \
	ArduinoUploadMonitorCoordinator.h \
	arduino_cli_shared.h \
	ArduinoMonitorProcess.h \
	ArduinoSerialMonitorPane.h \
	ArduinoSerialMonitorSession.h

EXTRA_DIST = manifest.xml

pkgdata_DATA = arduino.zip

CLEANFILES = $(pkgdata_DATA)

arduino.zip: $(EXTRA_DIST)
	PWD=`pwd` cd $(srcdir) && zip $(PWD)/arduino.zip manifest.xml > /dev/null

