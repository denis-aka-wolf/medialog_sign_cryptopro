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
!include "..\csp.mak"

all: SILENT.exe

clean:
	del *.obj *.pdb *.exe 2> nul

csources: mkd
	@copy Makefile "$(dest)"
	@copy Makefile.unix "$(dest)"
	@copy SILENT.c "$(dest)"

mkd:
	-mkdir "$(dest)"

OBJS = \
	SILENT.obj

SILENT.exe: $(OBJS)
	$(link) $(ldebug) $(conlflags) -out:$*.exe $** $(conlibsdll) advapi32.lib
