## vim:set sw=4 ts=8 fileencoding=cp1251::Кодировка:WINDOWS-1251[АБЁЪЯабёъя]
##
## Copyright(C) 2014 Проект ИОК
##
## Этот файл содержит информацию, являющуюся
## собственностью компании Крипто Про.
##
## Любая часть этого файла не может быть скопирована,
## исправлена, переведена на другие языки,
## локализована или модифицирована любым способом,
## откомпилирована, передана по сети с или на
## любую компьютерную систему без предварительного
## заключения соглашения с компанией Крипто Про.
##
## Программный код, содержащийся в этом файле, предназначен
## исключительно для целей обучения и не может быть использован
## для защиты информации.
##
## Компания Крипто-Про не несет никакой
## ответственности за функционирование этого кода.
##
## $Id: Makefile.am 89936 2013-06-07 17:29:23Z lse $
##

srctestdir=$(prefix)/src/doxygen/SSPI/WebClientKrn
srctest_DATA= \
	Makefile.linux @srcdir@/WebClientKrn.c @srcdir@/WCKernelPart.c \
	@srcdir@/WCKernelPart.h @srcdir@/drtktls_io.h @srcdir@/WCUserIoctl.c \
	@srcdir@/ReadMe.Txt Makefile.rel @srcdir@/drtktls_linuxk.c \
	@srcdir@/WCMemSTDC.h @srcdir@/WCMemSTDC.c

noinst_PROGRAMS=WebClientKrn WebClientKrnEmul
noinst_LIBRARIES=libwclkrn_emul.a
WebClientKrn_CPPFLAGS= \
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
WebClientKrn_CPPFLAGS+=-DSIZEOF_VOID_P=4
else
WebClientKrn_CPPFLAGS+=-DSIZEOF_VOID_P=8
endif
WebClientKrn_CFLAGS=$(AM_CFLAGS)
if ARM
WebClientKrn_CFLAGS+=-U_XOPEN_SOURCE
endif
WebClientKrnEmul_CPPFLAGS=$(WebClientKrn_CPPFLAGS) -DKRN_EMUL

WebClientKrnEmul_SOURCES=WebClientKrn.c WCMemSTDC.c WCMemSTDC.h
WebClientKrn_SOURCES=WebClientKrn.c WCUserIoctl.c WCMemSTDC.c WCMemSTDC.h
WebClientKrnEmul_LDADD= \
	@abs_top_builddir@/CSP/capilite/libcapi20.la \
	@abs_top_builddir@/CSP/capilite/libcapi10.la \
	@abs_top_builddir@/CSP/SSP/libssp.la \
	@abs_top_builddir@/reader/source/support/librdrsup.la \
	libwclkrn_emul.a \
	@abs_top_builddir@/CSP/src/RuNetCSP/libcpcdrv_emul.a 
if SEPCPC
WebClientKrnEmul_LDADD+=@abs_top_builddir@/CSP/SSP/libsspdrv_user.a 
else
WebClientKrnEmul_LDADD+=@abs_top_builddir@/CSP/SSP/libsspdrv.a 
endif
WebClientKrnEmul_LDADD+= @DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@ @RT_LIBS@

	@abs_top_builddir@/CSP/SSP/libsspdrv.a \
	@DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@ @RT_LIBS@
WebClientKrn_LDADD= \
	@abs_top_builddir@/CSP/capilite/libcapi20.la \
	@abs_top_builddir@/CSP/capilite/libcapi10.la \
	@abs_top_builddir@/CSP/SSP/libssp.la \
	@abs_top_builddir@/reader/source/support/librdrsup.la \
	@abs_top_builddir@/CSP/src/RuNetCSP/libcpcdrv_emul.a \
	@DL_LIBS@ @BIN_LIBS@ @NET_LIBS@ @PTHREAD_LIBS@ @COMPAT_LIBS@ @RT_LIBS@

libwclkrn_emul_a_SOURCES=WCKernelPart.c WCKernelPart.h
libwclkrn_emul_a_CPPFLAGS= \
	$(AM_CPPFLAGS)\
	-DCSP_LITE -DKSP_LITE -DKRN_EMUL \
	-I@abs_top_srcdir@ \
	-I@abs_top_srcdir@/reader/include \
	-I@abs_top_srcdir@/CSP/src/include \
	-I@abs_top_srcdir@/CSP/SSP \
	-I@abs_top_srcdir@/shared/include \
	-I@abs_top_srcdir@/ipsec/include \
	-I@abs_top_srcdir@/asn1/asn1c-v550/rtsrc \
	-I@abs_top_srcdir@/shared/rdtsc

EXTRA_DIST= \
	Makefile.linux ReadMe.Txt Makefile.rel \
	drtktls_linuxk.c drtktls_io.h

if LINUX
if !GCC_323
if BUILD_DRIVER
CFLAGS_MODULE= \
	@AM_CPPFLAGS@ @CPPFLAGS@ @DEFS@ -DCSP_LITE -DCSP_DRIVER -DKSP_LITE \
	-I@abs_top_srcdir@ \
	-I@abs_top_srcdir@/CSP/src/include \
	-I@abs_top_builddir@ \
	-I@abs_top_srcdir@/reader/include \
	-I@abs_top_srcdir@/reader/include/reader \
	-I@abs_top_srcdir@/shared/include \
	-I@abs_top_srcdir@/CSP/src/RuNetCSP \
	-I@abs_top_srcdir@/shared/rdtsc \
	-I@abs_top_srcdir@/ipsec/include \
	-I@abs_top_srcdir@/CSP/SSP
noinst_DATA=drtktls.ko 

drtktls.ko: Makefile_build.linux @srcdir@/drtktls_linuxk.c @srcdir@/WCKernelPart.c @srcdir@/WCKernelPart.h
	test -d .tmp || { \
	    mkdir .tmp; \
	    ln -s @abs_builddir@/Makefile_build.linux .tmp/Makefile; \
	    ln -s @abs_srcdir@/drtktls_io.h .tmp/; \
	    ln -s @abs_srcdir@/WCKernelPart.h .tmp/; \
	    ln -s @abs_srcdir@/WCKernelPart.c .tmp/; \
	    ln -s @abs_srcdir@/drtktls_linuxk.c .tmp/; \
	}
	cd .tmp && { \
	    $(MAKE) -C @CSP_LINUX_KERNEL_DIR@ \
		M=@abs_builddir@/.tmp \
		@ADD_KERNEL_VARS@ \
		CFLAGS_MODULE="$(CFLAGS_MODULE) -DMODULE" \
		modules; \
	    cp drtktls.ko ..; \
	}
clean-local:
	rm -rf .tmp *.ko *.o *.err
endif # BUILD_DRIVER
endif # !GCC_323
endif # LINUX
