SUBDIRS=win_ms win32

AM_LIBTOOLFLAGS=--tag=disable-static
noinst_LTLIBRARIES=librdrrdr.la

if IOS
noinst_LTLIBRARIES+=librdrrdr_tmp.la
noinst_DATA=librdrrdr_static.o
endif # IOS

rdkdir=@prefix@/src/rdk/rdr
rdk_DATA=$(librdrrdr_la_SOURCES) Makefile.rel

AM_CPPFLAGS+= \
	-I@top_srcdir@ \
	-I@top_srcdir@/reader/include \
	-I@top_srcdir@/reader/include/reader \
	-I@top_srcdir@/reader/ \
	-I@top_srcdir@/shared/include \
	-I@top_srcdir@/CSP/src/include \
	-I@top_srcdir@/reader/source/support/win32 \
	-D_GNU_SOURCE 
# for gcc-3
AM_CFLAGS+=$(ERR_CFLAGS) $(WARN_FLAGS) \
	$(NOSTRICT_ALIASING_FLAGS_42) \
	$(NOSTRICT_ALIASING_FLAGS_3x)

librdrrdr_la_SOURCES= \
	rauth.c rchl.c rcrypto.c rctx.c \
	rfile.c rfkc.c rfolder.c rfprm.c rglob.c \
	rdr_prj.h ../support/win32/sup_rc.h

if IOS
librdrrdr_tmp_la_SOURCES=
librdrrdr_tmp_la_LIBADD=$(librdrrdr_la_OBJECTS)
librdrrdr_static.o: librdrrdr_tmp.la
	$(LD) -r -arch @ARCH@ -o $@ -unexported_symbol _db_ctx -unexported_symbol *DbTraceInitializer* -all_load .libs/librdrrdr_tmp.a
endif # IOS

EXTRA_DIST=rdr_prj.c