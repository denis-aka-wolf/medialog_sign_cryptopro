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

/*!
 * \file $RCSfile$
 * \version $Revision: 233756 $
 * \date $Date:: 2021-10-15 11:37:30 +0300#$
 * \author $Author: fomichev $
 * \brief Функция получения пути к ключам по умолчанию.
 */

#include "fkc_emul.h"
#include "file_system_opers.h"

static const TCHAR LOCAL_PATH[] = _TEXT( "\\protected_local" );
static const TCHAR GLOBAL_PATH[] = _TEXT( "\\protected_global" );

#define FKCIMGADD (_TEXT("/CPFKC"))
#define FKCIMGDLM (_TEXT("/"))


#define DIR_NOTEXIST 0
#define DIR_EXIST 1
#define DIR_INVALID 2

#ifdef UNIX
static int fkchdimg_is_dir_exist(const TCHAR *path) {
    struct stat buf;
    DWORD code;

    code = support_thread_actualize_uids();
    if (code)
	return code;

    if (stat(path, &buf)) {
	int err = errno;
	support_thread_deactualize_uids();
	return (err == ENOENT) ? DIR_NOTEXIST : DIR_INVALID;
    }
    support_thread_deactualize_uids();
    if (!S_ISDIR(buf.st_mode)) {
	return DIR_INVALID;
    }
    else return DIR_EXIST;
}
#elif defined _WIN32
static int fkchdimg_is_dir_exist(const TCHAR *path) {
    DWORD attrib;
    attrib = GetFileAttributes(path);
    if (attrib == INVALID_FILE_ATTRIBUTES) {
	if (ERROR_FILE_NOT_FOUND == GetLastError())
	    return DIR_NOTEXIST;
	return DIR_INVALID;
    }
    if (!(attrib & FILE_ATTRIBUTE_DIRECTORY))
	return DIR_INVALID;
    if (attrib & (FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_SYSTEM
	| FILE_ATTRIBUTE_HIDDEN))
	return DIR_INVALID;
    else return DIR_EXIST;
}
#else
#error fkchdimg_is_dir_exist not implemented.
#endif /* _WIN32, UNIX */

