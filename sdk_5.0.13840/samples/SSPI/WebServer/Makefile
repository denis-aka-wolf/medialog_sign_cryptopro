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

!include "..\..\samples.mak"
!include "..\sspi.mak"

all: WebServer.exe

clean:
	del *.obj *.pdb *.exe 2>nul

csources: mkd
	@copy Makefile "$(dest)"
	@copy WebServer.c "$(dest)"
	@copy Default.Htm "$(dest)"
	@copy ReadMe.Txt "$(dest)"

mkd:
	-mkdir "$(dest)"

OBJS = \
	WebServer.obj

WebServer.exe: $(OBJS)
	$(link) $(sspildebug) $(sspilflags) -out:$*.exe $** $(sspilibs)
