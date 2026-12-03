/* LibTomCrypt, modular cryptographic library -- Tom St Denis
 *
 * LibTomCrypt is a library that provides various cryptographic
 * algorithms in a highly modular and flexible manner.
 *
 * The library is free for all purposes without any express
 * guarantee it works.
 */

enum public_key_type
{
    /* Refers to the public key */
    PK_PUBLIC = 0x0000,
    /* Refers to the private key */
    PK_PRIVATE = 0x0001,

    /* Indicates standard output formats that can be read e.g. by OpenSSL or GnuTLS */
    PK_STD = 0x1000,
    /* Indicates compressed public ECC key */
    PK_COMPRESSED = 0x2000,
    /* Indicates ECC key with the curve specified by OID */
    PK_CURVEOID = 0x4000
};

/** RSA PKCS style key */
typedef struct Rsa_key {
    /** Type of key, PK_PRIVATE or PK_PUBLIC */
    int type;
    /** The public exponent */
    void *e;
    /** The private exponent */
    void *d;
    /** The modulus */
    void *N;
    /** The p factor of N */
    void *p;
    /** The q factor of N */
    void *q;
    /** The 1/q mod p CRT param */
    void *qP;
    /** The d mod (p - 1) CRT param */
    void *dP;
    /** The d mod (q - 1) CRT param */
    void *dQ;
} rsa_key;

typedef struct TRsaKey_ {
    int inited;
    rsa_key key;
} TRsaKey;

int rand_prime(void *N, long len);
int rsa_make_key(int size, long e, TRsaKey *key);
int rsa_exptmod(const unsigned char *in, unsigned long inlen, unsigned char *out, unsigned long *outlen,
    int which, const TRsaKey *key);
void rsa_free(TRsaKey *key);

/* These use PKCS #1 v2.0 padding */
int rsa_export(unsigned char *out, unsigned long *outlen, int type, const TRsaKey *key);
int rsa_import(const unsigned char *in, unsigned long inlen, TRsaKey *key);

/* DER handling */
/* The supported bitmap for all the decoders with a `flags` argument */
enum ltc_der_seq {
    LTC_DER_SEQ_ZERO = 0x0u,
    /** Bit0  - [0]=Unordered (SET or SETOF)
    *          [1]=Ordered (SEQUENCE) */
    LTC_DER_SEQ_UNORDERED = LTC_DER_SEQ_ZERO,
    LTC_DER_SEQ_ORDERED = 0x1u,
    /** Bit1  - [0]=Relaxed
    *          [1]=Strict */
    LTC_DER_SEQ_RELAXED = LTC_DER_SEQ_ZERO,
    LTC_DER_SEQ_STRICT = 0x2u,
    /** Alternative naming */
    LTC_DER_SEQ_SET = LTC_DER_SEQ_UNORDERED,
    LTC_DER_SEQ_SEQUENCE = LTC_DER_SEQ_ORDERED,
};


typedef enum ltc_asn1_type_ {
    /* 0 */
    LTC_ASN1_EOL,
    LTC_ASN1_INTEGER,
    LTC_ASN1_SHORT_INTEGER,
    LTC_ASN1_RAW_BIT_STRING,
    LTC_ASN1_NULL,
    LTC_ASN1_OBJECT_IDENTIFIER,
    LTC_ASN1_SEQUENCE
} ltc_asn1_type;

typedef enum {
    LTC_ASN1_CL_UNIVERSAL = 0x0,
    LTC_ASN1_CL_APPLICATION = 0x1,
    LTC_ASN1_CL_CONTEXT_SPECIFIC = 0x2,
    LTC_ASN1_CL_PRIVATE = 0x3,
} ltc_asn1_class;

typedef enum {
    LTC_ASN1_PC_PRIMITIVE = 0x0,
    LTC_ASN1_PC_CONSTRUCTED = 0x1,
} ltc_asn1_pc;

/** A LTC ASN.1 list type */
typedef struct ltc_asn1_list_ {
    /** The LTC ASN.1 enumerated type identifier */
    ltc_asn1_type type;
    /** The data to encode or place for decoding */
    void         *data;
    /** The size of the input or resulting output */
    unsigned long size;
    /** The used flag
    * 1. This is used by the CHOICE ASN.1 type to indicate which choice was made
    * 2. This is used by the ASN.1 decoder to indicate if an element is used
    * 3. This is used by the flexi-decoder to indicate the first byte of the identifier */
    int           used;
    /** Flag used to indicate optional items in ASN.1 sequences */
    int           optional;
    /** ASN.1 identifier */
    ltc_asn1_class klass;
    ltc_asn1_pc    pc;
    ulong64        tag;
    /** prev/next entry in the list */
    struct ltc_asn1_list_ *prev, *next, *child, *parent;
} ltc_asn1_list;


#define LTC_SET_ASN1(list, index, Type, Data, Size)  \
   do {                                              \
      int LTC_MACRO_temp            = (index);       \
      ltc_asn1_list *LTC_MACRO_list = (list);        \
      LTC_MACRO_list[LTC_MACRO_temp].type = (Type);  \
      LTC_MACRO_list[LTC_MACRO_temp].data = (void*)(Data);  \
      LTC_MACRO_list[LTC_MACRO_temp].size = (Size);  \
      LTC_MACRO_list[LTC_MACRO_temp].used = 0;       \
   } while (0)

/* SEQUENCE */
int der_encode_sequence_ex(const ltc_asn1_list *list, unsigned long inlen, unsigned char *out,
    unsigned long *outlen, int type_of);
int der_decode_sequence_ex(const unsigned char *in, unsigned long inlen, ltc_asn1_list *list,
    unsigned long outlen, unsigned int ordered);
int der_length_sequence(const ltc_asn1_list *list, unsigned long inlen, unsigned long *outlen);

#define der_encode_sequence(list, inlen, out, outlen) \
    der_encode_sequence_ex(list, inlen, out, outlen, LTC_ASN1_SEQUENCE)
#define der_decode_sequence(in, inlen, list, outlen) der_decode_sequence_ex(in, inlen, list, outlen, 1)

/* VA list handy helpers with triplets of <type, size, data> */
int der_encode_sequence_multi(unsigned char *out, unsigned long *outlen, ...);
int der_decode_sequence_multi(const unsigned char *in, unsigned long inlen, ...);

/* INTEGER */
int der_encode_integer(void *num, unsigned char *out, unsigned long *outlen);
int der_decode_integer(const unsigned char *in, unsigned long inlen, void *num);
int der_length_integer(void *num, unsigned long *len);

/* INTEGER -- handy for 0..2^32-1 values */
int der_decode_short_integer(const unsigned char *in, unsigned long inlen, unsigned long *num);
int der_encode_short_integer(unsigned long num, unsigned char *out, unsigned long *outlen);
int der_length_short_integer(unsigned long num, unsigned long *outlen);

/* BIT STRING */
int der_encode_raw_bit_string(const unsigned char *in, unsigned long inlen, unsigned char *out,
    unsigned long *outlen);
int der_decode_raw_bit_string(const unsigned char *in, unsigned long inlen, unsigned char *out,
    unsigned long *outlen);
int der_length_bit_string(unsigned long nbits, unsigned long *outlen);

/* OBJECT IDENTIFIER */
int der_encode_object_identifier(const unsigned long *words, unsigned long nwords, unsigned char *out,
    unsigned long *outlen);
int der_decode_object_identifier(const unsigned char *in, unsigned long inlen, unsigned long *words,
    unsigned long *outlen);
int der_length_object_identifier(const unsigned long *words, unsigned long nwords, unsigned long *outlen);
