#ifndef FKC_EMUL_H
#define FKC_EMUL_H

#pragma warning( push )
#pragma warning( disable: 4201 )

#ifdef _WIN32
#    include "windows.h"
#    include "conio.h"
#    include "wincrypt.h"
#    include "process.h"
#else
#    include "CSP_WinCrypt.h"
#    include "CSP_WinBase.h"
#endif //_WIN32

#include "reader.kit/scard.h"
#include "stdio.h"
#include "reader/support.h"
#include "reader/include/reader/dprint2.h"

#pragma warning( pop )

#include "WinCryptEx.h"
#include "EasyElliptic.h"
#include "EllipticFunctions.h"
#include "EasyArithm.h"
#include "rsa/tomcrypt.h"

#if !defined _WIN32
#include <sys/stat.h> /*+ Std include. +*/
#include <errno.h> /*+ DOS include. +*/
#endif /* _WIN32 */

#include "apdu_commands.h"

#define NAME_LENGTH 220
#define MAX_PASSWD_LENGTH 32
#define MIN_PASSWD_LENGTH 4
#define EXCHANGE_KEY_LENGTH 32
#define EXCHANGE_KEY_512_LENGTH 64
#define MAX_DATA_FOR_HASH_LEN (8*1024)
#define MAX_HASH_NUM 10

#define HASH_CTX_STATUS_CLEAR 0
#define HASH_CTX_STATUS_INIT 1
#define HASH_CTX_STATUS_VALUE 2

#define MODE_PIPE 0
#define MODE_TCP 1

#define IMIT_SIZE 4
#define TLV99_LENGTH 4
#define TLV8E_LENGTH 6
#define RESPONSE_LENGTH 2

#define BUFSIZE 512

#define LONG_IMIT_SIZE 8


#define C_SEQ_FALSE		3
#define C_FALSE			100
#define C_SESPAKE		10000000
#define C_SIMPLE                10

typedef struct _TOKEN_COUNT_ {
    DWORD c_sespake;	
    DWORD c_fls;	
    DWORD c_seqfls;	
} SESPAKE_COUNTERS, *PSESPAKE_COUNTERS;

typedef struct {
    struct {
	BYTE salt[RDR_FKC_RNDM_SIZE_512];
	BYTE ind;
	DWORD auth_order_length;
	DWORD AuthAlgNum;
	LPELLIPTIC_CURVE auth_curve;
	LPELLIPTIC_POINT Qpw;
	SESPAKE_COUNTERS counters;

	// если не NULL, то это пароль из которого получена Qpw
	// используется только если аутентификация имеет дефолтные параметры
	TCHAR initial_password[64]; 
    } sespake_params;
    struct {
	TCHAR password[64];
	int max_pass_len;
	int min_pass_len;
	int retries;
    } simple_params;
} TAuthParams;

