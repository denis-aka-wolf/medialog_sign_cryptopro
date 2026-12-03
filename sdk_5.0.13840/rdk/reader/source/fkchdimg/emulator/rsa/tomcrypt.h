/* LibTomCrypt, modular cryptographic library -- Tom St Denis
 *
 * LibTomCrypt is a library that provides various cryptographic
 * algorithms in a highly modular and flexible manner.
 *
 * The library is free for all purposes without any express
 * guarantee it works.
 */

#ifndef TOMCRYPT_H_
#define TOMCRYPT_H_

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* error codes [will be expanded in future releases] */
enum {
    CRYPT_OK = 0,             /* Result OK */
    CRYPT_ERROR,            /* Generic Error */
    CRYPT_NOP,              /* Not a failure but no operation was performed */
    CRYPT_INVALID_KEYSIZE,  /* Invalid key size given */
    CRYPT_INVALID_ROUNDS,   /* Invalid number of rounds */
    CRYPT_FAIL_TESTVECTOR,  /* Algorithm failed test vectors */
    CRYPT_BUFFER_OVERFLOW,  /* Not enough space for output */
    CRYPT_INVALID_PACKET,   /* Invalid input packet given */
    CRYPT_INVALID_PRNGSIZE, /* Invalid number of bits for a PRNG */
    CRYPT_ERROR_READPRNG,   /* Could not read enough from PRNG */
    CRYPT_INVALID_CIPHER,   /* Invalid cipher specified */
    CRYPT_INVALID_HASH,     /* Invalid hash specified */
    CRYPT_INVALID_PRNG,     /* Invalid PRNG specified */
    CRYPT_MEM,              /* Out of memory */
    CRYPT_PK_TYPE_MISMATCH, /* Not equivalent types of PK keys */
    CRYPT_PK_NOT_PRIVATE,   /* Requires a private PK key */
    CRYPT_INVALID_ARG,      /* Generic invalid argument */
    CRYPT_FILE_NOTFOUND,    /* File Not Found */
    CRYPT_PK_INVALID_TYPE,  /* Invalid type of PK key */
    CRYPT_OVERFLOW,         /* An overflow of a value was detected/prevented */
    CRYPT_PK_ASN1_ERROR,    /* An error occurred while en- or decoding ASN.1 data */
    CRYPT_INPUT_TOO_LONG,   /* The input was longer than expected. */
    CRYPT_PK_INVALID_SIZE,  /* Invalid size input for PK parameters */
    CRYPT_INVALID_PRIME_SIZE,/* Invalid size of prime requested */
    CRYPT_PK_INVALID_PADDING, /* Invalid padding on input */
    CRYPT_HASH_OVERFLOW      /* Hash applied to too many bits */
};

#ifndef LTC_UNUSED_PARAM
#define LTC_UNUSED_PARAM(x) (void)(x)
#endif /* LTC_UNUSED_PARAM */

#include <signal.h>
/* this is the default LibTomCrypt macro  */
#if defined(__clang__) || defined(__GNUC_MINOR__)
#define NORETURN __attribute__ ((noreturn))
#else /* __clang__ || __GNUC_MINOR__ */
#define NORETURN
#endif /* __clang__ || __GNUC_MINOR__ */

void crypt_argchk(const char *v, const char *s, int d) NORETURN;
#define LTC_ARGCHK(x) do { if (!(x)) { crypt_argchk(#x, __FILE__, __LINE__); } }while(0)
#define LTC_ARGCHKVD(x) do { if (!(x)) { crypt_argchk(#x, __FILE__, __LINE__); } }while(0)

#include "tomcrypt_cfg.h"
#include "tomcrypt_pk.h"
#include "tomcrypt_math.h"

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* TOMCRYPT_H_ */


/* ref:         HEAD -> develop */
/* git commit:  a94b02be9468d8cc0e21dd4794917b245a62ed90 */
/* commit time: 2018-05-24 17:08:28 +0200 */
