# The SDL 1 wizard stays in the Windows and other-Unix builds.
# The macOS port does not install or register it.
if DARWIN
sdl_wizard_dir =
else
sdl_wizard_dir = sdl
endif

SUBDIRS = arduino \
	avr \
	c_file \
	console \
	d \
	directx \
	dll \
	d_source \
	empty \
	empty_file \
	fltk  \
	gdal \
	fortran \
	glfw \
	glut \
	gtk \
	h_file \
	mcs51 \
	msp430 \
	ogre \
	ogre-next \
	opencv \
	opengl \
	patches \
	plugins \
	ppc \
	qt4 \
	qt4dll \
	qt5 \
	qt6 \
	$(sdl_wizard_dir) \
	raylib \
	sdl3 \
	sfml \
	smartwin \
	staticlib \
	stlport \
	sharedlib \
	sys \
	tricore \
	win32gui \
	wxwidgets

pkgdata_DATA = scriptedwizard.zip
CLEANFILES = $(pkgdata_DATA)

scriptdir = $(pkgdatadir)/templates/wizard

dist_script_DATA = common_functions.script \
		config.script

EXTRA_DIST = manifest.xml

scriptedwizard.zip: $(EXTRA_DIST)
	PWD=`pwd` cd $(srcdir) && zip $(PWD)/scriptedwizard.zip manifest.xml > /dev/null

