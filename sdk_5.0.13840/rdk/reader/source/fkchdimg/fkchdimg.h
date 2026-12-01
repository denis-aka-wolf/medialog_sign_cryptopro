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
#ifndef FKC_FKCHDIMG_H
#define FKC_FKCHDIMG_H

DWORD get_param_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf);
DWORD get_auth_info_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);
DWORD select_applet_fkchdimg(TFKCHDImgContext *ctx, unsigned inf);
DWORD get_password_type_fkchdimg(TFKCHDImgContext * ctx, TRdrLoginInfoType * type);
DWORD get_algid_info_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAlgIds * algids);
DWORD set_auth_info_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);

DWORD get_unique_fkchdimg(TSupSysContext *context, TSupSysInfo* info);

DWORD get_next_cont(TFKCHDImgContext *ctx, BOOL isFirst, TCHAR* name, size_t max_name_length, BOOL new_folder);

DWORD folder_open_fkchdimg(TFKCHDImgContext * ctx, TSupSysInfo *info);

DWORD get_default_fkchdimg(TFKCHDImgContext *ctx, TSupSysInfoText * name);
DWORD set_default_fkchdimg(TFKCHDImgContext *ctx, TSupSysInfoText * name);

DWORD first_step_2012_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal);
DWORD second_step_2012_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal);

DWORD folder_clear_fkchdimg(TFKCHDImgContext * ctx);

DWORD open_fkchdimg(TFKCHDImgContext *ctx, TReaderInfoOpen *inf);

DWORD unlink_fkchdimg(TFKCHDImgContext *ctx, TReaderInfoUnlink *inf);
DWORD logout_fkchdimg(TFKCHDImgContext *ctx);

DWORD clear_tries_fkchdimg(TFKCHDImgContext *ctx, TRdrLoginInfoType auth_type);
DWORD restore_default_root_fkchdimg(TSupSysContext *context, TSupSysInfo *info);

DWORD read_fkchdimg(TFKCHDImgContext *ctx, TReaderInfoRead *inf);
DWORD write_fkchdimg(TFKCHDImgContext *ctx, TReaderInfoWrite *inf);

DWORD chsize_fkchdimg(TFKCHDImgContext *ctx, TReaderInfoChSize *inf);

DWORD new_key_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcKeyGen *inf);
DWORD key_set_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcKeySet *inf);

DWORD signature_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcSignInfo * inf);
DWORD weak_signature_first_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcWeakSignFirstInfo * inf);
DWORD weak_signature_second_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcWeakSignSecondInfo * inf);
DWORD dh_2012_fkchdimg(TFKCHDImgContext *ctx, TReaderAgreeInfo * inf);

DWORD get_pubkey_params_fkchdimg(TSupSysContext *context, TSupSysInfo *info);

#endif //FKC_FKCHDIMG_H


