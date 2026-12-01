srctestdir=$(prefix)/src/doxygen/SSPI/WebServerKrn
srctest_DATA=Makefile.linux @srcdir@/WebServerKrn.c @srcdir@/WSKernelPart.c @srcdir@/WSKernelPart.h @srcdir@/drtktls_srv_io.h @srcdir@/WSUserIoctl.c @srcdir@/ReadMe.Txt Makefile.rel @srcdir@/drtktls_srv_linuxk.c @srcdir@/WSMemSTDC.h @srcdir@/WSMemSTDC.c
noinst_PROGRAMS=WebServerKrn WebServerKrnEmul
noinst_LIBRARIES=libwclkrn_emul.a
WebServerKrn_CPPFLAGS= \
	$(AM_CPPFLAGS)\
	-I@abs_top_srcdir@ \
	-I@abs_top_srcdir@/reader/include \
	-I@abs_top_srcdir@/CSP/src/include \
	-I@abs_top_srcdir@/CSP/SSP \
	-I@abs_top_srcdir@/shared/include \
	-I@abs_top_srcdir@/ipsec/include \
	-I@abs_top_srcdir@/asn1/asn1c-v550/rtsrc \
	-I@abs_top_srcdir@/CSP/src/RuNetCSP \
	-I@abs_top_srcdir@/CSP/src/RuNetAsn \
	-I@abs_top_srcdir@/asn1/asn1c-v550/rtbersrc/ \
	-I@abs_top_builddir@/CSP/SSP \
	-I@abs_top_srcdir@/CSP/capilite \
	-I@abs_top_srcdir@/CSP/interfaces \
	-I@abs_top_srcdir@/shared/rdtsc
if CSP_32
WebServerKrn_CPPFLAGS+=-DSIZEOF_VOID_P=4
else
WebServerKrn_CPPFLAGS+=-DSIZEOF_VOID_P=8
endif
WebServerKrn_CFLAGS=$(AM_CFLAGS)
if ARM
WebServerKrn_CFLAGS+=-U_XOPEN_SOURCE
endif
WebServerKrnEmul_CPPFLAGS=$(WebServerKrn_CPPFLAGS) -DKRN_EMUL


WebServerKrnEmul_SOURCES=WebServerKrn.c WSMemSTDC.c WSMemSTDC.h
WebServerKrn_SOURCES=WebServerKrn.c WSUserIoctl.c WSMemSTDC.c WSMemSTDC.h
WebServerKrnEmul_LDADD= \
	@abs_top_builddir@/CSP/capilite/libcapi20.la \
	@abs_top_builddir@/CSP/capilite/libcapi10.la\
	@abs_top_builddir@/CSP/capilite/liburlretrieve.la \
	@abs_top_builddir@/CSP/capilite/libcpext.la \
	@abs_top_builddir@/CSP/SSP/libssp.la \
	@abs_top_builddir@/reader/source/support/librdrsup.la \
	libwclkrn_emul.a \
	@abs_top_builddir@/CSP/src/RuNetCSP/libcpcdrv_emul.a 
if SEPCPC
WebServerKrnEmul_LDADD+=\
	    @abs_top_builddir@/CSP/SSP/libsspdrv_user.a 
else
WebServerKrnEmul_LDADD+= \
		@abs_top_builddir@/CSP/SSP/libsspdrv.a 
endif
WebServerKrnEmul_LDADD+= \
	@DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@ @RT_LIBS@

WebServerKrn_LDADD= \
	@abs_top_builddir@/CSP/capilite/libcapi20.la \
	@abs_top_builddir@/CSP/capilite/libcapi10.la \
	@abs_top_builddir@/CSP/capilite/liburlretrieve.la \
	@abs_top_builddir@/CSP/capilite/libcpext.la \
	@abs_top_builddir@/CSP/SSP/libssp.la \
	@abs_top_builddir@/reader/source/support/librdrsup.la \
	@abs_top_builddir@/CSP/src/RuNetCSP/libcpcdrv_emul.a \
	@DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@ @RT_LIBS@

libwclkrn_emul_a_SOURCES=WSKernelPart.c WSKernelPart.h
libwclkrn_emul_a_CPPFLAGS= \
	$(AM_CPPFLAGS)\
	-DCSP_LITE -DKSP_LITE -DKRN_EMUL \
	-I@abs_top_srcdir@ -I@abs_top_srcdir@/reader/include \
	-I@abs_top_srcdir@/CSP/src/include \
	-I@abs_top_srcdir@/CSP/SSP \
	-I@abs_top_srcdir@/shared/include \
	-I@abs_top_srcdir@/ipsec/include \
	-I@abs_top_srcdir@/asn1/asn1c-v550/rtsrc \
	-I@abs_top_srcdir@/shared/rdtsc

EXTRA_DIST=Makefile.linux ReadMe.Txt Makefile.rel drtktls_srv_linuxk.c \
	drtktls_srv_io.h

if LINUX
if BUILD_DRIVER
CFLAGS_MODULE=@AM_CPPFLAGS@ @CPPFLAGS@ @DEFS@ -DCSP_LITE -DCSP_DRIVER -DKSP_LITE -I@abs_top_srcdir@ -I@abs_top_srcdir@/CSP/src/include -I@abs_top_builddir@ -I@abs_top_srcdir@/reader/include -I@abs_top_srcdir@/reader/include/reader -I@abs_top_srcdir@/shared/include -I@abs_top_srcdir@/CSP/src/RuNetCSP -I@abs_top_srcdir@/shared/rdtsc -I@abs_top_srcdir@/ipsec/include -I@abs_top_srcdir@/CSP/SSP
noinst_DATA=drtktls_srv.ko 

drtktls_srv.ko: Makefile_build.linux @srcdir@/drtktls_srv_linuxk.c @srcdir@/WSKernelPart.c @srcdir@/WSKernelPart.h
	test -d .tmp || { \
	    mkdir .tmp; \
	    ln -s @abs_builddir@/Makefile_build.linux .tmp/Makefile; \
	    ln -s @abs_srcdir@/drtktls_srv_io.h .tmp/; \
	    ln -s @abs_srcdir@/WSKernelPart.h .tmp/; \
	    ln -s @abs_srcdir@/WSKernelPart.c .tmp/; \
	    ln -s @abs_srcdir@/drtktls_srv_linuxk.c .tmp/; \
	}
	cd .tmp && { \
	    $(MAKE) -C @CSP_LINUX_KERNEL_DIR@ \
	    	@ADD_KERNEL_VARS@ \
		M=@abs_builddir@/.tmp \
		CFLAGS_MODULE="$(CFLAGS_MODULE) -DMODULE" \
		modules; \
	    cp drtktls_srv.ko ..; \
	}
clean-local:
	rm -rf .tmp *.ko *.o *.err
endif # BUILD_DRIVER
endif # LINUX
