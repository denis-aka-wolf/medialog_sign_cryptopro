/* LibTomCrypt, modular cryptographic library -- Tom St Denis
 *
 * LibTomCrypt is a library that provides various cryptographic
 * algorithms in a highly modular and flexible manner.
 *
 * The library is free for all purposes without any express
 * guarantee it works.
 */

#define DESC_DEF_ONLY
#include "tomcrypt.h"
#include "mpi.h"

static const struct {
    int mpi_code, ltc_code;
} mpi_to_ltc_codes[] = {
   { MP_OKAY ,  CRYPT_OK},
   { MP_MEM  ,  CRYPT_MEM},
   { MP_VAL  ,  CRYPT_INVALID_ARG},
};

/**
   Convert a MPI error to a LTC error (Possibly the most powerful function ever!  Oh wait... no)
   @param err    The error to convert
   @return The equivalent LTC error code or CRYPT_ERROR if none found
*/
static int mpi_to_ltc_error(int err)
{
    int x;
    for (x = 0; x < (int)(sizeof(mpi_to_ltc_codes) / sizeof(mpi_to_ltc_codes[0])); x++) {
	if (err == mpi_to_ltc_codes[x].mpi_code) {
	    return mpi_to_ltc_codes[x].ltc_code;
	}
    }
    return CRYPT_ERROR;
}

static int init(void **a)
{
    int err;
    LTC_ARGCHK(a != NULL);
    *a = XCALLOC(1, sizeof(mp_int));
    if (*a == NULL) {
	return CRYPT_MEM;
    }
    if ((err = mpi_to_ltc_error(mp_init(*a))) != CRYPT_OK) {
	XFREE(*a);
    }
    return err;
}

static void deinit(void *a)
{
    LTC_ARGCHKVD(a != NULL);
    mp_clear(a);
    XFREE(a);
}

static int copy(void *a, void *b)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    return mpi_to_ltc_error(mp_copy(a, b));
}

/* ---- trivial ---- */
static int set_int(void *a, ltc_mp_digit b)
{
    LTC_ARGCHK(a != NULL);
    return mpi_to_ltc_error(mp_set_int(a, b));
}

static int get_digit_count(void *a)
{
    mp_int *A;
    LTC_ARGCHK(a != NULL);
    A = a;
    return A->used;
}

static int compare(void *a, void *b)
{
    int ret;
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    ret = mp_cmp(a, b);
    switch (ret) {
    case MP_LT: return LTC_MP_LT;
    case MP_EQ: return LTC_MP_EQ;
    case MP_GT: return LTC_MP_GT;
    default:    return 0;
    }
}

static int compare_d(void *a, ltc_mp_digit b)
{
    int ret;
    LTC_ARGCHK(a != NULL);
    ret = mp_cmp_d(a, (mp_digit)b);
    switch (ret) {
    case MP_LT: return LTC_MP_LT;
    case MP_EQ: return LTC_MP_EQ;
    case MP_GT: return LTC_MP_GT;
    default:    return 0;
    }
}

static int count_bits(void *a)
{
    LTC_ARGCHK(a != NULL);
    return mp_count_bits(a);
}

static int count_lsb_bits(void *a)
{
    LTC_ARGCHK(a != NULL);
    return mp_cnt_lsb(a);
}

static int twoexpt(void *a, int n)
{
    LTC_ARGCHK(a != NULL);
    return mpi_to_ltc_error(mp_2expt(a, (mp_digit)n));
}

/* get size as unsigned char string */
static unsigned long unsigned_size(void *a)
{
    LTC_ARGCHK(a != NULL);
    return mp_unsigned_bin_size(a);
}

/* store */
static int unsigned_write(void *a, unsigned char *b)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    return mpi_to_ltc_error(mp_to_unsigned_bin(a, b));
}

/* read */
static int unsigned_read(void *a, unsigned char *b, unsigned long len)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    return mpi_to_ltc_error(mp_read_unsigned_bin(a, b, len));
}

/* add */
static int add(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_add(a, b, c));
}

/* sub */
static int sub(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_sub(a, b, c));
}

static int subi(void *a, ltc_mp_digit b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_sub_d(a, (mp_digit)b, c));
}

/* mul */
static int mul(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_mul(a, b, c));
}

/* div */
static int divide(void *a, void *b, void *c, void *d)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    return mpi_to_ltc_error(mp_div(a, b, c, d));
}

/* gcd */
static int gcd(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_gcd(a, b, c));
}

/* lcm */
static int lcm(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_lcm(a, b, c));
}

static int mulmod(void *a, void *b, void *c, void *d)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    LTC_ARGCHK(d != NULL);
    return mpi_to_ltc_error(mp_mulmod(a, b, c, d));
}

/* invmod */
static int invmod(void *a, void *b, void *c)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    return mpi_to_ltc_error(mp_invmod(a, b, c));
}

static int exptmod(void *a, void *b, void *c, void *d)
{
    LTC_ARGCHK(a != NULL);
    LTC_ARGCHK(b != NULL);
    LTC_ARGCHK(c != NULL);
    LTC_ARGCHK(d != NULL);
    return mpi_to_ltc_error(mp_exptmod(a, b, c, d));
}

static int set_rand(void *a, int size)
{
    LTC_ARGCHK(a != NULL);
    return mpi_to_ltc_error(mp_rand(a, size));
}

static int rand_prime_helper(unsigned char *dst, int len)
{
    int i;
    LTC_ARGCHK(dst != NULL);
    for (i = 0; i < len; ++i)
	dst[i] = (unsigned char)(rand() & 0xFF);
    return len;
}

int rand_prime(void *N, long len)
{
    int type;
    LTC_ARGCHK(N != NULL);
    /* get type */
    if (len < 0) {
	type = LTM_PRIME_BBS;
	len = -len;
    }
    else {
	type = 0;
    }
    /* allow sizes between 2 and 1024 bytes for a prime size */
    if (len < 8 || len > 8096) {
	return CRYPT_INVALID_PRIME_SIZE;
    }
    /* New prime generation makes the code even more cryptoish-insane.  Do you know what this means!!!
    -- Gir:  Yeah, oh wait, er, no.
    */
    return mpi_to_ltc_error(
	mp_prime_random_ex(N, mp_prime_rabin_miller_trials(len), len, type, rand_prime_helper));
}

const ltc_math_descriptor ltc_mp = {
   "LibTomMath",
   (int)DIGIT_BIT,
   &init,
   &deinit,
   &copy,
   &set_int,
   &get_digit_count,
   &compare,
   &compare_d,
   &count_bits,
   &count_lsb_bits,
   &twoexpt,
   &unsigned_size,
   &unsigned_write,
   &unsigned_read,
   &add,
   &sub,
   &subi,
   &mul,
   &divide,
   &gcd,
   &lcm,
   &mulmod,
   &invmod,
   &exptmod,
   &set_rand,
};

/* ref:         HEAD -> develop */
/* git commit:  a94b02be9468d8cc0e21dd4794917b245a62ed90 */
/* commit time: 2018-05-24 17:08:28 +0200 */
