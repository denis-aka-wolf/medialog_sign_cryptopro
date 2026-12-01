/*
 * Copyright(C) 2000 Проект ИОК
 *
 * Этот файл содержит информацию, являющуюся
 * собственностью компании Крипто Про.
 *
 * Любая часть этого файла не может быть скопирована,
 * исправлена, переведена на другие языки,
 * локализована или модифицирована любым способом,
 * откомпилирована, передана по сети с или на
 * любую компьютерную систему без предварительного
 * заключения соглашения с компанией Крипто Про.
 */

#include "fat12prj.h" /*+ Project (READER/FAT12) include.
    Мастер include файл для проекта (READER/FAT12). +*/

/*++++
 * Функция формирования уникального номера.
 ++++*/
DWORD fat12_unique_form(
    unsigned long volume_serial,
    const TCHAR *vname,
    size_t *length,
    TCHAR *unique )
{
    size_t l = 0;
    int i;

    // Длина уника всегда не меньше 8 (номер тома)
    size_t len = 8;
    size_t volume_name_length = 0;
    TCHAR volume_name[11 + 1] = { 0 };

    // Если есть метка тома, то уник будет выглядеть: serial_name
    if (vname) {
	_tcsncpy(volume_name, vname, 11);
	volume_name[11] = 0;
	volume_name_length = _tcslen(volume_name);
	if (volume_name_length) {
	    len += (1 + volume_name_length);
	}
    }
    
    if (unique == NULL || *length == 0) {
	*length = len;
	return ERROR_SUCCESS;
    }
    if (*length < len) {
	*length = len;
	return ERROR_MORE_DATA;
    }

    // Переводим unsigned в TCHAR*
    for (i = 4 * 7; i >= 0; i -= 4) {
	unsigned char j = (unsigned char)((volume_serial >> i) & 0xf);
	const BOOL isLetter = (j > 9);
	unique[l++] = (TCHAR)(isLetter ? 'A' + j - 10 : '0' + j);
    }
    unique[l] = _TEXT('\0'); // не увеличиваем l, т.к. при наличии метки вместо нуля запишем её

    // Добавляем метку, если есть 
    if (volume_name_length > 0) {
	unique[l++] = '_';
	_tcscpy(unique + l, volume_name);
    }
    *length = _tcslen(unique);
    return ERROR_SUCCESS;
}
/* end of file: $Id: f12uform.c 238682 2022-02-17 12:54:38Z sagafyin $ */
