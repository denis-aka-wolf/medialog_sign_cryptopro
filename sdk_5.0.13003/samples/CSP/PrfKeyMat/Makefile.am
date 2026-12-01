srctestdir=$(prefix)/src/doxygen/CSP/PrfKeyMat
srctest_DATA=@srcdir@/Makefile.unix @srcdir@/PrfKeyMat.c
noinst_PROGRAMS=PrfKeyMat
AM_CPPFLAGS+= \
	-I@top_srcdir@ \
        -I@top_srcdir@/CSP/src/include \
        -I@top_srcdir@/shared/include \
        -I@top_srcdir@/reader/include
AM_CFLAGS+=$(ERR_CFLAGS) $(WARN_FLAGS)

PrfKeyMat_SOURCES=PrfKeyMat.c
PrfKeyMat_LDADD= \
	@top_builddir@/CSP/capilite/libcapi20.la \
	@top_builddir@/CSP/capilite/libcapi10.la \
	@top_builddir@/CSP/capilite/liburlretrieve.la \
	@top_builddir@/CSP/capilite/libcpext.la \
	@top_builddir@/reader/source/support/librdrsup.la \
        @DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@

EXTRA_DIST=Makefile.unix
