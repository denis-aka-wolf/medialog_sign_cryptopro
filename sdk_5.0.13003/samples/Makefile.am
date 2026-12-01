SUBDIRS=. CSP SSPI
sdkrootdir=$(prefix)/src
sdkroot_DATA=@srcdir@/readme.unix

srctestdir=$(prefix)/src/doxygen
srctest_DATA=examples.unix.mk
if DARWIN
srctest_DATA+=examples.macos.mk examples.ios.mk setenv_ios.sh
endif #DARWIN
srctest_SCRIPTS=setenv.sh
EXTRA_DIST=examples.unix.mk setenv.sh.in setenv_ios.sh.in readme.unix

