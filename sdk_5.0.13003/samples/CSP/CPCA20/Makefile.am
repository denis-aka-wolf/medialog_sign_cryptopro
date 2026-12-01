srctestdir=$(prefix)/src/doxygen/CSP/CPCA20
srctest_DATA=@srcdir@/Makefile.unix @srcdir@/CPCA20.cpp
noinst_PROGRAMS=CPCA20
AM_CPPFLAGS+= \
	-I@top_srcdir@ \
        -I@top_srcdir@/CSP/src/include \
        -I@top_srcdir@/shared/include \
	-I@top_srcdir@/reader/include
AM_CXXFLAGS+=$(ERR_CXXFLAGS) $(WARN_FLAGS) $(FALLBACK_CXX_STD)

CPCA20_SOURCES=CPCA20.cpp
CPCA20_LDADD= \
	@top_builddir@/CSP/capilite/libcapi20.la \
	@top_builddir@/CSP/capilite/libcapi10.la \
	@top_builddir@/CSP/capilite/libenroll.la \
	@top_builddir@/CSP/capilite/liburlretrieve.la \
	@top_builddir@/CSP/capilite/libcpext.la \
	@top_builddir@/reader/source/support/librdrsup.la \
        @DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@

EXTRA_DIST=Makefile.unix
