@makefile_master@

SUBDIRS=Win32 win_ms
lib_LTLIBRARIES=librdrhvisdef.la
AM_LIBTOOLFLAGS=--tag=disable-static
BUILT_SOURCES=hvisdef_rc.c hvisdef_rc.h
lang_DATA=librdrhvisdef.cat librdrhvisdef_cp1251.cat librdrhvisdef_utf-8.cat librdrhvisdef_iso8859-5.cat librdrhvisdef_cp866.cat librdrhvisdef_koi8-r.cat
langdir=$(CSP_DEF_LDIR)
rdkdir=@prefix@/src/rdk/hvisdef
rdk_DATA=Makefile.rel $(dist_librdrhvisdef_la_SOURCES) win_ms/Version.Win32.rc 
MOSTLYCLEANFILES=$(BUILT_SOURCES) $(lang_DATA) rc_tmp.c cpp.out err.out localize.target afxres.h *.msg

AM_CPPFLAGS+= \
	-I@top_srcdir@ \
	-I@top_srcdir@/reader/include \
	-I@top_srcdir@/reader/include/reader \
	-I@top_srcdir@/CSP/src/include \
	-I@top_srcdir@/shared/include

if !SOLARIS
AM_CPPFLAGS+=-D_GNU_SOURCE
endif

AM_CFLAGS+=$(ERR_CFLAGS) $(NOSTRICT_ALIASING_FLAGS_3x) $(NOSTRICT_ALIASING_FLAGS_41) $(NOSTRICT_ALIASING_FLAGS_42) $(WARN_FLAGS)

nodist_librdrhvisdef_la_SOURCES=$(BUILT_SOURCES)
dist_librdrhvisdef_la_SOURCES=hvisdef_prj.h hvisdef_exp.c @srcdir@/unix_gui/hvisdef.c hvisdef.h ssl3.h
librdrhvisdef_la_LDFLAGS=$(AM_LDFLAGS) -version-info @LT_VERSIONINFO@
librdrhvisdef_la_LIBADD= \
	@builddir@/../librdrver.la \
	@builddir@/../support/librdrsup.la\
	@top_builddir@/CSP/capilite/libcapi20.la \
	@top_builddir@/CSP/src/cpui/Win32.not/libcpui.la

if USE_SYMFILES
dist_librdrhvisdef_la_SOURCES+= librdrhvisdef.sym
librdrhvisdef_la_LDFLAGS+= -export-symbols @srcdir@/librdrhvisdef.sym
endif # USE_SYMFILES

$(BUILT_SOURCES) $(lang_DATA): localize.target

localize.target:  @srcdir@/Win32/hvisdef_rc.rc @builddir@/../copyex/derc.sh @builddir@/../copyex/localize.sh
	@builddir@/../copyex/derc.sh @srcdir@/Win32/hvisdef_rc.rc @srcdir@/win_ms/Version.Win32.rc hvisdef_prj.h @srcdir@/Win32 HVDEF @builddir@/hvisdef_rc
	touch localize.target
