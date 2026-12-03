#
# Copyright(C) 2000-2010 Проект ИОК
#
# Этот файл содержит информацию, являющуюся
# собственностью компании Крипто Про.
#
# Любая часть этого файла не может быть скопирована,
# исправлена, переведена на другие языки,
# локализована или модифицирована любым способом,
# откомпилирована, передана по сети с или на
# любую компьютерную систему без предварительного
# заключения соглашения с компанией Крипто Про.
#
# Программный код, содержащийся в этом файле, предназначен
# исключительно для целей обучения и не может быть использован
# для защиты информации.
#
# Компания Крипто-Про не несет никакой
# ответственности за функционирование этого кода.
#

!include "..\..\samples.mak"
!include "..\csp.mak"

all: FindContainerByCertificate.exe

clean:
	del *.obj *.pdb *.exe 2> nul

csources: mkd
	@copy Makefile "$(dest)"
	@copy Makefile.unix "$(dest)"
	@copy FindContainerByCertificate.c "$(dest)"

mkd:
	-mkdir "$(dest)"

OBJS = \
	FindContainerByCertificate.obj

FindContainerByCertificate.exe: $(OBJS)
	$(link) $(cspldebug) $(csplflags) -out:$*.exe $** $(csplibs)
