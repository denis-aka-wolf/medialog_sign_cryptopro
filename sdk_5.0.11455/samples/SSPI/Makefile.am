SUBDIRS= . WebServer WebClient 
if LINUX
if !GCC_LTO
if !ARM
SUBDIRS+=WebClientKrn WebServerKrn
endif # !ARM
endif # !GCC_LTO
endif # LINUX
srctestdir=$(prefix)/src/doxygen/SSPI
srctest_DATA=@srcdir@/Makefile.unix @srcdir@/ReadMe.Txt
EXTRA_DIST=Makefile.unix ReadMe.Txt
