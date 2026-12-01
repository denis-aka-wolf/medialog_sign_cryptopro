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

#ifndef FKC_GEMALTO_H
#define FKC_GEMALTO_H

#define GEMALTO_FULL_UNIQUE_LENGTH 23

DWORD get_param_gemalto(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf);
DWORD get_auth_info_gemalto(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);
DWORD select_applet_gemalto(TFKCHDImgContext *ctx, unsigned inf);
DWORD get_password_type_gemalto(TFKCHDImgContext * ctx, TRdrLoginInfoType * type);
DWORD get_algid_info_gemalto(TReaderInfoAlgIds * algids);
DWORD set_auth_info_gemalto(TFKCHDImgContext * ctx, TReaderInfoAuthInfo * teke);

DWORD get_unique_gemalto(TSupSysContext *context, TSupSysInfo* info);

DWORD gemalto_get_next_cont(TFKCHDImgContext *ctx, BOOL isFirst, TCHAR* name, size_t max_name_length);

DWORD folder_open_gemalto(TFKCHDImgContext * ctx, TSupSysInfo *info);

DWORD get_default_gemalto(TFKCHDImgContext *ctx, TSupSysInfoText * name);
DWORD set_default_gemalto(TFKCHDImgContext *ctx, TSupSysInfoText * name);

DWORD first_step_2012_gemalto(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal);
DWORD second_step_2012_gemalto(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal);

DWORD folder_clear_gemalto(TFKCHDImgContext * ctx);
DWORD open_gemalto(TFKCHDImgContext *ctx, TReaderInfoOpen *inf);
DWORD unlink_gemalto(TFKCHDImgContext *ctx, TReaderInfoUnlink *inf);

DWORD clear_tries_gemalto(TFKCHDImgContext *ctx, TRdrLoginInfoType auth_type);

DWORD read_gemalto(TFKCHDImgContext *ctx, TReaderInfoRead *inf);
DWORD write_gemalto(TFKCHDImgContext *ctx, TReaderInfoWrite *inf);
DWORD chsize_gemalto(TFKCHDImgContext *ctx, TReaderInfoChSize *inf);

DWORD new_key_gemalto(TFKCHDImgContext *ctx, TReaderFkcKeyGen *inf);
DWORD key_set_gemalto(TFKCHDImgContext *ctx, TReaderFkcKeySet *inf);

DWORD signature_gemalto(TFKCHDImgContext *ctx, TReaderFkcSignInfo * inf);
DWORD dh_2012_gemalto(TFKCHDImgContext *ctx, TReaderAgreeInfo * inf);

DWORD restore_default_root_gemalto(TSupSysContext *context, TSupSysInfo *info);

#endif //FKC_GEMALTO_H