typedef struct {
    uint32_t dfkc[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    LPELLIPTIC_POINT Qfkc;
    DWORD secret_key_length;
    DWORD AlgNum;
    LPELLIPTIC_CURVE curve;
    BOOL isOldGost;
    BOOL isOidDH;
} TSignParams;

#define MAX_RSA_KEY_BLOB_LENGTH 1024	// максимальная длина private key blob для ключа RSA (в байтах)
#define MAX_RSA_MOD_LENGTH (1152 / 8)	// максимальная поддерживаемая длина модуля RSA (в байтах)

typedef struct {
    unsigned long length;
    BYTE data[MAX_RSA_KEY_BLOB_LENGTH];
} TRSAKeyBlob;

typedef struct {
    BYTE KeyLength;
    TRSAKeyBlob RsaKeyBlob;
} TSignParamsRSA;

typedef struct {
    BYTE isRsaProvider;
    BYTE KeyType;
    DWORD AlgId;
    BOOL isAbleDH;
    BOOL isForceProtection;
    TSignParams sparams;
    TSignParamsRSA sparamsRSA;
} TSignParamsCommon;

typedef struct _TContainerConstContext {
    TAuthParams auth_params;
    TSignParamsCommon sign_params[2];
    TCHAR container_name[NAME_LENGTH + 1];
}TContainerConstContext;

typedef struct {
    HCRYPTPROV hProv;
    HCRYPTKEY hMacKey;
    HCRYPTKEY hEncKey;
    HCRYPTKEY hMasterKey;
    HCRYPTHASH hMacHash;
} TSecureMessagingContext; 

typedef struct {
    TRdrFkcTrID trid;
    TRdrFkcPoint u1;
    TRdrFkcPoint u2;
} TSespakeTempContext;

typedef struct {
    TRdrFkcTrID trid;
    TRdrFkcOrder k;
    TRdrFkcOrder u;
    BYTE key_num;
} TWeakSignTempContext;


typedef struct {
    SHORT status;
    TCHAR data[MAX_DATA_FOR_HASH_LEN];
    DWORD data_len;
    BYTE value[RDR_FKC_HASH_VALUE_SIZE_512];
    unsigned int hash_algid;
    HCRYPTPROV hProv;
    HCRYPTHASH hHash;
} THashContext;

typedef struct {
    THashContext hash[MAX_HASH_NUM];	
    size_t end;
    size_t begin;
    size_t len;
} THashQueueContext;


typedef struct {
    BOOL puk;
    BOOL cont;
    BOOL root;
    BOOL pukRoot;
    BOOL rootCont;
    BOOL canChangeAuth;
    BOOL canResetCounters;
    BOOL canResetRootDef;
    BOOL isDefRoot;
    BOOL resetsCounters;
} TAuthTypeFlags;

typedef struct {
    TCHAR default_cont[NAME_LENGTH];
    TAuthTypeFlags auth_type_flags;
    TAuthParams root_params;
    TAuthParams puk_params;
    BYTE auth_type;
} TCommonChangeableContext;

typedef struct {
    BYTE genKey;
    BYTE presentHash;
    BYTE SM;
    BYTE SM_type;
    BYTE setKey;
    BYTE ableDH;
    BYTE cspInterface;      
    BYTE dhSupportedAlgid;
    BYTE weakArithmetic;
    BYTE supportECDH;
} TFkcFlags;

typedef struct {
    BYTE can_create_folder;
    BYTE folders;
    BYTE long_names;
    BYTE functional_container;
} TUniFlags;

typedef struct {
    BYTE need_padding;
    int counter;
} TFkcCryptFlags;

#define ALGID_INFO_ELLIPTIC_SIZE 11
#define RSA_AVAILABLE_LENGTH_SIZE 7

typedef struct {
    BYTE size;
    BYTE data[ALGID_INFO_ELLIPTIC_SIZE];
} TFkcAlgidInfo;

typedef struct {
    BYTE size;
    BYTE data[RSA_AVAILABLE_LENGTH_SIZE];
} TFkcRsaLength;

typedef struct {
    TCHAR *path;
    TCHAR *card_folder_name;
    BOOL abilityInitKeys;
    BOOL abilityWriteKeys;       
    TCHAR * unique;
    TFkcFlags fkc_flags;
    TUniFlags uni_flags;
    TFkcCryptFlags fkc_crypt_flags;
    BYTE auth_type;
    TFkcAlgidInfo algid_info;
    TFkcRsaLength available_length;
} TCommonConstContext;

typedef struct
{
    BYTE auth_type;
    BYTE is_functional;
} TInputContext;

#ifdef WIN32
typedef HANDLE TFileHandle;
#else //WIN32
typedef FILE* TFileHandle;
#endif //WIN32

#define GET_AUTH_POSITION(auth_type) ((auth_type) & AUTH_TYPE_TYPE_MASK)
#define GET_AUTH_ALG(auth_type) ((auth_type) & AUTH_TYPE_AUTH_MASK)

typedef struct {
    BOOL selected;
    // текущий файл
    TFileHandle handle;
    TCHAR * file_name;

    // текущая папка
    TCHAR * folder;

    DWORD current_auth_type;

    TSecureMessagingContext sm_ctx;
    TSespakeTempContext sespake_ctx;
    THashQueueContext hash_ctx;
    TWeakSignTempContext weak_sign;

    // неизменяемые параметры карты
    TCommonConstContext * common_context;    
    TSupFileEnum* enum_info;  
} TEmulContext;



extern const BYTE ATR[];
extern const DWORD ATR_SIZE;

#ifdef __cplusplus
extern "C" {
#endif
void destroy_context(TEmulContext * ctx);
DWORD create_context(TEmulContext ** context);
DWORD reset_card(TEmulContext ** ctx);
void AddTag(BYTE * dest, BYTE * buffer, BYTE tag_value, BYTE length);
DWORD fkchdimg_infofile_read(pCP_CALL_CTX pCallCtx, const TCommonConstContext * common_context, const TCHAR * folder, TContainerConstContext * const_ctx);
DWORD fkchdimg_common_infofile_read(pCP_CALL_CTX pCallCtx, TCommonConstContext * cardctx, TCommonChangeableContext *changectx);
DWORD fkchdimg_infofile_write(const TCommonConstContext * common_context, const TCHAR * folder, const TContainerConstContext * const_ctx);
DWORD fkchdimg_common_infofile_write(TCommonConstContext *constctx, TCommonChangeableContext *changectx);
DWORD get_const_params(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, const TCHAR * folder, TContainerConstContext * const_ctx);
void DestroyCommonContext(TCommonConstContext * ctx);
DWORD reset_admin_auth(pCP_CALL_CTX pCallCtx, TCommonChangeableContext * chg_ctx);
DWORD CreateDefaultAuthCtx(pCP_CALL_CTX pCallCtx, TAuthParams * auth_ctx, BYTE auth_type);
void DestroySM(TSecureMessagingContext * sm_ctx);

void process_apdu(TEmulContext * ctx, BYTE * apdu, DWORD apdu_len, BYTE * apdu_out, DWORD * apdu_out_len);
#ifdef __cplusplus
}
#endif

#endif //FKC_EMUL_H

