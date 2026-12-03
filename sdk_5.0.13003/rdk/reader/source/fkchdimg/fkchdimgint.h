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

#if !defined( _READER_FAT12_FAT12INT_H )
#define _READER_FAT12_FAT12INT_H /*+ Запрещение двойного включения. +*/
#include <vector>
#include <string>
#ifndef UNIX
# include <Windows.h>
# include <wincrypt.h>
#endif // UNIX

#include "WinCryptEx.h"

#include <tchar.h> /*+ Windows or project (READER) windows include. 
    Универсальные функции работы со строками. +*/
#include "reader.kit/scard.h"
#include "reader.kit/reader.h" /*+ Project (READER) include. 
    Определения необходимые для создания библиотеки считывателя. +*/

#include "emulator/apdu_commands.h"

#define NAME_LENGTH 256
#define EXCHANGE_KEY_192_LENGTH 24
#define EXCHANGE_KEY_224_LENGTH 28
#define EXCHANGE_KEY_256_LENGTH 32
#define EXCHANGE_KEY_384_LENGTH 48
#define EXCHANGE_KEY_512_LENGTH 64
#define MAX_PASSWD_LENGTH 32

typedef std::basic_string<TCHAR> tstring;

#if defined( __cplusplus )
extern "C" {
#endif /* defined( __cplusplus ) */

#define SESPAKE_2012_APPLET 0
#define SIMPLE_APPLET 1

#define FKCHDIMG_SHORT_NAME_PREFIX 4
#define FKCHDIMG_SHORT_NAME_POSTFIX 2
#define FKCHDIMG_SHORT_NAME_MAX_LEN ((FKCHDIMG_SHORT_NAME_PREFIX) + (FKCHDIMG_SHORT_NAME_POSTFIX))

    typedef struct {
	DWORD auth_type;
	union {
	    struct {
		BYTE salt[RDR_FKC_RNDM_SIZE_512];
		BYTE ind;
		size_t auth_order_length;
		DWORD AuthAlgNum;
	    }sespake_params;
	    struct {
		size_t max_pwd_length;
		size_t min_pwd_length;
	    }simple_params;
	} params;
    } TAuthParams12;

    typedef struct {
	BOOL isChecked;
	BOOL isCorrect;
	DWORD regMaxFDC;
    } TGemCheckParams;

    typedef enum {
	TCardType_fkchdimg = 0,
	TCardType_gemalto = 1,
	TCardType_rutoken = 2,
	TCardType_SP = 3
    }TCardType;

    /*+ Структура внутреннего контекста дискеты в формате fkchdimg. +*/
    typedef struct {
	TSCardAPDUCmd apdu;
	TSCardAPDUCmd secure_apdu;
	TSCardSimpleAPDUCmd simple_apdu;
	TSupSysEContext *reader;

	unsigned int applet_num;
		
	TAuthParams12 root_params;
	TAuthParams12 cont_params;
	TAuthParams12 puk_params;

	TRdrUniversalCarrierFlags uni_flags;

	BOOL isSM;	
	DWORD secure_auth_type;

	//используем указатель на вектор, чтобы проще интегрировать его в сишный код.
	//e.g. чтобы не переделывать код по созданию структуры (с malloc+memset на конструктор)
	std::vector<tstring> *enum_conts;
	unsigned int enum_num;

	size_t file_length;

	// gemalto
	TGemCheckParams gemCheckCtx;

	// rutoken
	unsigned short wRootID;
	unsigned int auth_types;
	struct {
	    unsigned puk : 1;
	    unsigned root : 1;
	    unsigned cont : 1;
	} auth_inited;
	BYTE cached_info[256];

	// sp
	TRdrFkcEllipticPointParam current_root_sespake_algid;
	TRdrFkcEllipticPointParam current_puk_sespake_algid;
	TFunDecodeASN1Blob decode_asn1_fun; //колбэк провайдера, используем для разбора блоба открытого ключа в байтовые массивы
	TProvCallCtx prov_callctx; //текущий контекст провайдера, нужен для вызова колбэков
	DWORD retries;
    } TFKCHDImgContext;

    DWORD get_fkc_error(unsigned short  error, DWORD * retries);

    void memcpy_rev(BYTE* dst, const BYTE * src, size_t size);

    size_t get_coord_length_by_algid(DWORD AlgNum);

#if defined( __cplusplus )
}
#endif /* defined( __cplusplus ) */

#endif /* !defined( _READER_FAT12_FAT12INT_H ) */
