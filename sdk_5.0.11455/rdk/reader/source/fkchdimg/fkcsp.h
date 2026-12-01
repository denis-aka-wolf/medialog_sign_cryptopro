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
#ifndef FKC_SP_H
#define FKC_SP_H

#define SP_FULL_UNIQUE_LENGTH 30
#define SP_FKN_APP_NAME "SMARTPARK_FKC"
DWORD get_param_sp(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf);
DWORD get_auth_info_sp(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);
DWORD select_applet_sp(TFKCHDImgContext *ctx, unsigned inf);
DWORD get_password_type_sp(TRdrLoginInfoType * type);
DWORD get_algid_info_sp(TFKCHDImgContext * ctx, TReaderInfoAlgIds * algids);
DWORD set_auth_info_sp(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);

DWORD get_unique_sp(TSupSysContext *context, TSupSysInfo* info);
DWORD sp_get_next_cont(TFKCHDImgContext* ctx, WORD *id, TCHAR* name, size_t max_name_length);

DWORD folder_open_sp(TFKCHDImgContext * ctx, TSupSysInfo *info);

DWORD first_step_2012_sp(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal);
DWORD second_step_2012_sp(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal);

DWORD folder_clear_sp(TFKCHDImgContext * ctx);
DWORD open_sp(TFKCHDImgContext *ctx, TReaderInfoOpen *inf);

DWORD clear_tries_sp(TFKCHDImgContext *ctx, TRdrLoginInfoType auth_type);

DWORD read_sp(TFKCHDImgContext *ctx, TReaderInfoRead *inf);
DWORD write_sp(TFKCHDImgContext *ctx, TReaderInfoWrite *inf);

DWORD chsize_sp(TFKCHDImgContext *ctx, TReaderInfoChSize *inf);

DWORD new_key_sp(TFKCHDImgContext *ctx, TReaderFkcKeyGen *inf);
DWORD key_set_sp(TFKCHDImgContext *ctx, TReaderFkcKeySet *inf);

DWORD signature_sp(TFKCHDImgContext *ctx, TReaderFkcSignInfo * inf);
DWORD dh_2012_sp(TFKCHDImgContext *ctx, TReaderAgreeInfo * inf);

DWORD sp_logout(TFKCHDImgContext *context);

#endif //FKC_SP_H


