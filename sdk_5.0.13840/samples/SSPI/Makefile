#
# Copyright(C) 2000-2010 Проект ИОК
#
# Этот файл содержит информацию, являющуюся
# собственностью компании КриптоПро.
#
# Программный код, содержащийся в этом файле, предназначен
# исключительно для целей обучения и не может быть использован
# для защиты информации.
#
# Компания КриптоПро не несет никакой
# ответственности за функционирование этого кода.
#

DIRS = \
    WebClient\~ \
    WebServer\~ \
       	
SDKPROJ =SSPI

!include "..\dirprop.mak"

all: $(DIRS)

clean:
    @$(MAKE) -nologo /$(MAKEFLAGS) clean=1

csources: mkd $(DIRS)
    @copy makefile "$(dest)"
    @copy sspi.mak "$(dest)"
    @copy ReadMe.Txt "$(dest)"

mkd:
    -mkdir "$(dest)"

$(DIRS):
!include "..\dir.mak"
