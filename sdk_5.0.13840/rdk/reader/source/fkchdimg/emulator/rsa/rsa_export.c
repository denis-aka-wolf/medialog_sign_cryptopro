/* LibTomCrypt, modular cryptographic library -- Tom St Denis
*
* LibTomCrypt is a library that provides various cryptographic
* algorithms in a highly modular and flexible manner.
*
* The library is free for all purposes without any express
* guarantee it works.
*/
//#include "tomcrypt_private.h"
#include "tomcrypt.h"
#include <stdarg.h>

/**
@file rsa_export.c
Export RSA PKCS keys, Tom St Denis
*/

/**
Encode the ASN.1 length field
@param len      The length to encode
@param out      Where to write the length field to
@param outlen   [in/out] The size of out available/written
@return CRYPT_OK if successful
*/
static int der_encode_asn1_length(unsigned long len, unsigned char *out, unsigned long *outlen)
{
    unsigned long x, y;
    LTC_ARGCHK(outlen != NULL);
    x = len;
    y = 0;
    while (x != 0) {
	y++;
	x >>= 8;
    }
    if (y == 0) {
	return CRYPT_PK_ASN1_ERROR;
    }
    if (out == NULL) {
	if (len < 128) {
	    x = y;
	}
	else {
	    x = y + 1;
	}
    }
    else {
	if (*outlen < y) {
	    return CRYPT_BUFFER_OVERFLOW;
	}
	if (len < 128) {
	    out[x++] = (unsigned char)len;
	}
	else if (len <= 0xffUL) {
	    out[x++] = 0x81;
	    out[x++] = (unsigned char)len;
	}
	else if (len <= 0xffffUL) {
	    out[x++] = 0x82;
	    out[x++] = (unsigned char)((len >> 8UL) & 255);
	    out[x++] = (unsigned char)(len & 255);
	}
	else {
	    out[x++] = 0x83;
	    out[x++] = (unsigned char)((len >> 16UL) & 255);
	    out[x++] = (unsigned char)((len >> 8UL) & 255);
	    out[x++] = (unsigned char)(len & 255);
	}
    }
    *outlen = x;
    return CRYPT_OK;
}

/**
Determine the length required to encode len in the ASN.1 length field
@param len      The length to encode
@param outlen   [out] The length that's required to store len
@return CRYPT_OK if successful
*/
static int der_length_asn1_length(unsigned long len, unsigned long *outlen)
{
    return der_encode_asn1_length(len, NULL, outlen);
}

/* Exports a positive bignum as DER format (upto 2^32 bytes in size) */
/**
Store a mp_int integer
@param num      The first mp_int to encode
@param out      [out] The destination for the DER encoded integers
@param outlen   [in/out] The max size and resulting size of the DER encoded integers
@return CRYPT_OK if successful
*/
int der_encode_integer(void *num, unsigned char *out, unsigned long *outlen)
{
    unsigned long tmplen, y, len;
    int           err, leading_zero;
    LTC_ARGCHK(num != NULL);
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* find out how big this will be */
    if ((err = der_length_integer(num, &tmplen)) != CRYPT_OK) {
	return err;
    }
    if (*outlen < tmplen) {
	*outlen = tmplen;
	return CRYPT_BUFFER_OVERFLOW;
    }
    if (mp_cmp_d(num, 0) != LTC_MP_LT) {
	/* we only need a leading zero if the msb of the first byte is one */
	if ((mp_count_bits(num) & 7) == 0 || mp_iszero(num) == LTC_MP_YES) {
	    leading_zero = 1;
	}
	else {
	    leading_zero = 0;
	}

	/* get length of num in bytes (plus 1 since we force the msbyte to zero) */
	y = mp_unsigned_bin_size(num) + leading_zero;
    }
    else {
	leading_zero = 0;
	y = mp_count_bits(num);
	y = y + (8 - (y & 7));
	y = y >> 3;
	if (((mp_cnt_lsb(num) + 1) == mp_count_bits(num)) && ((mp_count_bits(num) & 7) == 0)) --y;
    }

    /* now store initial data */
    *out++ = 0x02;
    len = *outlen - 1;
    if ((err = der_encode_asn1_length(y, out, &len)) != CRYPT_OK) {
	return err;
    }
    out += (size_t)len;
    /* now store msbyte of zero if num is non-zero */
    if (leading_zero) {
	*out++ = 0x00;
    }
    /* if it's not zero store it as big endian */
    if (mp_cmp_d(num, 0) == LTC_MP_GT) {
	/* now store the mpint */
	if ((err = mp_to_unsigned_bin(num, out)) != CRYPT_OK) {
	    return err;
	}
    }
    else if (mp_iszero(num) != LTC_MP_YES) {
	void *tmp;
	/* negative */
	if (mp_init(&tmp) != CRYPT_OK) {
	    return CRYPT_MEM;
	}
	/* 2^roundup and subtract */
	y = mp_count_bits(num);
	y = y + (8 - (y & 7));
	if (((mp_cnt_lsb(num) + 1) == mp_count_bits(num)) && ((mp_count_bits(num) & 7) == 0)) y -= 8;
	if (mp_2expt(tmp, y) != CRYPT_OK || mp_add(tmp, num, tmp) != CRYPT_OK) {
	    mp_clear(tmp);
	    return CRYPT_MEM;
	}
	if ((err = mp_to_unsigned_bin(tmp, out)) != CRYPT_OK) {
	    mp_clear(tmp);
	    return err;
	}
	mp_clear(tmp);
    }
    /* we good */
    *outlen = tmplen;
    return CRYPT_OK;
}

/**
Gets length of DER encoding of num
@param num    The int to get the size of
@param outlen [out] The length of the DER encoding for the given integer
@return CRYPT_OK if successful
*/
int der_length_integer(void *num, unsigned long *outlen)
{
    unsigned long z, len;
    int           leading_zero, err;
    LTC_ARGCHK(num != NULL);
    LTC_ARGCHK(outlen != NULL);
    if (mp_cmp_d(num, 0) != LTC_MP_LT) {
	/* positive */
	/* we only need a leading zero if the msb of the first byte is one */
	if ((mp_count_bits(num) & 7) == 0 || mp_iszero(num) == LTC_MP_YES) {
	    leading_zero = 1;
	}
	else {
	    leading_zero = 0;
	}
	/* size for bignum */
	len = leading_zero + mp_unsigned_bin_size(num);
    }
    else {
	/* it's negative */
	/* find power of 2 that is a multiple of eight and greater than count bits */
	z = mp_count_bits(num);
	z = z + (8 - (z & 7));
	if (((mp_cnt_lsb(num) + 1) == mp_count_bits(num)) && ((mp_count_bits(num) & 7) == 0)) --z;
	len = z >> 3;
    }
    if ((err = der_length_asn1_length(len, &z)) != CRYPT_OK) {
	return err;
    }
    *outlen = 1 + z + len;
    return CRYPT_OK;
}

