/*
    mpi.h

    by Michael J. Fromberger <sting@linguist.dartmouth.edu>
    Copyright (C) 1998 Michael J. Fromberger, All Rights Reserved

    Arbitrary precision integer arithmetic library

    $Id: mpi.h 203826 2019-12-13 13:17:52Z markova $
 */

#ifndef _H_MPI_
#define _H_MPI_

 /*
 For boolean options,
 0 = no
 1 = yes

 Other options are documented individually.
 */

#ifndef MP_DEFPREC
#define MP_DEFPREC    64 /* default precision, in digits        */
#endif

#define  MP_LT       -1
#define  MP_EQ        0
#define  MP_GT        1

#define  MP_NEG  1
#define  MP_ZPOS 0

#define  MP_OKAY          0 /* no error, all is well */
#define  MP_YES           0 /* yes (boolean result)  */
#define  MP_NO           -1 /* no (boolean result)   */
#define  MP_ERR          -1 /* some error            */
#define  MP_MEM          -2 /* out of memory         */
#define  MP_VAL          -3 /* invalid input */
#define  MP_RANGE        -3 /* argument out of range */
#define  MP_BADARG       -4 /* invalid parameter     */
#define  MP_UNDEF        -5 /* answer is undefined   */
#define  MP_LAST_CODE    MP_UNDEF

#include <limits.h>
typedef char               mp_sign;
typedef unsigned short     mp_digit;  /* 2 byte type */
typedef unsigned int       mp_word;   /* 4 byte type */
typedef unsigned int       mp_size;
typedef int                mp_err;

#define MP_DIGIT_BIT       (CHAR_BIT*sizeof(mp_digit))
#define MP_DIGIT_MAX       USHRT_MAX
#define RADIX              (MP_DIGIT_MAX+1)

/* Included for compatibility... */
#define DIGIT_BIT         MP_DIGIT_BIT
#define DIGIT_MAX         MP_DIGIT_MAX

/* Macros for accessing the mp_int internals           */
#define  SIGN(MP)     ((MP)->sign)
#define  USED(MP)     ((MP)->used)
#define  ALLOC(MP)    ((MP)->alloc)
#define  DIGITS(MP)   ((MP)->dp)
#define  DIGIT(MP,N)  (MP)->dp[(N)]

#include <assert.h>
#define  ARGCHK(X,Y)  assert(X)

/* default to libc stuff */
#   define XMALLOC   malloc
#   define XFREE     free
#   define XREALLOC  realloc
#   define XCALLOC   calloc

#define MP_MASK          ((((mp_digit)1)<<((mp_digit)DIGIT_BIT))-((mp_digit)1))

#ifndef MP_PREC
#   ifndef MP_LOW_MEM
#      define MP_PREC 32        /* default digits of precision */
#   else
#      define MP_PREC 8         /* default digits of precision */
#   endif
#endif
#ifdef __cplusplus
/* C++ compilers don't like assigning void * to mp_digit * */
#define OPT_CAST(x) (x *)
#else
/* C on the other hand doesn't care */
#define OPT_CAST(x)
#endif
#ifndef MIN
#define MIN(x, y) (((x) < (y)) ? (x) : (y))
#endif

#  define PRIME_SIZE 256
/* Primality generation flags */
#define LTM_PRIME_BBS      0x0001 /* BBS style prime */

#ifndef DIGIT_BIT
#   define DIGIT_BIT (((CHAR_BIT * MP_SIZEOF_MP_DIGIT) - 1))  /* bits per digit */
typedef uint_least32_t mp_min_u32;
#else
typedef mp_digit mp_min_u32;
#endif

/* callback for mp_prime_random, should fill dst with random bytes and return how many read [upto len] */
typedef int ltm_prime_callback(unsigned char *dst, int len);

typedef struct {
    mp_sign       sign;    /* sign of this quantity      */
    mp_size       alloc;   /* how many digits allocated  */
    mp_size       used;    /* how many digits used       */
    mp_digit     *dp;      /* the digits themselves      */
} mp_int;

/*------------------------------------------------------------------------*/
/* Memory management                                                      */
mp_err mp_init(mp_int *mp);
mp_err mp_copy(const mp_int *from, mp_int *to);
void   mp_clear(mp_int *mp);
mp_err mp_set_int(mp_int *mp, long z);

/*------------------------------------------------------------------------*/
/* Single digit arithmetic                                                */
mp_err mp_sub_d(const mp_int *a, mp_digit d, mp_int *b);

/*------------------------------------------------------------------------*/
/* Sign manipulations                                                     */
mp_err mp_neg(const mp_int *a, mp_int *b);

/*------------------------------------------------------------------------*/
/* Full arithmetic                                                        */
mp_err mp_add(const mp_int *a, const mp_int *b, mp_int *c);
mp_err mp_sub(const mp_int *a, const mp_int *b, mp_int *c);
mp_err mp_mul(const mp_int *a, const mp_int *b, mp_int *c);
mp_err mp_div(const mp_int *a, const mp_int *b, mp_int *q, mp_int *r);
mp_err mp_2expt(mp_int *a, mp_digit k);

/*------------------------------------------------------------------------*/
/* Modular arithmetic                                                     */
mp_err mp_mulmod(const mp_int *a, const mp_int *b, const mp_int *m, mp_int *c);
mp_err mp_exptmod(const mp_int *a, const mp_int *b, const mp_int *m, mp_int *c);

/*------------------------------------------------------------------------*/
/* Comparisons                                                            */
int    mp_cmp_d(const mp_int *a, mp_digit d);
int    mp_cmp(const mp_int *a, const mp_int *b);

/*------------------------------------------------------------------------*/
/* Number theoretic                                                       */
mp_err mp_gcd(const mp_int *a, const mp_int *b, mp_int *c);
mp_err mp_lcm(const mp_int *a, const mp_int *b, mp_int *c);
mp_err mp_invmod(const mp_int *a, const mp_int *m, mp_int *c);

/*------------------------------------------------------------------------*/
/* Base conversion                                                        */
mp_err mp_read_unsigned_bin(mp_int *mp, const unsigned char *str, int len);
int    mp_unsigned_bin_size(const mp_int *mp);
mp_err mp_to_unsigned_bin(const mp_int *mp, unsigned char *str);
int    mp_count_bits(const mp_int *mp);

/*------------------------------------------------------------------------*/
/* Random generation                                                      */
int    mp_cnt_lsb(const mp_int *a);
int    mp_rand(mp_int *a, int digits);
int    mp_prime_rabin_miller_trials(int size);
int    mp_prime_random_ex(mp_int *a, int t, int size, int flags, ltm_prime_callback cb);

#endif /* end _H_MPI_ */

/* $Source$ */
/* $Revision: 203826 $ */
/* $Date: 2019-12-13 16:17:52 +0300 (Пт, 13 дек 2019) $ */
