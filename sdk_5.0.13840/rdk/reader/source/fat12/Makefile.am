SUFFIXES=.sym .ver
@makefile_master@

SUBDIRS=Win32 . win_ms
EXTRA_DIST=f12acall.c f12uget.c f12uform.c fat12prj.c
lib_LTLIBRARIES=librdrfat12.la
sbin_SCRIPTS=mount_flash.sh
AM_LIBTOOLFLAGS=--tag=disable-static
BUILT_SOURCES=fat12_rc.c fat12_rc.h
lang_DATA=librdrfat12.cat librdrfat12_cp1251.cat librdrfat12_utf-8.cat librdrfat12_iso8859-5.cat librdrfat12_cp866.cat librdrfat12_koi8-r.cat
langdir=$(CSP_DEF_LDIR)
rdkdir=@prefix@/src/rdk/fat12
rdk_DATA=Makefile.rel $(dist_librdrfat12_la_SOURCES) fat12prj.c win_ms/Version.Win32.rc 
MOSTLYCLEANFILES=$(BUILT_SOURCES) $(lang_DATA) rc_tmp.c cpp.out err.out localize.target afxres.h *.msg

if IOS # было if STATIC
noinst_LTLIBRARIES=librdrfat12_tmp.la
librdrfat12_tmp_la_LIBTOOLFLAGS=
noinst_DATA=librdrfat12_static.o
endif

AM_CPPFLAGS+= \
	-I@top_srcdir@/reader/include \
	-I@top_srcdir@/shared/include \
	-I@top_srcdir@/CSP/src/include

AM_CFLAGS+=$(NOSTRICT_ALIASING_FLAGS_42) $(ERR_CFLAGS) $(WARN_FLAGS)

if IOS
AM_CFLAGS+=-Wno-deprecated-declarations
endif

if !IOS
if !ANDROID
AM_CFLAGS+= $(FVISIBILITY_HIDDEN)
endif
endif

nodist_librdrfat12_la_SOURCES=$(BUILT_SOURCES)
dist_librdrfat12_la_SOURCES= \
	fat12prj.h fat12int.h fat12inf.h hdimginf.h flash_group.h os_specific.h fat12_script_wrapper.h f12def.h dirinf.h \
	f12tvol.c f12istat.c f12dsnxt.c f12iname.c f12inick.c \
	f12iflag.c f12dcon.c hdis.c f12lout.c f12acall.c fat12_script_wrapper.c\
	f12kcls.c f12rreg.c f12kopen.c f12kunl.c hdiflag.c f12kchs.c f12cfree.c f12dcl.c \
	hdids.c f12kread.c hdreg.c f12iinst.c f12kwri.c f12cdup.c  f12klen.c f12con.c f12dsop.c \
	f12dscl.c f12dcnxt.c hdidef.c f12dcop.c f12dclr.c f12lock.c f12dccl.c f12dopen.c \
	fat12.c ehdids.c ehdiflag.c ehdis.c f12grpc.c f12grpn.c f12grpo.c f12def.c flash_group.c unix_specific.c dirall.c
librdrfat12_la_LDFLAGS=$(AM_LDFLAGS) -version-info @LT_VERSIONINFO@
librdrfat12_la_LIBADD=@FLOPPY_LIBS@
librdrfat12_la_DEPENDENCIES=
if !STATIC
librdrfat12_la_LIBADD+=@builddir@/../support/librdrsup.la @builddir@/../librdrver.la
endif

if LINUX
librdrfat12_la_LIBADD+=@PTHREAD_LIBS@
endif # LINUX
if USE_SYMFILES
dist_librdrfat12_la_SOURCES+= librdrfat12.sym
librdrfat12_la_LDFLAGS+= -export-symbols @srcdir@/librdrfat12.sym
endif # USE_SYMFILES

if USE_VERFILES
if !SOLARIS
if !AIX
if !DARWIN
if !IOS
librdrfat12_la_LDFLAGS+= -Wl,-version-script -Wl,@builddir@/librdrfat12.ver
librdrfat12_la_DEPENDENCIES+=@builddir@/librdrfat12.ver
endif # !IOS
endif # !DARWIN
endif # !AIX
endif # !SOLARIS
endif # USE_VERFILES

if IOS # было if STATIC
librdrfat12_tmp_la_SOURCES=
librdrfat12_tmp_la_LIBADD=$(librdrfat12_la_OBJECTS)

librdrfat12_static.o: librdrfat12_tmp.la librdrfat12.syms
	@LDR_IOS@ $@ -exported_symbols_list librdrfat12.syms -all_load .libs/librdrfat12_tmp.a

librdrfat12.syms: @srcdir@/librdrfat12.sym	
	@SED@ 's/^/_/' < $< >$@
endif	


$(BUILT_SOURCES) $(lang_DATA): localize.target

localize.target:  @srcdir@/Win32/fat12_rc.rc @builddir@/../copyex/derc.sh @builddir@/../copyex/localize.sh
	@builddir@/../copyex/derc.sh @srcdir@/Win32/fat12_rc.rc @srcdir@/win_ms/Version.Win32.rc fat12prj.h @srcdir@/Win32 FAT12 @builddir@/fat12_rc
	touch localize.target