/**
Store a short integer in the range (0,2^32-1)
@param num      The integer to encode
@param out      [out] The destination for the DER encoded integers
@param outlen   [in/out] The max size and resulting size of the DER encoded integers
@return CRYPT_OK if successful
*/
int der_encode_short_integer(unsigned long num, unsigned char *out, unsigned long *outlen)
{
    unsigned long len, x, y, z;
    int           err;
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* force to 32 bits */
    num &= 0xFFFFFFFFUL; //-V112
    /* find out how big this will be */
    if ((err = der_length_short_integer(num, &len)) != CRYPT_OK) {
	return err;
    }
    if (*outlen < len) {
	*outlen = len;
	return CRYPT_BUFFER_OVERFLOW;
    }
    /* get len of output */
    z = 0;
    y = num;
    while (y) {
	++z;
	y >>= 8;
    }
    /* handle zero */
    if (z == 0) {
	z = 1;
    }
    /* see if msb is set */
    z += (num&(1UL << ((z << 3) - 1))) ? 1 : 0;
    /* adjust the number so the msB is non-zero */
    for (x = 0; (z <= 4) && (x < (4 - z)); x++) { //-V112
	num <<= 8;
    }
    /* store header */
    x = 0;
    out[x++] = 0x02;
    out[x++] = (unsigned char)z;

    /* if 31st bit is set output a leading zero and decrement count */
    if (z == 5) {
	out[x++] = 0;
	--z;
    }
    /* store values */
    for (y = 0; y < z; y++) {
	out[x++] = (unsigned char)((num >> 24) & 0xFF);
	num <<= 8;
    }
    /* we good */
    *outlen = x;
    return CRYPT_OK;
}

/**
Gets length of DER encoding of num
@param num	    The integer to get the size of
@param outlen [out] The length of the DER encoding for the given integer
@return CRYPT_OK if successful
*/
int der_length_short_integer(unsigned long num, unsigned long *outlen)
{
    unsigned long z, y;
    int err;
    LTC_ARGCHK(outlen != NULL);
    /* force to 32 bits */
    num &= 0xFFFFFFFFUL; //-V112
    /* get the number of bytes */
    z = 0;
    y = num;
    while (y) {
	++z;
	y >>= 8;
    }
    /* handle zero */
    if (z == 0) {
	z = 1;
    }
    else if ((num&(1UL << ((z << 3) - 1))) != 0) {
	/* in case msb is set */
	++z;
    }
    if ((err = der_length_asn1_length(z, &y)) != CRYPT_OK) {
	return err;
    }
    *outlen = 1 + y + z;
    return CRYPT_OK;
}

#define getbit(n, k) (((n) & ( 1 << (k) )) >> (k))
/**
Store a BIT STRING
@param in       The array of bits to store (8 per char)
@param inlen    The number of bits to store
@param out      [out] The destination for the DER encoded BIT STRING
@param outlen   [in/out] The max size and resulting size of the DER BIT STRING
@return CRYPT_OK if successful
*/
int der_encode_raw_bit_string(const unsigned char *in, unsigned long inlen, unsigned char *out,
    unsigned long *outlen)
{
    unsigned long len, x, y;
    unsigned char buf;
    int           err;
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* avoid overflows */
    if ((err = der_length_bit_string(inlen, &len)) != CRYPT_OK) {
	return err;
    }
    if (len > *outlen) {
	*outlen = len;
	return CRYPT_BUFFER_OVERFLOW;
    }
    /* store header (include bit padding count in length) */
    x = 0;
    y = ((inlen + 7) >> 3) + 1;
    out[x++] = 0x03;
    len = *outlen - x;
    if ((err = der_encode_asn1_length(y, out + x, &len)) != CRYPT_OK) {
	return err;
    }
    x += len;
    /* store number of zero padding bits */
    out[x++] = (unsigned char)((8 - inlen) & 7);
    /* store the bits in big endian format */
    for (y = buf = 0; y < inlen; y++) {
	buf |= (getbit(in[y / 8], 7 - y % 8) ? 1 : 0) << (7 - (y & 7));
	if ((y & 7) == 7) {
	    out[x++] = buf;
	    buf = 0;
	}
    }
    /* store last byte */
    if (inlen & 7) {
	out[x++] = buf;
    }
    *outlen = x;
    return CRYPT_OK;
}

/**
Gets length of DER encoding of BIT STRING
@param nbits The number of bits in the string to encode
@param outlen [out] The length of the DER encoding for the given string
@return CRYPT_OK if successful
*/
int der_length_bit_string(unsigned long nbits, unsigned long *outlen)
{
    unsigned long nbytes, x;
    int err;
    LTC_ARGCHK(outlen != NULL);
    /* get the number of the bytes */
    nbytes = (nbits >> 3) + ((nbits & 7) ? 1 : 0) + 1;
    if ((err = der_length_asn1_length(nbytes, &x)) != CRYPT_OK) {
	return err;
    }
    *outlen = 1 + x + nbytes;
    return CRYPT_OK;
}

static unsigned long der_object_identifier_bits(unsigned long x)
{
    unsigned long c;
    x &= 0xFFFFFFFF; //-V112
    c = 0;
    while (x) {
	++c;
	x >>= 1;
    }
    return c;
}

/**
Encode an OID
@param words   The words to encode (upto 32-bits each)
@param nwords  The number of words in the OID
@param out     [out] Destination of OID data
@param outlen  [in/out] The max and resulting size of the OID
@return CRYPT_OK if successful
*/
int der_encode_object_identifier(const unsigned long *words, unsigned long nwords, unsigned char *out,
    unsigned long *outlen)
{
    unsigned long i, x, y, z, t, mask, wordbuf;
    int           err;
    LTC_ARGCHK(words != NULL);
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* check length */
    if ((err = der_length_object_identifier(words, nwords, &x)) != CRYPT_OK) {
	return err;
    }
    if (x > *outlen) {
	*outlen = x;
	return CRYPT_BUFFER_OVERFLOW;
    }
    /* compute length to store OID data */
    z = 0;
    wordbuf = words[0] * 40 + words[1];
    for (y = 1; y < nwords; y++) {
	t = der_object_identifier_bits(wordbuf);
	z += t / 7 + ((t % 7) ? 1 : 0) + (wordbuf == 0 ? 1 : 0);
	if (y < nwords - 1) {
	    wordbuf = words[y + 1];
	}
    }
    /* store header + length */
    x = 0;
    out[x++] = 0x06;
    y = *outlen - x;
    if ((err = der_encode_asn1_length(z, out + x, &y)) != CRYPT_OK) {
	return err;
    }
    x += y;
    /* store first byte */
    wordbuf = words[0] * 40 + words[1];
    for (i = 1; i < nwords; i++) {
	/* store 7 bit words in little endian */
	t = wordbuf & 0xFFFFFFFF; //-V112
	if (t) {
	    y = x;
	    mask = 0;
	    while (t) {
		out[x++] = (unsigned char)((t & 0x7F) | mask);
		t >>= 7;
		mask |= 0x80;  /* upper bit is set on all but the last byte */
	    }
	    /* now swap bytes y...x-1 */
	    z = x - 1;
	    while (y < z) {
		t = out[y]; out[y] = out[z]; out[z] = (unsigned char)t;
		++y;
		--z;
	    }
	}
	else {
	    /* zero word */
	    out[x++] = 0x00;
	}

	if (i < nwords - 1) {
	    wordbuf = words[i + 1];
	}
    }
    *outlen = x;
    return CRYPT_OK;
}

