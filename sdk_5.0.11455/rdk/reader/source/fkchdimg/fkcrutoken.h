/*
* Copyright(C) 2000 Проект ИОК
*
* Этот файл содержит информацию, являющуюся
* собственностью компании Крипто Про.
*
* Любая часть этого файла не может быть скопирована,
*исправлена, переведена на другие языки,
*локализована или модифицирована любым способом,
*откомпилирована, передана по сети с или на
* любую компьютерную систему без предварительного
* заключения соглашения с компанией Крипто Про.
*/
#ifndef FKC_RUTOKEN_H
#define FKC_RUTOKEN_H
#define RT_FULL_UNIQUE_LENGTH 20 

DWORD get_param_rutoken(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf);
DWORD get_auth_info_rutoken(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);
DWORD select_applet_rutoken(TFKCHDImgContext *ctx, unsigned inf);
DWORD get_password_type_rutoken(TFKCHDImgContext * ctx, TRdrLoginInfoType * type);
DWORD get_algid_info_rutoken(TReaderInfoAlgIds * algids);
DWORD set_auth_info_rutoken(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);
DWORD rutoken_logout(TFKCHDImgContext * ctx);

DWORD get_unique_rutoken(TSupSysContext *context, TSupSysInfo* info);

DWORD rutoken_get_next_cont(TFKCHDImgContext* ctx, BOOL isFirst, TCHAR* name, size_t max_name_length);

DWORD folder_open_rutoken(TFKCHDImgContext * ctx, TSupSysInfo *info);
DWORD rutoken_select_cur_open_folder(TFKCHDImgContext* ctx);
DWORD rutoken_create_folder(TSupSysContext* context, TCHAR* folder, size_t folder_size);
//DWORD rutoken_close_open_folder(TFKCHDImgContext* ctx);

DWORD first_step_2012_rutoken(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal);
DWORD second_step_2012_rutoken(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal);

DWORD folder_clear_rutoken(TFKCHDImgContext * ctx);

DWORD open_rutoken(TFKCHDImgContext *ctx, TReaderInfoOpen *inf);

DWORD close_rutoken(TFKCHDImgContext* ctx);

DWORD read_rutoken(TFKCHDImgContext *ctx, TReaderInfoRead *inf);
DWORD write_rutoken(TFKCHDImgContext *ctx, TReaderInfoWrite *inf);
DWORD chsize_rutoken(TFKCHDImgContext *ctx, TReaderInfoChSize *inf);
DWORD length_rutoken(TFKCHDImgContext *ctx);

DWORD new_key_rutoken(TFKCHDImgContext *ctx, TReaderFkcKeyGen *inf);

DWORD signature_rutoken(TFKCHDImgContext *ctx, TReaderFkcSignInfo *);
DWORD dh_2012_rutoken(TFKCHDImgContext *ctx, TReaderAgreeInfo * inf);

#endif //FKC_RUTOKEN_H

