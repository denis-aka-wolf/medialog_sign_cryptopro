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

all: WebClient.exe

clean:
	del *.obj *.pdb *.exe 2>nul

csources: mkd
	@copy Makefile "$(dest)"
	@copy WebClient.c "$(dest)"
	@copy ReadMe.Txt "$(dest)"

mkd:
	-mkdir "$(dest)"

OBJS = \
	WebClient.obj

WebClient.exe: $(OBJS)
	$(link) $(sspildebug) $(sspilflags) -out:$*.exe $** $(sspilibs)