/**
Gets length of DER encoding of Object Identifier
@param nwords   The number of OID words
@param words    The actual OID words to get the size of
@param outlen   [out] The length of the DER encoding for the given string
@return CRYPT_OK if successful
*/
int der_length_object_identifier(const unsigned long *words, unsigned long nwords, unsigned long *outlen)
{
    unsigned long y, z, t, wordbuf;
    LTC_ARGCHK(words != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* must be >= 2 words */
    if (nwords < 2) {
	return CRYPT_INVALID_ARG;
    }
    /* word1 = 0,1,2 and word2 0..39 */
    if (words[0] > 2 || (words[0] < 2 && words[1] > 39)) {
	return CRYPT_INVALID_ARG;
    }
    /* leading word is the first two */
    z = 0;
    wordbuf = words[0] * 40 + words[1];
    for (y = 1; y < nwords; y++) {
	t = der_object_identifier_bits(wordbuf);
	z += t / 7 + ((t % 7) ? 1 : 0) + (wordbuf == 0 ? 1 : 0);
	if (y < nwords - 1) {
	    /* grab next word */
	    wordbuf = words[y + 1];
	}
    }
    /* now depending on the length our length encoding changes */
    if (z < 128) {
	z += 2;
    }
    else if (z < 256) {
	z += 3;
    }
    else if (z < 65536UL) {
	z += 4; //-V112
    }
    else {
	return CRYPT_INVALID_ARG;
    }
    *outlen = z;
    return CRYPT_OK;
}

static int der_length_sequence_ex(const ltc_asn1_list *list, unsigned long inlen, unsigned long *outlen,
    unsigned long *payloadlen)
{
    int           err;
    ltc_asn1_type type;
    unsigned long size, x, y, i;
    void          *data;
    LTC_ARGCHK(list != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* get size of output that will be required */
    y = 0;
    for (i = 0; i < inlen; i++) {
	type = list[i].type;
	size = list[i].size;
	data = list[i].data;
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	/* some items may be optional during import */
	if (!list[i].used && list[i].optional) continue;
	switch (type) {
	case LTC_ASN1_INTEGER:
	    if ((err = der_length_integer(data, &x)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    y += x;
	    break;
	case LTC_ASN1_SHORT_INTEGER:
	    if ((err = der_length_short_integer(*((unsigned long *)data), &x)) != CRYPT_OK) { //-V206
		goto LBL_ERR;
	    }
	    y += x;
	    break;
	case LTC_ASN1_RAW_BIT_STRING:
	    if ((err = der_length_bit_string(size, &x)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    y += x;
	    break;
	case LTC_ASN1_NULL:
	    y += 2;
	    break;
	case LTC_ASN1_OBJECT_IDENTIFIER:
	    if ((err = der_length_object_identifier(data, size, &x)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    y += x;
	    break;
	case LTC_ASN1_SEQUENCE:
	    if ((err = der_length_sequence(data, size, &x)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    y += x;
	    break;
	case LTC_ASN1_EOL:
	    err = CRYPT_INVALID_ARG;
	    goto LBL_ERR;
	}
    }
    if ((err = der_length_asn1_length(y, &x)) != CRYPT_OK) {
	goto LBL_ERR;
    }
    if (payloadlen != NULL) {
	*payloadlen = y;
    }
    /* store size */
    *outlen = y + x + 1;
LBL_ERR:
    return err;
}

/**
Encode a SEQUENCE
@param list      The list of items to encode
@param inlen     The number of items in the list
@param out       [out] The destination
@param outlen    [in/out] The size of the output
@param type_of   LTC_ASN1_SEQUENCE or LTC_ASN1_SET/LTC_ASN1_SETOF
@return CRYPT_OK on success
*/
int der_encode_sequence_ex(const ltc_asn1_list *list, unsigned long inlen, unsigned char *out,
    unsigned long *outlen, int type_of)
{
    int           err;
    ltc_asn1_type type;
    unsigned long size, x, y, z, i;
    void          *data;
    LTC_ARGCHK(list != NULL);
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* get size of output that will be required */
    y = 0; z = 0;
    if ((err = der_length_sequence_ex(list, inlen, &y, &z)) != CRYPT_OK) return CRYPT_INVALID_ARG;
    /* too big ? */
    if (*outlen < y) {
	*outlen = y;
	err = CRYPT_BUFFER_OVERFLOW;
	goto LBL_ERR;
    }
    /* store header */
    x = 0;
    out[x++] = (type_of == LTC_ASN1_SEQUENCE) ? 0x30 : 0x31;
    y = *outlen - x;
    if ((err = der_encode_asn1_length(z, &out[x], &y)) != CRYPT_OK) {
	goto LBL_ERR;
    }
    x += y;
    /* store data */
    *outlen -= x;
    for (i = 0; i < inlen; i++) {
	type = list[i].type;
	size = list[i].size;
	data = list[i].data;
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	    z = *outlen;
	    if ((err = der_encode_integer(data, out + x, &z)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    break;
	case LTC_ASN1_SHORT_INTEGER:
	    z = *outlen;
	    if ((err = der_encode_short_integer(*((unsigned long*)data), out + x, &z)) != CRYPT_OK) { //-V206
		goto LBL_ERR;
	    }
	    break;
	case LTC_ASN1_RAW_BIT_STRING:
	    z = *outlen;
	    if ((err = der_encode_raw_bit_string(data, size, out + x, &z)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    break;
	case LTC_ASN1_NULL:
	    out[x] = 0x05;
	    out[x + 1] = 0x00;
	    z = 2;
	    break;
	case LTC_ASN1_OBJECT_IDENTIFIER:
	    z = *outlen;
	    if ((err = der_encode_object_identifier(data, size, out + x, &z)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    break;
	case LTC_ASN1_SEQUENCE:
	    z = *outlen;
	    if ((err = der_encode_sequence_ex(data, size, out + x, &z, type)) != CRYPT_OK) {
		goto LBL_ERR;
	    }
	    break;
	case LTC_ASN1_EOL:
	    err = CRYPT_INVALID_ARG;
	    goto LBL_ERR;
	}
	x += z;
	*outlen -= z;
    }
    *outlen = x;
    err = CRYPT_OK;
LBL_ERR:
    return err;
}

/**
Get the length of a DER sequence
@param list   The sequences of items in the SEQUENCE
@param inlen  The number of items
@param outlen [out] The length required in octets to store it
@return CRYPT_OK on success
*/
int der_length_sequence(const ltc_asn1_list *list, unsigned long inlen, unsigned long *outlen)
{
    return der_length_sequence_ex(list, inlen, outlen, NULL);
}

/**
Encode a SEQUENCE type using a VA list
@param out    [out] Destination for data
@param outlen [in/out] Length of buffer and resulting length of output
@remark <...> is of the form <type, size, data> (int, unsigned long, void*)
@return CRYPT_OK on success
*/
int der_encode_sequence_multi(unsigned char *out, unsigned long *outlen, ...)
{
    int           err;
    ltc_asn1_type type;
    unsigned long size, x;
    void          *data;
    va_list       args;
    ltc_asn1_list *list;
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* get size of output that will be required */
    va_start(args, outlen);
    x = 0;
    for (;;) {
	type = (ltc_asn1_type)va_arg(args, int);
	size = va_arg(args, unsigned long);
	data = va_arg(args, void*);
	LTC_UNUSED_PARAM(size);
	LTC_UNUSED_PARAM(data);
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	case LTC_ASN1_SHORT_INTEGER:
	case LTC_ASN1_NULL:
	case LTC_ASN1_OBJECT_IDENTIFIER:
	case LTC_ASN1_SEQUENCE:
	case LTC_ASN1_RAW_BIT_STRING:
	    ++x;
	    break;
	case LTC_ASN1_EOL:
	    va_end(args);
	    return CRYPT_INVALID_ARG;
	}
    }
    va_end(args);
    /* allocate structure for x elements */
    if (x == 0) {
	return CRYPT_NOP;
    }
    list = XCALLOC(x, sizeof(*list));
    if (list == NULL) {
	return CRYPT_MEM;
    }
    /* fill in the structure */
    va_start(args, outlen);
    x = 0;
    for (;;) {
	type = (ltc_asn1_type)va_arg(args, int);
	size = va_arg(args, unsigned long);
	data = va_arg(args, void*);
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	case LTC_ASN1_SHORT_INTEGER:
	case LTC_ASN1_NULL:
	case LTC_ASN1_OBJECT_IDENTIFIER:
	case LTC_ASN1_SEQUENCE:
	case LTC_ASN1_RAW_BIT_STRING:
	    LTC_SET_ASN1(list, x++, type, data, size);
	    break;
	case LTC_ASN1_EOL:
	    va_end(args);
	    err = CRYPT_INVALID_ARG;
	    goto LBL_ERR;
	}
    }
    va_end(args);
    err = der_encode_sequence(list, x, out, outlen);
LBL_ERR:
    XFREE(list);
    return err;
}

/**
Decode the ASN.1 Length field
@param in       Where to read the length field from
@param inlen    [in/out] The size of in available/read
@param outlen   [out] The decoded ASN.1 length
@return CRYPT_OK if successful
*/
static int der_decode_asn1_length(const unsigned char *in, unsigned long *inlen, unsigned long *outlen)
{
    unsigned long real_len, decoded_len, offset, i;
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(inlen != NULL);
    if (*inlen < 1) {
	return CRYPT_BUFFER_OVERFLOW;
    }
    real_len = in[0];
    if (real_len < 128) {
	decoded_len = real_len;
	offset = 1;
    }
    else {
	real_len &= 0x7F;
	if (real_len == 0) {
	    return CRYPT_PK_ASN1_ERROR;
	}
	if (real_len > sizeof(decoded_len)) {
	    return CRYPT_OVERFLOW;
	}
	if (real_len > (*inlen - 1)) {
	    return CRYPT_BUFFER_OVERFLOW;
	}
	decoded_len = 0;
	offset = 1 + real_len;
	for (i = 0; i < real_len; i++) {
	    decoded_len = (decoded_len << 8) | in[1 + i];
	}
    }
    if (outlen != NULL) *outlen = decoded_len;
    if (decoded_len > (*inlen - offset)) return CRYPT_OVERFLOW;
    *inlen = offset;
    return CRYPT_OK;
}

/**
Read a mp_int integer
@param in       The DER encoded data
@param inlen    Size of DER encoded data
@param num      The first mp_int to decode
@return CRYPT_OK if successful
*/
int der_decode_integer(const unsigned char *in, unsigned long inlen, void *num)
{
    unsigned long x, y;
    int           err;
    LTC_ARGCHK(num != NULL);
    LTC_ARGCHK(in != NULL);
    /* min DER INTEGER is 0x02 01 00 == 0 */
    if (inlen < (1 + 1 + 1)) {
	return CRYPT_INVALID_PACKET;
    }
    /* ok expect 0x02 when we AND with 0001 1111 [1F] */
    x = 0;
    if ((in[x++] & 0x1F) != 0x02) {
	return CRYPT_INVALID_PACKET;
    }
    /* get the length of the data */
    inlen -= x;
    if ((err = der_decode_asn1_length(in + x, &inlen, &y)) != CRYPT_OK) {
	return err;
    }
    x += inlen;
    if ((err = mp_read_unsigned_bin(num, (unsigned char *)in + x, y)) != CRYPT_OK) {
	return err;
    }
    /* see if it's negative */
    if (in[x] & 0x80) {
	void *tmp;
	if (mp_init(&tmp) != CRYPT_OK) {
	    return CRYPT_MEM;
	}
	if (mp_2expt(tmp, mp_count_bits(num)) != CRYPT_OK || mp_sub(num, tmp, num) != CRYPT_OK) {
	    mp_clear(tmp);
	    return CRYPT_MEM;
	}
	mp_clear(tmp);
    }
    return CRYPT_OK;
}

/**
Read a short integer
@param in       The DER encoded data
@param inlen    Size of data
@param num      [out] The integer to decode
@return CRYPT_OK if successful
*/
int der_decode_short_integer(const unsigned char *in, unsigned long inlen, unsigned long *num)
{
    unsigned long len, x, y;
    LTC_ARGCHK(num != NULL);
    LTC_ARGCHK(in != NULL);
    /* check length */
    if (inlen < 2) {
	return CRYPT_INVALID_PACKET;
    }
    /* check header */
    x = 0;
    if ((in[x++] & 0x1F) != 0x02) {
	return CRYPT_INVALID_PACKET;
    }
    /* get the packet len */
    len = in[x++];
    if (x + len > inlen) {
	return CRYPT_INVALID_PACKET;
    }
    /* read number */
    y = 0;
    while (len--) {
	y = (y << 8) | (unsigned long)in[x++];
    }
    *num = y;
    return CRYPT_OK;
}

#define SETBIT(v, n)    (v=((unsigned char)(v) | (1U << (unsigned char)(n))))
#define CLRBIT(v, n)    (v=((unsigned char)(v) & ~(1U << (unsigned char)(n))))
/**
Store a BIT STRING
@param in      The DER encoded BIT STRING
@param inlen   The size of the DER BIT STRING
@param out     [out] The array of bits stored (8 per char)
@param outlen  [in/out] The number of bits stored
@return CRYPT_OK if successful
*/
int der_decode_raw_bit_string(const unsigned char *in, unsigned long inlen, unsigned char *out,
    unsigned long *outlen)
{
    unsigned long dlen, blen, x, y;
    int err;
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* packet must be at least 4 bytes */
    if (inlen < 4) { //-V112
	return CRYPT_INVALID_ARG;
    }
    /* check for 0x03 */
    if ((in[0] & 0x1F) != 0x03) {
	return CRYPT_INVALID_PACKET;
    }
    /* offset in the data */
    x = 1;
    /* get the length of the data */
    y = inlen - 1;
    if ((err = der_decode_asn1_length(in + x, &y, &dlen)) != CRYPT_OK) {
	return err;
    }
    x += y;
    /* is the data len too long or too short? */
    if ((dlen == 0) || (x > inlen) || (dlen > (inlen - x))) {
	return CRYPT_INVALID_PACKET;
    }
    /* get padding count */
    blen = ((dlen - 1) << 3) - (in[x++] & 7);
    /* too many bits? */
    if (blen > *outlen) {
	*outlen = blen;
	return CRYPT_BUFFER_OVERFLOW;
    }
    /* decode/store the bits */
    for (y = 0; y < blen; y++) {
	if (in[x] & (1 << (7 - (y & 7)))) {
	    SETBIT(out[y / 8], 7 - (y % 8));
	}
	else {
	    CLRBIT(out[y / 8], 7 - (y % 8));
	}
	if ((y & 7) == 7) {
	    ++x;
	}
    }
    /* we done */
    *outlen = blen;
    return CRYPT_OK;
}

/**
Decode OID data and store the array of integers in words
@param in      The OID DER encoded data
@param inlen   The length of the OID data
@param words   [out] The destination of the OID words
@param outlen  [in/out] The number of OID words
@return CRYPT_OK if successful
*/
int der_decode_object_identifier(const unsigned char *in, unsigned long inlen, unsigned long *words,
    unsigned long *outlen)
{
    unsigned long x, y, t, len;
    int err;
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(words != NULL);
    LTC_ARGCHK(outlen != NULL);
    /* header is at least 3 bytes */
    if (inlen < 3) {
	return CRYPT_INVALID_PACKET;
    }
    /* must be room for at least two words */
    if (*outlen < 2) {
	*outlen = 2;
	return CRYPT_BUFFER_OVERFLOW;
    }
    /* decode the packet header */
    x = 0;
    if ((in[x++] & 0x1F) != 0x06) {
	return CRYPT_INVALID_PACKET;
    }
    /* get the length of the data */
    y = inlen - x;
    if ((err = der_decode_asn1_length(in + x, &y, &len)) != CRYPT_OK) {
	return err;
    }
    x += y;
    if ((len == 0) || (x > inlen) || (len > (inlen - x))) {
	return CRYPT_INVALID_PACKET;
    }
    /* decode words */
    y = 0;
    t = 0;
    while (len--) {
	t = (t << 7) | (in[x] & 0x7F);
	if (!(in[x++] & 0x80)) {
	    /* store t */
	    if (y >= *outlen) {
		y++;
	    }
	    else {
		if (y == 0) {
		    if (t <= 79) {
			words[0] = t / 40;
			words[1] = t % 40;
		    }
		    else {
			words[0] = 2;
			words[1] = t - 80;
		    }
		    y = 2;
		}
		else {
		    words[y++] = t;
		}
	    }
	    t = 0;
	}
    }
    if (y > *outlen) {
	err = CRYPT_BUFFER_OVERFLOW;
    }
    *outlen = y;
    return err;
}

/**
Extended-decode a Custom type
This function is used to decode custom types and sequences/sets
For custom types root is used
For sequences/sets list and outlen are used

@param in       The DER encoded input
@param inlen    The size of the input
@param list     The list of items to decode
@param outlen   The number of items in the list
@param flags    c.f. enum ltc_der_seq
@return CRYPT_OK on success
*/
static int der_decode_custom_type_ex(const unsigned char *in, unsigned long inlen, ltc_asn1_list *list,
    unsigned long outlen, unsigned int flags)
{
    int           err, seq_err, i, ordered;
    ltc_asn1_type type;
    unsigned long size, x, y, z, blksize;
    void          *data;
    LTC_ARGCHK(in != NULL);
    /* get blk size */
    if (inlen < 2) {
	return CRYPT_INVALID_PACKET;
    }
    x = 0;
    LTC_ARGCHK(list != NULL);
    /* sequence type? We allow 0x30 SEQUENCE and 0x31 SET since fundamentally they're the same structure */
    if (in[x] != 0x30 && in[x] != 0x31) {
	return CRYPT_INVALID_PACKET;
    }
    ++x;
    y = inlen - x;
    if ((err = der_decode_asn1_length(&in[x], &y, &blksize)) != CRYPT_OK) {
	return err;
    }
    x += y;
    /* would this blksize overflow? */
    if ((x > inlen) || (blksize > (inlen - x))) {
	return CRYPT_INVALID_PACKET;
    }
    /* mark all as unused */
    for (i = 0; i < (int)outlen; i++) {
	list[i].used = 0;
    }
    ordered = flags & LTC_DER_SEQ_ORDERED;
    /* ok read data */
    seq_err = CRYPT_OK;
    blksize += x;
    inlen -= x;
    for (i = 0; i < (int)outlen; i++) {
	z = 0;
	type = list[i].type;
	size = list[i].size;
	data = list[i].data;
	if (!ordered && list[i].used == 1) { continue; }
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	    z = inlen;
	    if ((err = der_decode_integer(in + x, z, data)) != CRYPT_OK) {
		if (!ordered || list[i].optional) { continue; }
		return err;
	    }
	    if ((err = der_length_integer(data, &z)) != CRYPT_OK) {
		return err;
	    }
	    break;
	case LTC_ASN1_SHORT_INTEGER:
	    z = inlen;
	    if ((err = der_decode_short_integer(in + x, z, data)) != CRYPT_OK) {
		if (!ordered || list[i].optional) { continue; }
		return err;
	    }
	    if ((err = der_length_short_integer(((unsigned long*)data)[0], &z)) != CRYPT_OK) { //-V206
		return err;
	    }
	    break;
	case LTC_ASN1_RAW_BIT_STRING:
	    z = inlen;
	    if ((err = der_decode_raw_bit_string(in + x, z, data, &size)) != CRYPT_OK) {
		if (!ordered || list[i].optional) { continue; }
		return err;
	    }
	    list[i].size = size;
	    if ((err = der_length_bit_string(size, &z)) != CRYPT_OK) {
		return err;
	    }
	    break;
	case LTC_ASN1_NULL:
	    if (inlen < 2 || in[x] != 0x05 || in[x + 1] != 0x00) {
		if (!ordered || list[i].optional) { continue; }
		err = CRYPT_INVALID_PACKET;
		return err;
	    }
	    z = 2;
	    break;
	case LTC_ASN1_OBJECT_IDENTIFIER:
	    z = inlen;
	    if ((err = der_decode_object_identifier(in + x, z, data, &size)) != CRYPT_OK) {
		if (!ordered || list[i].optional) { continue; }
		return err;
	    }
	    list[i].size = size;
	    if ((err = der_length_object_identifier(data, size, &z)) != CRYPT_OK) {
		return err;
	    }
	    break;
	case LTC_ASN1_SEQUENCE:
	    /* detect if we have the right type */
	    if ((in[x] & 0x3F) != 0x30) {
		err = CRYPT_INVALID_PACKET;
		return err;
	    }
	    z = inlen;
	    err = der_decode_sequence_ex(in + x, z, data, size, flags);
	    if (err == CRYPT_INPUT_TOO_LONG) {
		seq_err = CRYPT_INPUT_TOO_LONG;
		err = CRYPT_OK;
	    }
	    if (err != CRYPT_OK) {
		if (!ordered || list[i].optional) { continue; }
		return err;
	    }
	    if ((err = der_length_sequence(data, size, &z)) != CRYPT_OK) {
		return err;
	    }
	    break;
	case LTC_ASN1_EOL:
	    return CRYPT_INVALID_ARG;
	}
	x += z;
	inlen -= z;
	list[i].used = 1;
	if (!ordered) {
	    /* restart the decoder */
	    i = -1;
	}
    }
    for (i = 0; i < (int)outlen; i++) {
	if (list[i].used == 0 && list[i].optional == 0) {
	    return CRYPT_INVALID_PACKET;
	}
    }
    if (blksize == x && seq_err == CRYPT_OK && inlen == 0) {
	/* everything decoded and no errors in nested sequences */
	err = CRYPT_OK;
    }
    else if (blksize == x && seq_err == CRYPT_INPUT_TOO_LONG && inlen == 0) {
	/* a sequence reported too-long input, but now we've decoded everything */
	err = CRYPT_OK;
    }
    else if (blksize != x && ((flags & LTC_DER_SEQ_STRICT) == LTC_DER_SEQ_STRICT)) {
	err = CRYPT_INVALID_PACKET;
    }
    else {
	err = CRYPT_INPUT_TOO_LONG;
    }
    return err;
}

/**
Decode a SEQUENCE type using a VA list
@param in    Input buffer
@param inlen Length of input in octets
@param a1    Initialized argument list #1
@param a2    Initialized argument list #2 (copy of #1)
@param flags    c.f. enum ltc_der_seq
@return CRYPT_OK on success
*/
static int _der_decode_sequence_va(const unsigned char *in, unsigned long inlen, va_list a1, va_list a2,
    unsigned int flags)
{
    int           err;
    ltc_asn1_type type;
    unsigned long size, x;
    void          *data;
    ltc_asn1_list *list;
    LTC_ARGCHK(in != NULL);
    /* get size of output that will be required */
    x = 0;
    for (;;) {
	type = (ltc_asn1_type)va_arg(a1, int);
	size = va_arg(a1, unsigned long);
	data = va_arg(a1, void*);
	LTC_UNUSED_PARAM(size);
	LTC_UNUSED_PARAM(data);
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	case LTC_ASN1_SHORT_INTEGER:
	case LTC_ASN1_NULL:
	case LTC_ASN1_OBJECT_IDENTIFIER:
	case LTC_ASN1_SEQUENCE:
	case LTC_ASN1_RAW_BIT_STRING:
	    ++x;
	    break;
	case LTC_ASN1_EOL:
	    return CRYPT_INVALID_ARG;
	}
    }
    /* allocate structure for x elements */
    if (x == 0) {
	return CRYPT_NOP;
    }
    list = XCALLOC(x, sizeof(*list));
    if (list == NULL) {
	return CRYPT_MEM;
    }
    /* fill in the structure */
    x = 0;
    for (;;) {
	type = (ltc_asn1_type)va_arg(a2, int);
	size = va_arg(a2, unsigned long);
	data = va_arg(a2, void*);
	if (type == LTC_ASN1_EOL) {
	    break;
	}
	switch (type) {
	case LTC_ASN1_INTEGER:
	case LTC_ASN1_SHORT_INTEGER:
	case LTC_ASN1_NULL:
	case LTC_ASN1_OBJECT_IDENTIFIER:
	case LTC_ASN1_SEQUENCE:
	case LTC_ASN1_RAW_BIT_STRING:
	    LTC_SET_ASN1(list, x++, type, data, size);
	    break;
	    /* coverity[dead_error_line] */
	case LTC_ASN1_EOL:
	    break;
	}
    }
    err = der_decode_sequence_ex(in, inlen, list, x, flags);
    XFREE(list);
    return err;
}

/**
Decode a SEQUENCE
@param in       The DER encoded input
@param inlen    The size of the input
@param list     The list of items to decode
@param outlen   The number of items in the list
@param flags    c.f. enum ltc_der_seq
@return CRYPT_OK on success
*/
int der_decode_sequence_ex(const unsigned char *in, unsigned long inlen, ltc_asn1_list *list,
    unsigned long outlen, unsigned int flags)
{
    return der_decode_custom_type_ex(in, inlen, list, outlen, flags);
}

/**
Decode a SEQUENCE type using a VA list
@param in    Input buffer
@param inlen Length of input in octets
@remark <...> is of the form <type, size, data> (int, unsigned long, void*)
@return CRYPT_OK on success
*/
int der_decode_sequence_multi(const unsigned char *in, unsigned long inlen, ...)
{
    va_list       a1, a2;
    int err;
    LTC_ARGCHK(in != NULL);
    va_start(a1, inlen);
    va_start(a2, inlen);
    err = _der_decode_sequence_va(in, inlen, a1, a2, LTC_DER_SEQ_SEQUENCE | LTC_DER_SEQ_RELAXED);
    va_end(a2);
    va_end(a1);
    return err;
}

static const char* RSA_OID = "1.2.840.113549.1.1.1";
static int pk_oid_str_to_num(const char *OID, unsigned long *oid, unsigned long *oidlen)
{
    unsigned long i, j, limit, OID_len, oid_j;
    LTC_ARGCHK(oid != NULL);
    LTC_ARGCHK(oidlen != NULL);
    limit = *oidlen;
    *oidlen = 0; /* make sure that we return zero oidlen on error */
    for (i = 0; i < limit; i++) oid[i] = 0;
    if (OID == NULL) return CRYPT_OK;
    OID_len = (unsigned)strlen(OID);
    if (OID_len == 0) return CRYPT_OK;
    for (i = 0, j = 0; i < OID_len; i++) {
	if (OID[i] == '.') {
	    if (++j >= limit) continue;
	}
	else if ((OID[i] >= '0') && (OID[i] <= '9')) {
	    if (j >= limit) continue;
	    oid_j = oid[j];
	    oid[j] = oid[j] * 10 + (OID[i] - '0');
	    if (oid[j] < oid_j) return CRYPT_OVERFLOW;
	}
	else {
	    return CRYPT_ERROR;
	}
    }
    if (j == 0) return CRYPT_ERROR;
    if (j >= limit) {
	*oidlen = j;
	return CRYPT_BUFFER_OVERFLOW;
    }
    *oidlen = j + 1;
    return CRYPT_OK;
}

static int pk_oid_num_to_str(const unsigned long *oid, unsigned long oidlen, char *OID, unsigned long *outlen)
{
    int i;
    unsigned long j, k;
    char tmp[256] = { 0 };
    LTC_ARGCHK(oid != NULL);
    LTC_ARGCHK(OID != NULL);
    LTC_ARGCHK(outlen != NULL);
    for (i = oidlen - 1, k = 0; i >= 0; i--) {
	j = oid[i];
	if (j == 0) {
	    tmp[k] = '0';
	    if (++k >= sizeof(tmp)) return CRYPT_ERROR;
	}
	else {
	    while (j > 0) {
		tmp[k] = '0' + (j % 10);
		if (++k >= sizeof(tmp)) return CRYPT_ERROR;
		j /= 10;
	    }
	}
	if (i > 0) {
	    tmp[k] = '.';
	    if (++k >= sizeof(tmp)) return CRYPT_ERROR;
	}
    }
    if (*outlen < k + 1) {
	*outlen = k + 1;
	return CRYPT_BUFFER_OVERFLOW;
    }
    for (j = 0; j < k; j++) OID[j] = tmp[k - j - 1];
    OID[k] = '\0';
    *outlen = k; /* the length without terminating NUL byte */
    return CRYPT_OK;
}

/*
Compare an OID string to an array of `unsigned long`.
@return CRYPT_OK if equal
*/
static int pk_oid_cmp_with_ulong(const char *o1, const unsigned long *o2, unsigned long o2size)
{
    unsigned long i;
    char tmp[256] = { 0 };
    int err;
    if (o1 == NULL || o2 == NULL) return CRYPT_ERROR;
    i = sizeof(tmp);
    if ((err = pk_oid_num_to_str(o2, o2size, tmp, &i)) != CRYPT_OK) {
	return err;
    }
    if (XSTRCMP(o1, tmp) != 0) {
	return CRYPT_PK_INVALID_TYPE;
    }
    return CRYPT_OK;
}

/*
Compare an OID string to an OID element decoded from ASN.1.
@return CRYPT_OK if equal
*/
static int pk_oid_cmp_with_asn1(const char *o1, const ltc_asn1_list *o2)
{
    if (o1 == NULL || o2 == NULL) return CRYPT_ERROR;
    if (o2->type != LTC_ASN1_OBJECT_IDENTIFIER) return CRYPT_INVALID_ARG;
    return pk_oid_cmp_with_ulong(o1, o2->data, o2->size);
}

/* AlgorithmIdentifier := SEQUENCE {
*    algorithm OBJECT IDENTIFIER,
*    parameters ANY DEFINED BY algorithm
* }
*
* SubjectPublicKeyInfo := SEQUENCE {
*    algorithm AlgorithmIdentifier,
*    subjectPublicKey BIT STRING
* }
*/
/**
Encode a SubjectPublicKeyInfo
@param out           The output buffer
@param outlen        [in/out] Length of buffer and resulting length of output
@param algorithm             One out of the enum #public_key_algorithms
@param public_key            The buffer for the public key
@param public_key_len        The length of the public key buffer
@param parameters_type       The parameters' type out of the enum ltc_asn1_type
@param parameters            The parameters to include
@param parameters_len        The number of parameters to include
@return CRYPT_OK on success
*/
static int x509_encode_subject_public_key_info(unsigned char *out, unsigned long *outlen,
    const void* public_key, unsigned long public_key_len, ltc_asn1_type parameters_type,
    ltc_asn1_list* parameters, unsigned long parameters_len)
{
    int           err;
    ltc_asn1_list alg_id[2];
    unsigned long oid[16], oidlen;
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    oidlen = sizeof(oid) / sizeof(oid[0]);
    if ((err = pk_oid_str_to_num(RSA_OID, oid, &oidlen)) != CRYPT_OK) {
	return err;
    }
    LTC_SET_ASN1(alg_id, 0, LTC_ASN1_OBJECT_IDENTIFIER, oid, oidlen); //-V206
    LTC_SET_ASN1(alg_id, 1, parameters_type, parameters, parameters_len);
    return der_encode_sequence_multi(out, outlen,
	LTC_ASN1_SEQUENCE, sizeof(alg_id) / sizeof(alg_id[0]), alg_id,
	LTC_ASN1_RAW_BIT_STRING, public_key_len * 8U, public_key,
	LTC_ASN1_EOL, 0UL, NULL);
}

/* AlgorithmIdentifier := SEQUENCE {
*    algorithm OBJECT IDENTIFIER,
*    parameters ANY DEFINED BY algorithm
* }
*
* SubjectPublicKeyInfo := SEQUENCE {
*    algorithm AlgorithmIdentifier,
*    subjectPublicKey BIT STRING
* }
*/
/**
Decode a SubjectPublicKeyInfo
@param in      The input buffer
@param inlen   The length of the input buffer
@param algorithm             One out of the enum #public_key_algorithms
@param public_key            The buffer for the public key
@param public_key_len        [in/out] The length of the public key buffer and the written length
@param parameters_type       The parameters' type out of the enum ltc_asn1_type
@param parameters            The parameters to include
@param parameters_len        [in/out] The number of parameters to include
@return CRYPT_OK on success
*/
static int x509_decode_subject_public_key_info(const unsigned char *in, unsigned long inlen,
    void* public_key, unsigned long* public_key_len,
    ltc_asn1_type parameters_type, ltc_asn1_list* parameters, unsigned long *parameters_len)
{
    int err;
    unsigned long len, alg_id_num, tmplen;
    unsigned char *tmpbuf;
    unsigned long tmpoid[16];
    unsigned long *_parameters_len = NULL;
    ltc_asn1_list alg_id[2];
    ltc_asn1_list subject_pubkey[2];
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(inlen != 0);
    LTC_ARGCHK(public_key_len != NULL);
    if (parameters_type != LTC_ASN1_EOL) {
	if ((parameters == NULL) || (parameters_len == NULL)) {
	    tmplen = 0;
	    _parameters_len = &tmplen;
	}
	else {
	    _parameters_len = parameters_len;
	}
    }
    /* see if the OpenSSL DER format RSA public key will work */
    tmpbuf = XCALLOC(1, inlen);
    if (tmpbuf == NULL) {
	err = CRYPT_MEM;
	goto LBL_ERR;
    }
    /* this includes the internal hash ID and optional params (NULL in this case) */
    LTC_SET_ASN1(alg_id, 0, LTC_ASN1_OBJECT_IDENTIFIER, tmpoid, sizeof(tmpoid) / sizeof(tmpoid[0])); //-V206
    if (parameters_type == LTC_ASN1_EOL) {
	alg_id_num = 1;
    }
    else {
	LTC_SET_ASN1(alg_id, 1, parameters_type, parameters, *_parameters_len); //-V522
	alg_id_num = 2;
    }
    /* the actual format of the SSL DER key is odd, it stores a RSAPublicKey
    * in a **BIT** string ... so we have to extract it then proceed to convert bit to octet
    */
    LTC_SET_ASN1(subject_pubkey, 0, LTC_ASN1_SEQUENCE, alg_id, alg_id_num);
    LTC_SET_ASN1(subject_pubkey, 1, LTC_ASN1_RAW_BIT_STRING, tmpbuf, inlen * 8U);
    err = der_decode_sequence(in, inlen, subject_pubkey, 2UL);
    if (err != CRYPT_OK) {
	goto LBL_ERR;
    }
    if (parameters_type != LTC_ASN1_EOL) {
	*_parameters_len = alg_id[1].size;
    }
    if ((err = pk_oid_cmp_with_asn1(RSA_OID, &alg_id[0])) != CRYPT_OK) {
	/* OID mismatch */
	goto LBL_ERR;
    }
    len = subject_pubkey[1].size / 8;
    if (*public_key_len >= len) {
	XMEMCPY(public_key, subject_pubkey[1].data, len);
	*public_key_len = len;
    }
    else {
	*public_key_len = len;
	err = CRYPT_BUFFER_OVERFLOW;
	goto LBL_ERR;
    }
LBL_ERR:
    XFREE(tmpbuf);
    return err;
}

/**
This will export either an RSAPublicKey or RSAPrivateKey [defined in PKCS #1 v2.1]
@param out       [out] Destination of the packet
@param outlen    [in/out] The max size and resulting size of the packet
@param type      The type of exported key (PK_PRIVATE or PK_PUBLIC)
@param key       The RSA key to export
@return CRYPT_OK if successful
*/
int rsa_export(unsigned char *out, unsigned long *outlen, int type, const TRsaKey *tkey)
{
    unsigned long zero = 0;
    int err, std;
    LTC_ARGCHK(out != NULL);
    LTC_ARGCHK(outlen != NULL);
    LTC_ARGCHK(tkey != NULL);
    LTC_ARGCHK(tkey->inited != 0);
    const rsa_key *key = &(tkey->key);

    std = type & PK_STD;
    type &= ~PK_STD;
    if (type == PK_PRIVATE && key->type != PK_PRIVATE) {
	return CRYPT_PK_TYPE_MISMATCH;
    }
    if (type == PK_PRIVATE) {
	/* private key */
	/* output is
	Version, n, e, d, p, q, d mod (p-1), d mod (q - 1), 1/q mod p */
	return der_encode_sequence_multi(out, outlen,
	    LTC_ASN1_SHORT_INTEGER, 1UL, &zero,
	    LTC_ASN1_INTEGER, 1UL, key->N,
	    LTC_ASN1_INTEGER, 1UL, key->e,
	    LTC_ASN1_INTEGER, 1UL, key->d,
	    LTC_ASN1_INTEGER, 1UL, key->p,
	    LTC_ASN1_INTEGER, 1UL, key->q,
	    LTC_ASN1_INTEGER, 1UL, key->dP,
	    LTC_ASN1_INTEGER, 1UL, key->dQ,
	    LTC_ASN1_INTEGER, 1UL, key->qP,
	    LTC_ASN1_EOL, 0UL, NULL);
    }
    if (type == PK_PUBLIC) {
	/* public key */
	unsigned long tmplen = 0, *ptmplen;
	unsigned char* tmp = NULL;
	if (std) {
	    tmplen = (unsigned long)(mp_count_bits(key->N) / 8) * 2 + 8;
	    tmp = XMALLOC(tmplen);
	    ptmplen = &tmplen;
	    if (tmp == NULL) {
		return CRYPT_MEM;
	    }
	}
	else {
	    tmp = out;
	    ptmplen = outlen;
	}
	err = der_encode_sequence_multi(tmp, ptmplen,
	    LTC_ASN1_INTEGER, 1UL, key->N,
	    LTC_ASN1_INTEGER, 1UL, key->e,
	    LTC_ASN1_EOL, 0UL, NULL);
	if ((err != CRYPT_OK) || !std) {
	    goto finish;
	}
	err = x509_encode_subject_public_key_info(out, outlen, tmp, tmplen, LTC_ASN1_NULL, NULL, 0);
    finish:
	if (tmp != out) XFREE(tmp);
	return err;
    }
    return CRYPT_INVALID_ARG;
}

int rsa_import(const unsigned char *in, unsigned long inlen, TRsaKey *tkey)
{
    int           err;
    void         *zero;
    unsigned char *tmpbuf = NULL;
    unsigned long tmpbuf_len, len;
    LTC_ARGCHK(in != NULL);
    LTC_ARGCHK(tkey != NULL);
    LTC_ARGCHK(ltc_mp.name != NULL);
    rsa_key *key = &(tkey->key);
    tkey->inited = 0;
    /* init key */
    if ((err = mp_init_multi(&key->e, &key->d, &key->N, &key->dQ, &key->dP, &key->qP, &key->p, &key->q,
	NULL)) != CRYPT_OK) {
	return err;
    }
    /* see if the OpenSSL DER format RSA public key will work */
    tmpbuf_len = inlen;
    tmpbuf = XCALLOC(1, tmpbuf_len);
    if (tmpbuf == NULL) {
	err = CRYPT_MEM;
	goto LBL_ERR;
    }
    len = 0;
    err = x509_decode_subject_public_key_info(in, inlen,
	tmpbuf, &tmpbuf_len,
	LTC_ASN1_NULL, NULL, &len);
    if (err == CRYPT_OK) { /* SubjectPublicKeyInfo format */
			   /* now it should be SEQUENCE { INTEGER, INTEGER } */
	if ((err = der_decode_sequence_multi(tmpbuf, tmpbuf_len,
	    LTC_ASN1_INTEGER, 1UL, key->N,
	    LTC_ASN1_INTEGER, 1UL, key->e,
	    LTC_ASN1_EOL, 0UL, NULL)) != CRYPT_OK) {
	    goto LBL_ERR;
	}
	key->type = PK_PUBLIC;
	goto LBL_FREE;
    }
    /* not SSL public key, try to match against PKCS #1 standards */
    err = der_decode_sequence_multi(in, inlen, LTC_ASN1_INTEGER, 1UL, key->N, LTC_ASN1_EOL, 0UL, NULL);
    if (err != CRYPT_OK && err != CRYPT_INPUT_TOO_LONG) {
	goto LBL_ERR;
    }
    if (mp_cmp_d(key->N, 0) == LTC_MP_EQ) {
	if ((err = mp_init(&zero)) != CRYPT_OK) {
	    goto LBL_ERR;
	}
	/* it's a private key */
	if ((err = der_decode_sequence_multi(in, inlen,
	    LTC_ASN1_SHORT_INTEGER, 1UL, zero,
	    LTC_ASN1_INTEGER, 1UL, key->N,
	    LTC_ASN1_INTEGER, 1UL, key->e,
	    LTC_ASN1_INTEGER, 1UL, key->d,
	    LTC_ASN1_INTEGER, 1UL, key->p,
	    LTC_ASN1_INTEGER, 1UL, key->q,
	    LTC_ASN1_INTEGER, 1UL, key->dP,
	    LTC_ASN1_INTEGER, 1UL, key->dQ,
	    LTC_ASN1_INTEGER, 1UL, key->qP,
	    LTC_ASN1_EOL, 0UL, NULL)) != CRYPT_OK) {
	    mp_clear(zero);
	    goto LBL_ERR;
	}
	mp_clear(zero);
	key->type = PK_PRIVATE;
    }
    else if (mp_cmp_d(key->N, 1) == LTC_MP_EQ) {
	/* we don't support multi-prime RSA */
	err = CRYPT_PK_INVALID_TYPE;
	goto LBL_ERR;
    }
    else {
	/* it's a public key and we lack e */
	if ((err = der_decode_sequence_multi(in, inlen,
	    LTC_ASN1_INTEGER, 1UL, key->N,
	    LTC_ASN1_INTEGER, 1UL, key->e,
	    LTC_ASN1_EOL, 0UL, NULL)) != CRYPT_OK) {
	    goto LBL_ERR;
	}
	key->type = PK_PUBLIC;
    }
    tkey->inited = 1;
    goto LBL_FREE;

LBL_ERR:
    mp_clear_multi(key->d, key->e, key->N, key->dQ, key->dP, key->qP, key->p, key->q, NULL);
LBL_FREE:
    XFREE(tmpbuf);
    return err;
}

/* ref:         HEAD -> develop */
/* git commit:  a1f6312416ef6cd183ee62db58b640dc2d7ec1f4 */
/* commit time: 2019-09-04 13:44:47 +0200 */