DWORD fkchdimg_os_error(void)
/*+
* Возвращает: переведенный из Windows код ошибки.
+*/
{
#if defined _WIN32
    DWORD w = GetLastError();
    DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_os_error: 0x%x "), w));
    SetLastError(0);
    switch (w) {
	/*+ 0 -> ERROR_SUCCESS +*/
	case 0:
	    return ERROR_SUCCESS;
	    /*+ ERROR_FILE_NOT_FOUND -> (DWORD)ERROR_FILE_NOT_FOUND +*/
	case ERROR_PATH_NOT_FOUND:
	case ERROR_FILE_NOT_FOUND:
	    return (DWORD)ERROR_FILE_NOT_FOUND;
	    /*+ ERROR_WRONG_DISK -> (DWORD)SCARD_W_REMOVED_CARD +*/
	case ERROR_WRONG_DISK:
	    return (DWORD)SCARD_W_REMOVED_CARD;
	    /*+ ERROR_NOT_ENOUGH_MEMORY -> (DWORD)NTE_NO_MEMORY +*/
	case ERROR_NOT_ENOUGH_MEMORY:
	    return (DWORD)NTE_NO_MEMORY;
	    /*+ ERROR_WRITE_PROTECT -> (DWORD)ERROR_WRITE_PROTECT +*/
	case ERROR_WRITE_PROTECT:
	    return (DWORD)ERROR_WRITE_PROTECT;
	    /*+ ERROR_REQUEST_ABORTED, ERROR_NOT_READY -> (DWORD)SCARD_W_REMOVED_CARD +*/
	case ERROR_REQUEST_ABORTED:
	    return (DWORD)SCARD_W_CANCELLED_BY_USER;
	case ERROR_INVALID_HANDLE:
	case ERROR_NOT_READY:
	    return (DWORD)SCARD_W_REMOVED_CARD;
	    /*+ ERROR_INVALID_DRIVE, ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION
	    ERROR_LOCK_VIOLATION, ERROR_DRIVE_LOCKED, ERROR_BUSY ->
	    (DWORD)SCARD_E_READER_UNAVAILABLE +*/
	case ERROR_INVALID_DRIVE:
	case ERROR_ACCESS_DENIED:
	case ERROR_SHARING_VIOLATION:
	case ERROR_LOCK_VIOLATION:
	case ERROR_DRIVE_LOCKED:
	case ERROR_BUSY:
	    return (DWORD)SCARD_E_READER_UNAVAILABLE;
	case ERROR_FILE_INVALID:
	    return (DWORD)SCARD_E_NOT_READY;
	case ERROR_DISK_FULL:
	case ERROR_HANDLE_DISK_FULL:
	    return (DWORD)NTE_TOKEN_KEYSET_STORAGE_FULL;
	case ERROR_ALREADY_EXISTS:
	case ERROR_FILE_EXISTS:
	    return (DWORD)NTE_EXISTS;
	case ERROR_INVALID_NAME:
	    return (DWORD)ERROR_INVALID_PARAMETER;
	case ERROR_FILENAME_EXCED_RANGE:
	    return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    /*+ otherwise  -> (DWORD)SCARD_W_UNSUPPORTED_CARD+*/
    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
#else /* _WIN32 */
    switch (errno) {
	/*+ 0 - ERROR_SUCCESS +*/
	case 0:
	    return ERROR_SUCCESS;

	    /*+ ENOMEM, ECONTR, EINVMEM - (DWORD)NTE_NO_MEMORY +*/
	case ENOMEM:
#ifndef UNIX
	case ECONTR:
	case EINVMEM:
#endif /* UNIX */
	    return (DWORD)NTE_NO_MEMORY;

	    /*+ ENOFILE, ENOPATH, EACCES, ENOTSAM, ENOENT - (DWORD)SCARD_W_REMOVED_CARD +*/
#ifdef UNIX
	case ENOENT:
	case ENOTDIR:
	case EISDIR:
#else /* UNIX */
	case ENOFILE:
	case ENOPATH:
	case ENOTSAM:
#endif /* UNIX */
	case EACCES:
	    return (DWORD)SCARD_W_REMOVED_CARD;

	    /*+ EINVDRV, EINVACC - (DWORD)SCARD_E_READER_UNAVAILABLE +*/
#ifdef UNIX
	case EMFILE:
	case ENOSPC:
	case ENFILE:
#else /* UNIX */  
	case EINVDRV:
	case EINVACC:
#endif /* UNIX */
	    return (DWORD)SCARD_E_READER_UNAVAILABLE;
    }
    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    /*+ otherwise  -> (DWORD)SCARD_W_UNSUPPORTED_CARD+*/
#endif /* _WIN32 */
}

DWORD hdimage_path_default( TCHAR **str, int machine )
{
    TCHAR *path;
    DWORD code;
    int exist;

    if (global_emulator_path) {
	path = malloc((_tcslen(global_emulator_path)  + _tcslen(FKCIMGDLM) + 1) * sizeof(TCHAR)); //-V119
	if (path == NULL)
	    return (DWORD)NTE_NO_MEMORY;
	_tcscpy(path, global_emulator_path);
    }
    else {
	size_t length = 0;
	const TCHAR *p;
	if (machine & 1)
	    p = GLOBAL_PATH;
	else
	    p = LOCAL_PATH;
	code = support_path2dir(p, &length, NULL);
	if (code)
	    return code;
	path = malloc(length * sizeof(TCHAR) + sizeof(FKCIMGADD) + sizeof(FKCIMGDLM)); //-V119
	if (path == NULL)
	    return (DWORD)NTE_NO_MEMORY;
	code = support_path2dir(p, &length, path);
	if (code) {
	    free(path);
	    return code;
	}
	_tcscat(path, FKCIMGADD);
    }
    exist = fkchdimg_is_dir_exist( path );
    if( exist == DIR_INVALID )
    {
	free( path );
	return (DWORD)ERROR_FILE_NOT_FOUND;
    }
    if( !exist )
    {
	// TODO: разобраться с соревнованиями
#     ifdef UNIX
	if( _tmkdir( path, (machine&1)?S_IRWXG|S_IRWXU:S_IRWXU ) )
#     else
	if( !CreateDirectory( path, NULL ) )	// TODO: разобраться с правами
#     endif /* UNIX */
	{
	    code = fkchdimg_os_error();
	    free( path );
	    return code;
	}
    }
#ifdef UNIX
    if (!(machine & 1))
    {
	code = support_thread_actualize_uids();
	if (code)
	{
	    free(path);
	    return code;
	}
        if (chmod(path,S_IRWXU)) {
	    code = fkchdimg_os_error();
	    support_thread_deactualize_uids();
	    free( path );
	    return code;
	}
	support_thread_deactualize_uids();
    }
#endif /* UNIX */
    _tcscat( path, FKCIMGDLM );
    *str = path;

    return ERROR_SUCCESS;
}

DWORD make_full_path(const TCommonConstContext * common_context, const TCHAR * folder, const TCHAR * file, TCHAR ** full_path) {
    TCHAR * separator = _TEXT("/");
    TCHAR * temp_path;
    size_t total_length = _tcslen(common_context->path) + _tcslen(common_context->card_folder_name) + _tcslen(separator);
    if (folder) {
	total_length += _tcslen(folder);
	total_length += _tcslen(separator);
    }
    if (file)
	total_length += _tcslen(file);

    temp_path = malloc((total_length + 1) * sizeof(TCHAR));
    if (!temp_path)
	return (DWORD)NTE_NO_MEMORY;
    
    _tcscpy(temp_path, common_context->path);
    _tcscat(temp_path, common_context->card_folder_name);
    _tcscat(temp_path, separator);

    if (folder) {
	_tcscat(temp_path, folder);
	_tcscat(temp_path, separator);
    }
    if (file) {
	_tcscat(temp_path, file);
    }
    *full_path = temp_path;
    return 0;
}

DWORD RemoveFolder(TEmulContext * ctx) {
    TCHAR *path;
    DWORD code = make_full_path(ctx->common_context, ctx->folder, NULL, &path);
    if (code)
	return code;
#ifdef UNIX
    if (_trmdir(path))
#else /* UNIX */
    if (!RemoveDirectory(path))
#endif /* UNIX */
    {
	code = fkchdimg_os_error();
	free(path);
	free(ctx->folder);
	ctx->folder = NULL;
	return code;
    }
    free(ctx->folder);
    ctx->folder = NULL;
    free(path);
    return 0;
}

DWORD file_delete_by_name(TEmulContext * ctx, TCHAR * file_name) {
    DWORD code;
    if (!ctx)
	return (DWORD)ERROR_INVALID_PARAMETER;
    if (!file_name)
	return (DWORD)ERROR_SUCCESS;

#ifdef UNIX
    if (remove(file_name))
#else
    if (!DeleteFile(file_name))
#endif /* UNIX */
    {
	code = fkchdimg_os_error();
	return code;
    }
    return ERROR_SUCCESS;
}

#define MAX_FOLDER_NAME 128
DWORD open_folder(const TCommonConstContext * common_context, const TCHAR * folder, BOOL o_create) {
    TCHAR *path;
    int exist;
    DWORD code;

    if(folder && _tcslen(folder) >= MAX_FOLDER_NAME)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;

    code = make_full_path(common_context, folder, NULL, &path);
    if (code)
	return code;

    if(_tcslen(path) >= MAX_PATH) {
	free(path);
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    /* Проверка корректности соединения. */
    exist = fkchdimg_is_dir_exist(path);
    if (!o_create && (exist == DIR_INVALID || !exist)) {
	free(path);
	return (DWORD)ERROR_FILE_NOT_FOUND;
    }
    if (o_create && (exist == DIR_INVALID || exist)) {
	free(path);
	return (DWORD)NTE_EXISTS;
    }
    if (!o_create) {
	free(path);
	return (DWORD)ERROR_SUCCESS;
    }
#ifdef UNIX
    if (support_thread_actualize_uids()) {
	free(path);
	return (DWORD)NTE_PERM;
    }
    if (_tmkdir(path, S_IRWXU))
#else
    if (!CreateDirectory(path, NULL))
#endif /* UNIX */
    {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	free(path);
	return code;
    }
#ifdef UNIX
    if (chmod(path, S_IRWXU)) {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	free(path);
	return code;
    }
    support_thread_deactualize_uids();
#endif /* UNIX */
    free(path);
    return (DWORD)ERROR_SUCCESS;
}

DWORD open_file(TEmulContext * ctx, TReaderInfoOpenFlags mode, TCHAR * fname) {
    DWORD code;
    DWORD access = 0;
#ifdef UNIX
    FILE * handle;
    char str_mode[3];
    UNUSED(access);
#else
    DWORD dwCreationDisposition = 0;
#endif
    code = make_full_path(ctx->common_context, ctx->folder, fname, &ctx->file_name);
    if (code)
	return code;

#ifdef UNIX
    str_mode[2] = str_mode[1] = '\0';

#if 0
    r + ++--
	w + +-++
	c + -? +-
	mode w + r + r  w  r +
#endif

	if (mode.o_write) {
	    str_mode[0] = ((mode.o_create) ? 'w' : 'r');
	    if (mode.o_read || !mode.o_create) str_mode[1] = '+';
	}
	else
	    str_mode[0] = 'r';

    if (support_thread_actualize_uids() != ERROR_SUCCESS) {
	free(ctx->file_name);
	ctx->file_name = NULL;
	ctx->handle = NULL;
	return (DWORD)NTE_PERM;
    }

    handle = fopen(ctx->file_name, str_mode);
    /* free( file_name ); */
    /* Проверить на Write Protect */
    /* Проверить на наличие свободного места. */
    if (handle == NULL) {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	free(ctx->file_name);
	ctx->file_name = NULL;
	ctx->handle = NULL;
	if (errno == ENOENT) {
	    return (DWORD)ERROR_FILE_NOT_FOUND;
	}
	return code;
    }
    if (fchmod(fileno(handle), S_IRUSR | S_IWUSR)) {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	free(ctx->file_name);
	ctx->file_name = NULL;
	fclose(handle);
	return code;
    }
    ctx->handle = handle;
    support_thread_deactualize_uids();

#else /* UNIX */
    if (mode.o_create)
	dwCreationDisposition |= CREATE_ALWAYS;
    else
	dwCreationDisposition |= OPEN_EXISTING;
    if (mode.o_read)
	access |= GENERIC_READ;
    if (mode.o_write)
	access |= GENERIC_WRITE;
    ctx->handle = CreateFile(ctx->file_name, access,
			     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			     dwCreationDisposition, FILE_ATTRIBUTE_ARCHIVE, NULL);

    if (ctx->handle == INVALID_HANDLE_VALUE) {
	code = fkchdimg_os_error();
	free(ctx->file_name); ctx->file_name = NULL;
	return code;
    }
    if (mode.o_write) {
	if (!FlushFileBuffers(ctx->handle)) {
	    code = fkchdimg_os_error();
	    CloseHandle(ctx->handle);
	    free(ctx->file_name); ctx->file_name = NULL;
	    return code;
	}
    }
#endif /* UNIX */
    return 0;
}

DWORD close_file(TEmulContext * ctx) {
#ifdef UNIX
    if (ctx->handle) {
        if (fclose(ctx->handle)) {
	    DWORD code = fkchdimg_os_error();
	    if (!code) 
	        code = (DWORD)SCARD_W_UNSUPPORTED_CARD;
	    return code;
        }
        ctx->handle = NULL;    
    }
#else /* UNIX */
    if (ctx->handle != INVALID_HANDLE_VALUE) {
	CloseHandle(ctx->handle);
    }
    ctx->handle = INVALID_HANDLE_VALUE;
#endif /* UNIX */
    free(ctx->file_name);
    ctx->file_name = NULL;
    return 0;
}

DWORD read_file(TEmulContext * ctx, BYTE * buffer, long from, size_t length, size_t * loc_read) {
    DWORD read;
#ifdef UNIX
    DWORD code;
    if (fseek(ctx->handle, from, SEEK_SET))
	return fkchdimg_os_error();
    errno = 0;
    read = fread(buffer, 1, length, ctx->handle);
    if ((code = fkchdimg_os_error()))
	return code;
#else /* UNIX */
    if (ctx->handle == INVALID_HANDLE_VALUE)
	return (DWORD)SCARD_E_NOT_READY;
    LARGE_INTEGER from_large;
    from_large.QuadPart = from;
    if (SetFilePointerEx(ctx->handle, from_large, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	return fkchdimg_os_error();
    SUPSYS_PRE(length <= MAXLONG);
    if (!ReadFile(ctx->handle, buffer, (long)length, &read, NULL))
	return fkchdimg_os_error();
#endif /* UNIX */
    *loc_read = (size_t)read;
    return 0;
}

DWORD file_write(TEmulContext * ctx, void* buffer, size_t from, size_t length, size_t * loc_written) {
    DWORD written = 0;
#ifdef UNIX
    if (ctx->handle == NULL)
#else
    if (ctx->handle == INVALID_HANDLE_VALUE)
#endif
	return (DWORD)SCARD_E_NOT_READY;

#ifdef UNIX
    if (fseek(ctx->handle, from, SEEK_SET))
	return fkchdimg_os_error();
    written = fwrite(buffer, 1, length, ctx->handle);
    if (written != length)
	return fkchdimg_os_error();
#else /* UNIX */
    LARGE_INTEGER from_large;
    from_large.QuadPart = from;
    if (SetFilePointerEx(ctx->handle, from_large, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	return fkchdimg_os_error();
    if (!WriteFile(ctx->handle, buffer, (LONG)length, &written, NULL))
	return fkchdimg_os_error();
#endif /* UNIX */
    *loc_written = (size_t)written;
    return 0;
}

DWORD get_file_len(TEmulContext * ctx, size_t * file_length) {
    size_t length;
#ifndef UNIX
    BY_HANDLE_FILE_INFORMATION finfo;
#endif /* UNIX */

#ifdef UNIX
    if (fseek(ctx->handle, 0, SEEK_END))
	return fkchdimg_os_error();
    length = (size_t)ftell(ctx->handle);
    if (length == (size_t)-1)
	return fkchdimg_os_error();
#else /* UNIX */
    if (!GetFileInformationByHandle(ctx->handle, &finfo))
	return fkchdimg_os_error();
    length = finfo.nFileSizeLow;
    
    // слишком большой :(
    if (finfo.nFileSizeHigh)
	length = (size_t)-1;
#endif /* UNIX */
    *file_length = length;
    return 0;
}

DWORD set_file_size(TFileHandle handle, size_t size) {
#ifdef UNIX
    if (!ftruncate(fileno(handle), size)) return ERROR_SUCCESS;
    /* Shit, ftruncate didn't work, we need manual intervention */
    if (fseek(handle, size, SEEK_SET) == -1) return fkchdimg_os_error();

    return 0;
#else /* UNIX */
    SUPSYS_PRE(size <= MAXLONG);
    LARGE_INTEGER from_large;
    from_large.QuadPart = size;
    if (SetFilePointerEx(handle, from_large, NULL, FILE_BEGIN)
	== INVALID_SET_FILE_POINTER)
	return fkchdimg_os_error();
    if (!SetEndOfFile(handle))
	return fkchdimg_os_error();

    return ERROR_SUCCESS;
#endif /* UNIX */
}

/* end of file: $Id: file_system_opers.c 233756 2021-10-15 08:37:30Z fomichev $ */
