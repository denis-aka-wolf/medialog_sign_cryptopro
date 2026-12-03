SUFFIXES=.sym .ver
@makefile_master@

SUBDIRS=Win32 win_ms
lib_LTLIBRARIES=librdrric.la
AM_LIBTOOLFLAGS=--tag=disable-static
BUILT_SOURCES=ric_rc.c ric_rc.h
lang_DATA=librdrric.cat librdrric_cp1251.cat librdrric_utf-8.cat librdrric_iso8859-5.cat librdrric_cp866.cat librdrric_koi8-r.cat
langdir=$(CSP_DEF_LDIR)
rdkdir=@prefix@/src/rdk/ric
rdk_DATA=Makefile.rel $(dist_librdrric_la_SOURCES) win_ms/Version.Win32.rc 
MOSTLYCLEANFILES=$(BUILT_SOURCES) $(lang_DATA) rc_tmp.c cpp.out err.out localize.target afxres.h *.msg

if IOS #
noinst_LTLIBRARIES=librdrric_tmp.la
librdrric_tmp_la_LIBTOOLFLAGS=
noinst_DATA=librdrric_static.o
endif # IOS

AM_CPPFLAGS+= \
	-I@top_srcdir@/reader/include \
	-I@top_srcdir@/CSP/src/include \
	-I@top_srcdir@/shared/include

AM_CFLAGS+=$(NOSTRICT_ALIASING_FLAGS_42) $(ERR_CFLAGS) $(WARN_FLAGS)

nodist_librdrric_la_SOURCES=$(BUILT_SOURCES)
dist_librdrric_la_SOURCES= \
	osc_reg.c oscchp.c oscuform.c \
	ric_clos.c ric_con.c ric_dup.c ric_free.c \
	ric_inst.c ric_int.h ric_limit.c ric_log.c ric_lout.c \
	ric_pch.c ric_prj.c ric_prj.h \
	ric_uni.c ric_unreg.c ric_vpin.c \
	ricuni.c \
	osc2_flen.c osc2_is.c osc2_offs.c osc2ids.c \
	ric_is.c osc_is.c ric_fop.c ric_rd.c ric_open.c \
	ric_reg.c oscids.c ricchp.c ric_wr.c ricuform.c ricsf.c \
	mag_con.c mag_fld.c mag_fop.c \
	mag_is.c mag_is_impl.h mag_lout.c \
	mag_open.c mag_reg.c \
	mag_sf.c mag_uform.c mag_uni.c mag_unig.c
librdrric_la_LDFLAGS=$(AM_LDFLAGS) -version-info @LT_VERSIONINFO@
librdrric_la_LIBADD=@builddir@/../support/librdrsup.la @builddir@/../librdrver.la

librdrric_la_DEPENDENCIES=

if LINUX
librdrric_la_LIBADD+=@PTHREAD_LIBS@
endif # LINUX
if USE_SYMFILES
dist_librdrric_la_SOURCES+= librdrric.sym
librdrric_la_LDFLAGS+= -export-symbols @srcdir@/librdrric.sym
endif # USE_SYMFILES

if USE_VERFILES
if !SOLARIS
if !AIX
if !DARWIN
if !IOS
librdrric_la_LDFLAGS+= -Wl,-version-script -Wl,@builddir@/librdrric.ver
librdrric_la_DEPENDENCIES+=@builddir@/librdrric.ver
endif # !IOS
endif # !DARWIN
endif # !AIX
endif # !SOLARIS
endif # USE_VERFILES

if IOS #
librdrric_tmp_la_SOURCES=
librdrric_tmp_la_LIBADD=$(librdrric_la_OBJECTS)

librdrric_static.o: librdrric_tmp.la librdrric.syms
	@LDR_IOS@ $@ -exported_symbols_list librdrric.syms -all_load .libs/librdrric_tmp.a

librdrric.syms: @srcdir@/librdrric.sym
	@SED@ 's/^/_/' < $< >$@
endif # IOS

$(BUILT_SOURCES) $(lang_DATA): localize.target

localize.target:  @srcdir@/Win32/ric_rc.rc @builddir@/../copyex/derc.sh @builddir@/../copyex/localize.sh
	@builddir@/../copyex/derc.sh @srcdir@/Win32/ric_rc.rc @srcdir@/win_ms/Version.Win32.rc ric_prj.h @srcdir@/Win32 RIC @builddir@/ric_rc
	touch localize.target
