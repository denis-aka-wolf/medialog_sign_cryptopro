#ifndef FILE_SYSTEM_OPERS_H
#define FILE_SYSTEM_OPERS_H

#ifdef __cplusplus
extern "C" {
#endif

extern TCHAR * global_emulator_path;

DWORD fkchdimg_os_error(void);
DWORD hdimage_path_default(TCHAR **str, int machine);
DWORD RemoveFolder(TEmulContext * ctx);
DWORD file_delete_by_name(TEmulContext * ctx, TCHAR * fname);
DWORD open_folder(const TCommonConstContext * common_context, const TCHAR * folder, BOOL o_create);

DWORD open_file(TEmulContext * ctx, TReaderInfoOpenFlags mode, TCHAR * fname);
DWORD read_file(TEmulContext * ctx, BYTE * buffer, long from, size_t length, size_t * loc_read);
DWORD file_write(TEmulContext * ctx, void* buffer, size_t from, size_t length, size_t * loc_written);
DWORD get_file_len(TEmulContext * ctx, size_t * file_length);
DWORD set_file_size(TFileHandle handle, size_t size);
DWORD close_file(TEmulContext * ctx);
DWORD make_full_path(const TCommonConstContext * common_context, const TCHAR * folder, const TCHAR * file, TCHAR ** full_path);

DWORD emul_prepare_folder(TEmulContext * ctx);
#ifdef __cplusplus
}
#endif
#endif //FILE_SYSTEM_OPERS_H
