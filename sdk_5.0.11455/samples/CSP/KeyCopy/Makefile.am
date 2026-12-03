srctestdir=$(prefix)/src/doxygen/CSP/KeyCopy
srctest_DATA=@srcdir@/Makefile.unix @srcdir@/KeyCopy.c
noinst_PROGRAMS=KeyCopy
AM_CPPFLAGS+= \
	-I@top_srcdir@ \
        -I@top_srcdir@/CSP/src/include \
        -I@top_srcdir@/shared/include \
        -I@top_srcdir@/reader/include
AM_CFLAGS+=$(ERR_CFLAGS) $(WARN_FLAGS)

KeyCopy_LDADD= \
	@top_builddir@/CSP/capilite/libcapi10.la \
	@top_builddir@/reader/source/support/librdrsup.la \
        @DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@

EXTRA_DIST=Makefile.unix
