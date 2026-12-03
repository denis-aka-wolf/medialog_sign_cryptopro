#ifndef APDU_COMMANDS_H
#define APDU_COMMANDS_H

extern const BYTE applet_name_sespake[];
extern const BYTE applet_name_simple[];

#define  RDR_FKC_IDG_CP_UNKNOWN 0xFF
#define  IS_RSA_UNKNOWN 0xFF
#define  IS_RSA_TRUE 0x01
#define  IS_RSA_FALSE 0x00

#define SELECT_INS 0xA4
#define SELECT_FOLDER_P1 0x01
#define SELECT_FILE_P1 0x02
#define SELECT_APPLET_P1 0x04
#define SELECT_ENUM_P1 0x00
#define SELECT_ENUM_OPEN_P2 0x00
#define SELECT_ENUM_NEXT_P2 0x02

#define CREATE_INS 0xE0
#define DELETE_INS 0xE4
#define DELETE_FOLDER_P1 0x00 
#define DELETE_FILE_P1 0x01

#define READ_INS 0xB0
#define WRITE_INS 0xD0
#define SET_LENGTH_INS 0x0A

#define GET_PARAM_AUTH_CONT 0x00
#define GET_PARAM_AUTH_ROOT 0x80
#define GET_PARAM_AUTH_PUK  0x40
#define GET_PARAM_AUTH_MASK 0xE0

#define GET_DATA_INS 0xCA
#define GET_DATA_P1 0x01
#define GET_DATA_CARD_CAPABILITY_INFO_P2 0x67 
#define GET_DATA_UNIQUE_P2 0xF0
#define GET_DATA_DEFAULT_FOLDER_P2 0xA0
#define GET_DATA_ALGID_INFO_P2 0xB0
#define GET_DATA_AVAILABLE_LENGTH_P2 0xB1
#define GET_DATA_PASSWORD_TYPE_P2 0xC0
#define GET_DATA_PUBKEY_PARAM_P2 0xD0
#define GET_DATA_PUBKEY_PARAM_RSA_P2 0xE0
#define GET_DATA_FAULT_DETECTION_COUNTER_P2 0xFF

#define PUT_DATA_INS 0xDA
#define PUT_DATA_P1 0x01
#define PUT_DATA_DEFAULT_P2 0xA0

#define VERIFY_INS 0x20
#define LOGOUT_INS 0x22

#define CHANGE_REF_DATA_INS 0x24
#define CHANGE_REF_DATA_P1 0x01


#define CHANGE_REF_DATA_PIN_P2 0x08
#define CHANGE_REF_DATA_RESET_P2 0x10

#define CHANGE_REF_DATA_SESPAKE_INFO_P2 0x04
#define CHANGE_REF_DATA_SESPAKE_ROOT_P2 0x01
#define CHANGE_REF_DATA_SESPAKE_CONT_P2 0x02
#define CHANGE_REF_DATA_SESPAKE_PUK_P2 0x20


#define CHANGE_REF_DATA_PRIV_KEY_P2 0x02
#define CHANGE_REF_DATA_PRIV_KEY_P2_2012 0x01
#define CHANGE_REF_DATA_PRIV_KEY_SEC_INDEX_P2_2012 0x40
#define CHANGE_REF_DATA_PRIV_KEY_P2_2012_SECOND 0x80

#define CLEAR_TRIES_INS 0x26

#define GENERATE_KEY_INS 0x46
#define GENERATE_KEY_P1 0x80
#define GENERATE_KEY_P1_2001 0x04
#define GENERATE_KEY_P1_RSA 0x01

#define HASH_OPTIONS_INS 0xEA
#define HASH_INIT_CTX_P1 0x00
#define HASH_DATA_P1 0x01
#define HASH_GET_VAL_P1 0x02

#define PERF_SEC_OPER_INS 0x2A

#define PERF_SEC_OPER_GENERATE_SIGNATURE_P1 0x9E
#define PERF_SEC_OPER_GENERATE_SIGNATURE_RSA_P1 0x9F

#define PERF_SEC_OPER_GENERATE_SIGNATURE_P2_SIMPLE 0x9A
#define PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_1 0x9C
#define PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_2 0x9D

#define PERF_SEC_OPER_DH_P1 0x80
#define PERF_SEC_OPER_DH_P2 0x80
#define PERF_SEC_OPER_DH_P2_2012 0x01
#define PERF_SEC_OPER_DH_512_P2 0x02


#define SESPAKE_INS 0x80

/* P1:         8                      7                        6   5                                   4    3    2                                                                                        1
| where (1=Root, 0=Cont) | year (1=2012, 0=2001) |  StepID (00=1, 01=2, 10=commit)       | 2001 type (000=read_syncro, 001=write_syncro, 010=write_delta, 011=write_qpw, 100=read_qfkc |     FFU
*/

#define SESPAKE_P1_CONT 0x80
#define SESPAKE_P1_ROOT 0x00
#define SESPAKE_P1_PUK 0x20
#define SESPAKE_P1_PLACE_MASK 0xA0

#define SESPAKE_P1_2012 0x40
#define SESPAKE_P1_2001 0x00
#define SESPAKE_P1_YEAR_MASK 0x40

#define SESPAKE_P1_STEP_ID_1 0x00
#define SESPAKE_P1_STEP_ID_2 0x10
//#define SESPAKE_P1_STEP_ID_COMMIT 0x20
#define SESPAKE_P1_STEP_ID_MASK 0x10

#define SESPAKE_P1_READ_SYNCRO 0x00
#define SESPAKE_P1_WRITE_SYNCRO 0x02
#define SESPAKE_P1_WRITE_DELTA 0x04
#define SESPAKE_P1_WRITE_QPW 0x06
#define SESPAKE_P1_READ_QFKC 0x08
#define SESPAKE_P1_TYPE_MASK 0x0E

#define SESPAKE_P2_OLD_TRID 0x00
#define SESPAKE_P2_NEW_TRID 0x01

typedef enum
{
    RMTE_Unknown = 0,		/* тип носител€ не был установлен */
    RMTE_Container = 1,		/* тип носител€ "контейнер", соответствующий носител€м CSP 3.6 - CSP 4.0 */
    RMTE_FKC = 2		/* любой функциональный носитель, выполн€ющий криптографические операции с ключами */
} TRdrAppletTypeEnum;

#endif //APDU_COMMANDS_H
