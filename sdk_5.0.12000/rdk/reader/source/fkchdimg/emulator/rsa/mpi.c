/*
    mpi.c

    by Michael J. Fromberger <sting@linguist.dartmouth.edu>
    Copyright (C) 1998 Michael J. Fromberger, All Rights Reserved

    Arbitrary precision integer arithmetic library

    $Id: mpi.c 204105 2019-12-19 11:04:56Z markova $
 */

#include "mpi.h"
#include <stdlib.h>
#include <string.h>

/* Default precision for newly created mp_int's */
static unsigned int s_mp_defprec = MP_DEFPREC;

/* Digit arithmetic macros */
/*  When adding and multiplying digits, the results can be larger than
    can be contained in an mp_digit.  Thus, an mp_word is used.  These
    macros mask off the upper and lower digits of the mp_word (the
    mp_word may be more than 2 mp_digits wide, but we only concern
    ourselves with the low-order 2 mp_digits)

    If your mp_word DOES have more than 2 mp_digits, you need to
    uncomment the first line, and comment out the second. */
#define  CARRYOUT(W)  ((W)>>DIGIT_BIT)
#define  ACCUM(W)     ((W)&MP_DIGIT_MAX)

/* Comparison constants */
#define  MP_LT       -1
#define  MP_EQ        0
#define  MP_GT        1

/* Static function declarations */
#define	s_mp_setz(dp, count) memset(dp, 0, (count) * sizeof(mp_digit))
#define	s_mp_copy(sp, dp, count) memcpy(dp, sp, (count) * sizeof(mp_digit))
#define	s_mp_alloc(nb, ni)  calloc(nb, ni)
#define	s_mp_free(ptr) {if(ptr) free(ptr);}
#define s_mp_iszero(a) (((a)->used == 0) ? MP_YES : MP_NO)
#define s_mp_iseven(a) (((a)->used > 0 && ((DIGIT((a), 0) & 1) == 0)) ? MP_YES : MP_NO)
#define s_mp_isodd(a)  (((a)->used > 0 && ((DIGIT((a), 0) & 1) == 1)) ? MP_YES : MP_NO)

static mp_err	s_mp_init_size(mp_int *mp, mp_size prec);	/* init a new zero mp_int*/
static mp_err	s_mp_init_copy(mp_int *mp, const mp_int *from); /* init a copy of from */
static void	s_mp_zero(mp_int *mp);		      /* set mp to zero */
static void	s_mp_set(mp_int *mp, mp_digit d);     /* set mp to d */
static void	s_mp_exch(mp_int *a, mp_int *b);      /* swap a and b in place   */
static mp_err	s_mp_lshd(mp_int *mp, mp_size p);     /* left-shift by p digits  */
static void	s_mp_rshd(mp_int *mp, mp_size p);     /* right-shift by p digits */
static void	s_mp_div_2d(mp_int *mp, mp_digit d);  /* divide by 2^d in place  */
static mp_err	s_mp_mul_2d(mp_int *mp, mp_digit d);  /* multiply by 2^d in place*/
static void	s_mp_div_2(mp_int *mp);               /* divide by 2 in place    */
static mp_err	s_mp_add_d(mp_int *mp, mp_digit d);   /* unsigned digit addition */
static mp_err	s_mp_sub_d(mp_int *mp, mp_digit d);   /* unsigned digit subtract */
static mp_err	s_mp_reduce(mp_int *x, const mp_int *m, mp_int *mu); /* Barrett reduction       */
static mp_err	s_mp_add(mp_int *a, const mp_int *b); /* magnitude addition      */
static mp_err	s_mp_sub(mp_int *a, const mp_int *b); /* magnitude subtract      */
static mp_err	s_mp_mul(mp_int *a, const mp_int *b); /* magnitude multiply      */
static mp_err	s_mp_div(mp_int *a, mp_int *b);       /* magnitude divide        */
static mp_err	s_mp_2expt(mp_int *a, mp_digit k);    /* a = 2^k                 */
static mp_err	s_mp_mod(mp_int *a, const mp_int *m, mp_int *c); /* c = a (mod m) */
static int	s_mp_cmp(const mp_int *a, const mp_int *b); /* magnitude comparison    */
static int	s_mp_cmp_z(const mp_int *a);		    /* magnitude zero comparison */
static int	s_mp_cmp_d(const mp_int *a, mp_digit d);    /* magnitude digit comparison */
static mp_err	s_mp_xgcd(const mp_int *a, const mp_int *b, mp_int *g, mp_int *x, mp_int *y); /* g = (a, b), x, y Bezout's identity */
static int	s_mp_ispow2(const mp_int *v);         /* is v a power of 2?      */
static int	s_mp_ispow2d(mp_digit d);             /* is d a power of 2?      */

/* Memory management */

/*  mp_init(mp)
    Initialize a new zero-valued mp_int.  Returns MP_OKAY if successful,
    MP_MEM if memory could not be allocated for the structure. */
mp_err mp_init(mp_int *mp)
{
    return s_mp_init_size(mp, s_mp_defprec);
}

/*  mp_copy(from, to)
    Copies the mp_int 'from' to the mp_int 'to'.  It is presumed that
    'to' has already been initialized (if not, use s_mp_init_copy()
    instead). If 'from' and 'to' are identical, nothing happens. */
mp_err mp_copy(const mp_int *from, mp_int *to)
{
    ARGCHK(from != NULL && to != NULL, MP_BADARG);
    if (from == to)
	return MP_OKAY;
    { /* copy */
	mp_digit   *tmp;
	/* If the allocated buffer in 'to' already has enough space to hold
	all the used digits of 'from', we'll re-use it to avoid hitting
	the memory allocater more than necessary; otherwise, we'd have
	to grow anyway, so we just allocate a hunk and make the copy as
	usual */
	if (ALLOC(to) >= USED(from)) {
	    s_mp_setz(DIGITS(to) + USED(from), ALLOC(to) - USED(from));
	    s_mp_copy(DIGITS(from), DIGITS(to), USED(from));
	}
	else {
	    if ((tmp = s_mp_alloc(USED(from), sizeof(mp_digit))) == NULL)
		return MP_MEM;
	    s_mp_copy(DIGITS(from), tmp, USED(from));
	    if (DIGITS(to) != NULL) {
		s_mp_setz(DIGITS(to), ALLOC(to));
		s_mp_free(DIGITS(to)); //-V809
	    }
	    DIGITS(to) = tmp;
	    ALLOC(to) = USED(from);
	}
	/* Copy the precision and sign from the original */
	USED(to) = USED(from);
	SIGN(to) = SIGN(from);
    } /* end copy */
    return MP_OKAY;
}

/*  mp_clear(mp)
    Release the storage used by an mp_int, and void its fields so that
    if someone calls mp_clear() again for the same int later, we won't
    get tollchocked. */
void mp_clear(mp_int *mp)
{
    if (mp == NULL)
	return;
    if (DIGITS(mp) != NULL) {
	s_mp_setz(DIGITS(mp), ALLOC(mp));
	s_mp_free(DIGITS(mp)); //-V809
	DIGITS(mp) = NULL;
    }
    USED(mp) = 0;
    ALLOC(mp) = 0;
}

/*  mp_set_int(mp, z) */
mp_err mp_set_int(mp_int *mp, long z)
{
    int            ix;
    unsigned long  v = labs(z);
    mp_err         res;
    ARGCHK(mp != NULL, MP_BADARG);
    s_mp_zero(mp);
    if (z == 0)
	return MP_OKAY;  /* shortcut for zero */
    for (ix = sizeof(long) - 1; ix >= 0; ix--) {
	if ((res = s_mp_mul_2d(mp, CHAR_BIT)) != MP_OKAY)
	    return res;
	res = s_mp_add_d(mp,
	    (mp_digit)((v >> (ix * CHAR_BIT)) & UCHAR_MAX));
	if (res != MP_OKAY)
	    return res;
    }
    if (z < 0)
	SIGN(mp) = MP_NEG;
    return MP_OKAY;
}

/*------------------------------------------------------------------------*/
/* Comparison functions */

/*  mp_cmp_d(a, d)
    Compare a <=> d.  Returns <0 if a<d, 0 if a=d, >0 if a>d */
int mp_cmp_d(const mp_int *a, mp_digit d)
{
    ARGCHK(a != NULL, MP_EQ);
    if (SIGN(a) == MP_NEG)
	return MP_LT;
    return s_mp_cmp_d(a, d);
}

/*  mp_cmp(a, b) */
int mp_cmp(const mp_int *a, const mp_int *b)
{
    ARGCHK(a != NULL && b != NULL, MP_EQ);
    if (SIGN(a) == SIGN(b)) {
	int  mag;
	if ((mag = s_mp_cmp(a, b)) == MP_EQ)
	    return MP_EQ;
	if (SIGN(a) == MP_ZPOS)
	    return mag;
	else
	    return -mag;
    }
    else if (SIGN(a) == MP_ZPOS) {
	return MP_GT;
    }
    else {
	return MP_LT;
    }
}

/*------------------------------------------------------------------------*/
/* Digit arithmetic */

/*  mp_sub_d(a, d, b)
    Compute the difference b = a - d, for a single digit d.  Respects the
    sign of its subtrahend (single digits are unsigned anyway). */
mp_err mp_sub_d(const mp_int *a, mp_digit d, mp_int *b)
{
    mp_err   res;
    ARGCHK(a != NULL && b != NULL, MP_BADARG);
    if ((res = mp_copy(a, b)) != MP_OKAY)
	return res;
    if (SIGN(b) == MP_NEG) {
	if ((res = s_mp_add_d(b, d)) != MP_OKAY)
	    return res;
    }
    else if (s_mp_cmp_d(b, d) >= 0) {
	if ((res = s_mp_sub_d(b, d)) != MP_OKAY)
	    return res;
    }
    else {
	mp_neg(b, b);
	DIGIT(b, 0) = d - DIGIT(b, 0);
	SIGN(b) = MP_NEG;
    }
    if (s_mp_cmp_d(b, 0) == 0)
	SIGN(b) = MP_ZPOS;
    return MP_OKAY;
}

/*------------------------------------------------------------------------*/
/* Full arithmetic */

/*  mp_neg(a, b)
    Compute b = -a.  'a' and 'b' may be identical. */
mp_err mp_neg(const mp_int *a, mp_int *b)
{
    mp_err   res;
    ARGCHK(a != NULL && b != NULL, MP_BADARG);
    if ((res = mp_copy(a, b)) != MP_OKAY)
	return res;
    if (s_mp_cmp_d(b, 0) == MP_EQ)
	SIGN(b) = MP_ZPOS;
    else
	SIGN(b) = (SIGN(b) == MP_NEG) ? MP_ZPOS : MP_NEG;
    return MP_OKAY;
}

/*  mp_add(a, b, c)
    Compute c = a + b.  All parameters may be identical. */
mp_err mp_add(const mp_int *a, const mp_int *b, mp_int *c)
{
    mp_err  res;
    int     cmp;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    if (SIGN(a) == SIGN(b)) { /* same sign:  add values, keep sign */
	/* Commutativity of addition lets us do this in either order,
	so we avoid having to use a temporary even if the result
	is supposed to replace the output */
	if (c == b) {
	    if ((res = s_mp_add(c, a)) != MP_OKAY)
		return res;
	}
	else {
	    if (c != a && (res = mp_copy(a, c)) != MP_OKAY)
		return res;
	    if ((res = s_mp_add(c, b)) != MP_OKAY)
		return res;
	}
    }
    else if ((cmp = s_mp_cmp(a, b)) > 0) {  /* different sign: a > b   */
	/* If the output is going to be clobbered, we will use a temporary
	variable; otherwise, we'll do it without touching the memory
	allocator at all, if possible */
	if (c == b) {
	    mp_int  tmp;
	    if ((res = s_mp_init_copy(&tmp, a)) != MP_OKAY)
		return res;
	    if ((res = s_mp_sub(&tmp, b)) != MP_OKAY) {
		mp_clear(&tmp);
		return res;
	    }
	    s_mp_exch(&tmp, c);
	    mp_clear(&tmp);
	}
	else {
	    if (c != a && (res = mp_copy(a, c)) != MP_OKAY)
		return res;
	    if ((res = s_mp_sub(c, b)) != MP_OKAY)
		return res;
	}
    }
    else if (cmp == 0) {             /* different sign, a == b   */
	s_mp_zero(c);
	return MP_OKAY;
    }
    else {                          /* different sign: a < b    */
   /* See above... */
	if (c == a) {
	    mp_int  tmp;
	    if ((res = s_mp_init_copy(&tmp, b)) != MP_OKAY)
		return res;
	    if ((res = s_mp_sub(&tmp, a)) != MP_OKAY) {
		mp_clear(&tmp);
		return res;
	    }
	    s_mp_exch(&tmp, c);
	    mp_clear(&tmp);
	}
	else {
	    if (c != b && (res = mp_copy(b, c)) != MP_OKAY)
		return res;
	    if ((res = s_mp_sub(c, a)) != MP_OKAY)
		return res;
	}
    }
    if (USED(c) == 1 && DIGIT(c, 0) == 0)
	SIGN(c) = MP_ZPOS;
    return MP_OKAY;
}

/*  mp_sub(a, b, c)
    Compute c = a - b.  All parameters may be identical. */
mp_err mp_sub(const mp_int *a, const mp_int *b, mp_int *c)
{
    mp_err  res;
    int     cmp;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    if (SIGN(a) != SIGN(b)) {
	if (c == a) {
	    if ((res = s_mp_add(c, b)) != MP_OKAY)
		return res;
	}
	else {
	    if (c != b && ((res = mp_copy(b, c)) != MP_OKAY))
		return res;
	    if ((res = s_mp_add(c, a)) != MP_OKAY)
		return res;
	    SIGN(c) = SIGN(a);
	}
    }
    else if ((cmp = s_mp_cmp(a, b)) > 0) { /* Same sign, a > b */
	if (c == b) {
	    mp_int  tmp;

	    if ((res = s_mp_init_copy(&tmp, a)) != MP_OKAY)
		return res;
	    if ((res = s_mp_sub(&tmp, b)) != MP_OKAY) {
		mp_clear(&tmp);
		return res;
	    }
	    s_mp_exch(&tmp, c);
	    mp_clear(&tmp);
	}
	else {
	    if (c != a && ((res = mp_copy(a, c)) != MP_OKAY))
		return res;

	    if ((res = s_mp_sub(c, b)) != MP_OKAY)
		return res;
	}
    }
    else if (cmp == 0) {  /* Same sign, equal magnitude */
	s_mp_zero(c);
	return MP_OKAY;
    }
    else {               /* Same sign, b > a */
	if (c == a) {
	    mp_int  tmp;
	    if ((res = s_mp_init_copy(&tmp, b)) != MP_OKAY)
		return res;

	    if ((res = s_mp_sub(&tmp, a)) != MP_OKAY) {
		mp_clear(&tmp);
		return res;
	    }
	    s_mp_exch(&tmp, c);
	    mp_clear(&tmp);
	}
	else {
	    if (c != b && ((res = mp_copy(b, c)) != MP_OKAY))
		return res;

	    if ((res = s_mp_sub(c, a)) != MP_OKAY)
		return res;
	}
	SIGN(c) = !SIGN(b);
    }
    if (USED(c) == 1 && DIGIT(c, 0) == 0)
	SIGN(c) = MP_ZPOS;
    return MP_OKAY;
}

/*  mp_mul(a, b, c)
    Compute c = a * b.  All parameters may be identical. */
mp_err mp_mul(const mp_int *a, const mp_int *b, mp_int *c)
{
    mp_err   res;
    mp_sign  sgn;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    sgn = (SIGN(a) == SIGN(b)) ? MP_ZPOS : MP_NEG;
    if (c == b) {
	if ((res = s_mp_mul(c, a)) != MP_OKAY)
	    return res;
    }
    else {
	if ((res = mp_copy(a, c)) != MP_OKAY)
	    return res;

	if ((res = s_mp_mul(c, b)) != MP_OKAY)
	    return res;
    }
    if (sgn == MP_ZPOS || s_mp_cmp_d(c, 0) == MP_EQ)
	SIGN(c) = MP_ZPOS;
    else
	SIGN(c) = sgn;
    return MP_OKAY;
}

/*  mp_div(a, b, q, r)
    Compute q = a / b and r = a mod b.  Input parameters may be re-used
    as output parameters.  If q or r is NULL, that portion of the
    computation will be discarded (although it will still be computed)
    Pay no attention to the hacker behind the curtain. */
mp_err mp_div(const mp_int *a, const mp_int *b, mp_int *q, mp_int *r)
{
    mp_err   res;
    mp_int   qtmp, rtmp;
    int      cmp;
    ARGCHK(a != NULL && b != NULL, MP_BADARG);
    if (s_mp_cmp_z(b) == MP_EQ)
	return MP_RANGE;
    /* If a <= b, we can compute the solution without division, and
    avoid any memory allocation */
    if ((cmp = s_mp_cmp(a, b)) < 0) {
	if (r) {
	    if ((res = mp_copy(a, r)) != MP_OKAY)
		return res;
	}
	if (q)
	    s_mp_zero(q);
	return MP_OKAY;
    }
    else if (cmp == 0) {
	/* Set quotient to 1, with appropriate sign */
	if (q) {
	    int qneg = (SIGN(a) != SIGN(b));
	    s_mp_set(q, 1);
	    if (qneg)
		SIGN(q) = MP_NEG;
	}
	if (r)
	    s_mp_zero(r);
	return MP_OKAY;
    }
    /* If we get here, it means we actually have to do some division */
    /* Set up some temporaries... */
    if ((res = s_mp_init_copy(&qtmp, a)) != MP_OKAY)
	return res;
    if ((res = s_mp_init_copy(&rtmp, b)) != MP_OKAY)
	goto CLEANUP;
    if ((res = s_mp_div(&qtmp, &rtmp)) != MP_OKAY)
	goto CLEANUP;
    /* Compute the signs for the output  */
    SIGN(&rtmp) = SIGN(a); /* Sr = Sa */
    if (SIGN(a) == SIGN(b))
	SIGN(&qtmp) = MP_ZPOS;  /* Sq = MP_ZPOS if Sa = Sb */
    else
	SIGN(&qtmp) = MP_NEG;   /* Sq = MP_NEG if Sa != Sb */
    if (s_mp_cmp_d(&qtmp, 0) == MP_EQ)
	SIGN(&qtmp) = MP_ZPOS;
    if (s_mp_cmp_d(&rtmp, 0) == MP_EQ)
	SIGN(&rtmp) = MP_ZPOS;
    /* Copy output, if it is needed */
    if (q)
	s_mp_exch(&qtmp, q);
    if (r)
	s_mp_exch(&rtmp, r);
CLEANUP:
    mp_clear(&rtmp);
    mp_clear(&qtmp);
    return res;
}

/*  mp_2expt(a, k)
    Compute a = 2^k */
mp_err mp_2expt(mp_int *a, mp_digit k)
{
    ARGCHK(a != NULL, MP_BADARG);
    return s_mp_2expt(a, k);
}

/*------------------------------------------------------------------------*/
/* Modular arithmetic */

/*  mp_mulmod(a, b, m, c)
    Compute c = (a * b) mod m */
mp_err mp_mulmod(const mp_int *a, const mp_int *b, const mp_int *m, mp_int *c)
{
    mp_err  res;
    ARGCHK(a != NULL && b != NULL && m != NULL && c != NULL, MP_BADARG);
    if ((res = mp_mul(a, b, c)) != MP_OKAY)
	return res;
    if ((res = s_mp_mod(c, m, c)) != MP_OKAY)
	return res;
    return MP_OKAY;
}

/*  mp_exptmod(a, b, m, c)
    Compute c = (a ** b) mod m.  Uses a standard square-and-multiply
    method with modular reductions at each step. (This is basically the
    same code as mp_expt(), except for the addition of the reductions)
    The modular reductions are done using Barrett's algorithm (see
    s_mp_reduce() below for details) */
mp_err mp_exptmod(const mp_int *a, const mp_int *b, const mp_int *m, mp_int *c)
{
    mp_int   s, x, mu;
    mp_err   res;
    mp_digit d, *db;
    mp_size  ub;
    unsigned int bit, dig;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    db = DIGITS(b);
    ub = USED(b);
    if (s_mp_cmp_z(b) < 0 || s_mp_cmp_z(m) <= 0)
	return MP_RANGE;
    if ((res = mp_init(&s)) != MP_OKAY)
	return res;
    if ((res = s_mp_init_copy(&x, a)) != MP_OKAY)
	goto X;
    if ((res = s_mp_mod(&x, m, &x)) != MP_OKAY ||
	(res = mp_init(&mu)) != MP_OKAY)
	goto MU;
    s_mp_set(&s, 1);
    /* mu = b^2k / m */
    s_mp_add_d(&mu, 1);
    s_mp_lshd(&mu, 2 * USED(m));
    if ((res = mp_div(&mu, m, &mu, NULL)) != MP_OKAY)
	goto CLEANUP;
    /* Loop over digits of b in ascending order, except highest order */
    for (dig = 0; dig < (ub - 1); dig++) {
	d = *db++;
	/* Loop over the bits of the lower-order digits */
	for (bit = 0; bit < DIGIT_BIT; bit++) {
	    if (d & 1) {
		if ((res = s_mp_mul(&s, &x)) != MP_OKAY)
		    goto CLEANUP;
		if ((res = s_mp_reduce(&s, m, &mu)) != MP_OKAY)
		    goto CLEANUP;
	    }
	    d >>= 1;
	    if ((res = s_mp_mul(&x, &x)) != MP_OKAY)
		goto CLEANUP;
	    if ((res = s_mp_reduce(&x, m, &mu)) != MP_OKAY)
		goto CLEANUP;
	}
    }
    /* Now do the last digit... */
    d = *db;
    while (d) {
	if (d & 1) {
	    if ((res = s_mp_mul(&s, &x)) != MP_OKAY)
		goto CLEANUP;
	    if ((res = s_mp_reduce(&s, m, &mu)) != MP_OKAY)
		goto CLEANUP;
	}
	d >>= 1;
	if ((res = s_mp_mul(&x, &x)) != MP_OKAY)
	    goto CLEANUP;
	if ((res = s_mp_reduce(&x, m, &mu)) != MP_OKAY)
	    goto CLEANUP;
    }
    s_mp_exch(&s, c);
CLEANUP:
    mp_clear(&mu);
MU:
    mp_clear(&x);
X:
    mp_clear(&s);
    return res;
}

/*------------------------------------------------------------------------*/
/* Number theoretic functions */

/*  mp_gcd(a, b, c)
    Like the old mp_gcd() function, except computes the GCD using the
    binary algorithm due to Josef Stein in 1961 (via Knuth). */
mp_err mp_gcd(const mp_int *a, const mp_int *b, mp_int *c)
{
    mp_err   res;
    mp_int   u, v, t;
    mp_size  k = 0;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    if (s_mp_cmp_z(a) == MP_EQ && s_mp_cmp_z(b) == MP_EQ)
	return MP_RANGE;
    if (s_mp_cmp_z(a) == MP_EQ) {
	return mp_copy(b, c);
    }
    else if (s_mp_cmp_z(b) == MP_EQ) {
	return mp_copy(a, c);
    }
    if ((res = mp_init(&t)) != MP_OKAY)
	return res;
    if ((res = s_mp_init_copy(&u, a)) != MP_OKAY)
	goto U;
    if ((res = s_mp_init_copy(&v, b)) != MP_OKAY)
	goto V;
    SIGN(&u) = MP_ZPOS;
    SIGN(&v) = MP_ZPOS;
    /* Divide out common factors of 2 until at least 1 of a, b is even */
    while (s_mp_iseven(&u) == MP_YES && s_mp_iseven(&v) == MP_YES) {
	s_mp_div_2(&u);
	s_mp_div_2(&v);
	++k;
    }
    /* Initialize t */
    if (s_mp_isodd(&u) == MP_YES) {
	if ((res = mp_copy(&v, &t)) != MP_OKAY)
	    goto CLEANUP;
	/* t = -v */
	if (SIGN(&v) == MP_ZPOS)
	    SIGN(&t) = MP_NEG;
	else
	    SIGN(&t) = MP_ZPOS;
    }
    else {
	if ((res = mp_copy(&u, &t)) != MP_OKAY)
	    goto CLEANUP;
    }
    for (;;) {
	while (s_mp_iseven(&t) == MP_YES) {
	    s_mp_div_2(&t);
	}
	if (s_mp_cmp_z(&t) == MP_GT) {
	    if ((res = mp_copy(&t, &u)) != MP_OKAY)
		goto CLEANUP;
	}
	else {
	    if ((res = mp_copy(&t, &v)) != MP_OKAY)
		goto CLEANUP;
	    /* v = -t */
	    if (SIGN(&t) == MP_ZPOS)
		SIGN(&v) = MP_NEG;
	    else
		SIGN(&v) = MP_ZPOS;
	}
	if ((res = mp_sub(&u, &v, &t)) != MP_OKAY)
	    goto CLEANUP;

	if (s_mp_cmp_d(&t, 0) == MP_EQ)
	    break;
    }
    s_mp_2expt(&v, (mp_digit)k);	/* v = 2^k   */
    res = mp_mul(&u, &v, c);		/* c = u * v */
CLEANUP:
    mp_clear(&v);
V:
    mp_clear(&u);
U:
    mp_clear(&t);
    return res;
}

/*  mp_lcm(a, b, c)
    We compute the least common multiple using the rule:
    ab = [a, b](a, b)
    ... by computing the product, and dividing out the gcd. */
mp_err mp_lcm(const mp_int *a, const mp_int *b, mp_int *c)
{
    mp_int  gcd, prod;
    mp_err  res;
    ARGCHK(a != NULL && b != NULL && c != NULL, MP_BADARG);
    /* Set up temporaries */
    if ((res = mp_init(&gcd)) != MP_OKAY)
	return res;
    if ((res = mp_init(&prod)) != MP_OKAY)
	goto GCD;
    if ((res = mp_mul(a, b, &prod)) != MP_OKAY)
	goto CLEANUP;
    if ((res = mp_gcd(a, b, &gcd)) != MP_OKAY)
	goto CLEANUP;
    res = mp_div(&prod, &gcd, c, NULL);
CLEANUP:
    mp_clear(&prod);
GCD:
    mp_clear(&gcd);
    return res;
}

/*  mp_invmod(a, m, c)
    Compute c = a^-1 (mod m), if there is an inverse for a (mod m).
    This is equivalent to the question of whether (a, m) = 1.  If not,
    MP_UNDEF is returned, and there is no inverse. */
mp_err mp_invmod(const mp_int *a, const mp_int *m, mp_int *c)
{
    mp_int  g, x;
    mp_err  res;
    ARGCHK(a && m && c, MP_BADARG);
    if (s_mp_cmp_z(a) == 0 || s_mp_cmp_z(m) == 0)
	return MP_RANGE;
    if ((res = mp_init(&g)) != MP_OKAY)
	return res;
    if ((res = mp_init(&x)) != MP_OKAY)
	goto X;
    if ((res = s_mp_xgcd(a, m, &g, &x, NULL)) != MP_OKAY)
	goto CLEANUP;
    if (mp_cmp_d(&g, 1) != MP_EQ) {
	res = MP_UNDEF;
	goto CLEANUP;
    }
    res = s_mp_mod(&x, m, c);
    SIGN(c) = SIGN(a);
CLEANUP:
    mp_clear(&x);
X:
    mp_clear(&g);
    return res;
}

/*------------------------------------------------------------------------*/
/* I/O Functions */
/*  mp_read_unsigned_bin(mp, str, len)
    Read in an unsigned value (base 256) into the given mp_int */
mp_err mp_read_unsigned_bin(mp_int *mp, const unsigned char *str, int len)
{
    int     ix;
    mp_err  res;
    ARGCHK(mp != NULL && str != NULL && len > 0, MP_BADARG);
    s_mp_zero(mp);
    for (ix = 0; ix < len; ix++) {
	if ((res = s_mp_mul_2d(mp, CHAR_BIT)) != MP_OKAY)
	    return res;

	if (SIGN(mp) == MP_ZPOS) {
	    if ((res = s_mp_add_d(mp, str[ix])) != MP_OKAY)
		return res;
	}
	else if (s_mp_cmp_d(mp, str[ix]) >= 0) {
	    if ((res = s_mp_sub_d(mp, str[ix])) != MP_OKAY)
		return res;
	}
	else {
	    SIGN(mp) = MP_ZPOS;
	    DIGIT(mp, 0) = str[ix] - DIGIT(mp, 0);
	}
    }
    return MP_OKAY;
}

/*  mp_unsigned_bin_size(mp) */
int mp_unsigned_bin_size(const mp_int *mp)
{
    mp_digit   topdig;
    int        count;
    ARGCHK(mp != NULL, 0);
    /* Special case for the value zero */
    if (USED(mp) == 1 && DIGIT(mp, 0) == 0)
	return 1;
    count = (USED(mp) - 1) * (int)sizeof(mp_digit);
    topdig = DIGIT(mp, USED(mp) - 1);
    while (topdig != 0) {
	++count;
	topdig >>= CHAR_BIT;
    }
    return count;
}

/*  mp_to_unsigned_bin(mp, str) */
mp_err mp_to_unsigned_bin(const mp_int *mp, unsigned char *str)
{
    mp_digit      *dp, *end, d;
    unsigned char *spos;
    ARGCHK(mp != NULL && str != NULL, MP_BADARG);
    dp = DIGITS(mp);
    end = dp + USED(mp) - 1;
    spos = str;
    /* Special case for zero, quick test */
    if (dp == end && *dp == 0) {
	*str = '\0';
	return MP_OKAY;
    }
    /* Generate digits in reverse order */
    while (dp < end) {
	unsigned int ix;
	d = *dp;
	for (ix = 0; ix < sizeof(mp_digit); ++ix) {
	    *spos = d & UCHAR_MAX;
	    d >>= CHAR_BIT;
	    ++spos;
	}
	++dp;
    }
    /* Now handle last digit specially, high order zeroes are not written */
    d = *end;
    while (d != 0) {
	*spos = d & UCHAR_MAX;
	d >>= CHAR_BIT;
	++spos;
    }
    /* Reverse everything to get digits in the correct order */
    while (--spos > str) {
	unsigned char t = *str;
	*str = *spos;
	*spos = t;
	++str;
    }
    return MP_OKAY;
}

/*  mp_count_bits(mp) */
int mp_count_bits(const mp_int *mp)
{
    int      len;
    mp_digit d;
    ARGCHK(mp != NULL, MP_BADARG);
    len = (int)DIGIT_BIT * (USED(mp) - 1);
    d = DIGIT(mp, USED(mp) - 1);
    while (d != 0) {
	++len;
	d >>= 1;
    }
    return len;
}

/*========================================================================*/
/*------------------------------------------------------------------------*/
/* Static function definitions (internal use only)                        */

/* Memory management */

/*  s_mp_init_size(mp, prec)
Initialize a new zero-valued mp_int with at least the given
precision; returns MP_OKAY if successful, or MP_MEM if memory could
not be allocated for the structure. */
static mp_err s_mp_init_size(mp_int *mp, mp_size prec) {
    ARGCHK(mp != NULL && prec > 0, MP_BADARG);
    if ((DIGITS(mp) = s_mp_alloc(prec, sizeof(mp_digit))) == NULL)
	return MP_MEM;
    SIGN(mp) = MP_ZPOS;
    USED(mp) = 1;
    ALLOC(mp) = prec;
    return MP_OKAY;
}

/*  s_mp_init_copy(mp, from)
Initialize mp as an exact copy of from.  Returns MP_OKAY if
successful, MP_MEM if memory could not be allocated for the new
structure. */
static mp_err s_mp_init_copy(mp_int *mp, const mp_int *from) {
    ARGCHK(mp != NULL && from != NULL, MP_BADARG);
    if (mp == from)
	return MP_OKAY;
    if ((DIGITS(mp) = s_mp_alloc(USED(from), sizeof(mp_digit))) == NULL)
	return MP_MEM;
    s_mp_copy(DIGITS(from), DIGITS(mp), USED(from));
    USED(mp) = USED(from);
    ALLOC(mp) = USED(from);
    SIGN(mp) = SIGN(from);
    return MP_OKAY;
}

/*  s_mp_grow(mp, min)
    Make sure there are at least 'min' digits allocated to mp */
static mp_err s_mp_grow(mp_int *mp, mp_size min)
{
    if (min > ALLOC(mp)) {
	mp_digit   *tmp;
	/* Set min to next nearest default precision block size */
	min = ((min + (s_mp_defprec - 1)) / s_mp_defprec) * s_mp_defprec;
	if ((tmp = s_mp_alloc(min, sizeof(mp_digit))) == NULL)
	    return MP_MEM;
	s_mp_copy(DIGITS(mp), tmp, USED(mp));
	s_mp_setz(DIGITS(mp), ALLOC(mp));
	s_mp_free(DIGITS(mp)); //-V809
	DIGITS(mp) = tmp;
	ALLOC(mp) = min;
    }
    return MP_OKAY;
}

/*  s_mp_zero(mp)
Set mp to zero.  Does not change the allocated size of the structure,
and therefore cannot fail (except on a bad argument, which we ignore) */
static void s_mp_zero(mp_int *mp) {
    if (mp == NULL)
	return;
    s_mp_setz(DIGITS(mp), ALLOC(mp));
    USED(mp) = 1;
    SIGN(mp) = MP_ZPOS;
}

/*  s_mp_set(mp, d) */
static void s_mp_set(mp_int *mp, mp_digit d) {
    if (mp == NULL)
	return;
    s_mp_zero(mp);
    DIGIT(mp, 0) = d;

}

/*  s_mp_pad(mp, min)
    Make sure the used size of mp is at least 'min', growing if needed */
static mp_err s_mp_pad(mp_int *mp, mp_size min)
{
    if (min > USED(mp)) {
	mp_err  res;
	/* Make sure there is room to increase precision  */
	if (min > ALLOC(mp) && (res = s_mp_grow(mp, min)) != MP_OKAY)
	    return res;
	/* Increase precision; should already be 0-filled */
	USED(mp) = min;
    }
    return MP_OKAY;
}

/*  s_mp_clamp(mp)
    Remove leading zeroes from the given value */
static void s_mp_clamp(mp_int *mp)
{
    mp_size   du = USED(mp);
    mp_digit *zp = DIGITS(mp) + du - 1;
    while (du > 1 && !*zp--)
	--du;
    USED(mp) = du;
}

/*  s_mp_exch(a, b)
    Exchange the data for a and b; (b, a) = (a, b) */
static void s_mp_exch(mp_int *a, mp_int *b)
{
    mp_int   tmp;
    tmp = *a;
    *a = *b;
    *b = tmp;
}

/* Arithmetic helpers */

/*  s_mp_lshd(mp, p)
    Shift mp leftward by p digits, growing if needed, and zero-filling
    the in-shifted digits at the right end.  This is a convenient
    alternative to multiplication by powers of the radix */
static mp_err s_mp_lshd(mp_int *mp, mp_size p)
{
    mp_err   res;
    mp_size  pos;
    mp_digit *dp;
    int ix;
    if (p == 0)
	return MP_OKAY;
    if ((res = s_mp_pad(mp, USED(mp) + p)) != MP_OKAY)
	return res;
    pos = USED(mp) - 1;
    dp = DIGITS(mp);
    /* Shift all the significant figures over as needed */
    for (ix = pos - p; ix >= 0; ix--)
	dp[ix + p] = dp[ix];
    /* Fill the bottom digits with zeroes */
    for (ix = 0; (unsigned)ix < p; ix++)
	dp[ix] = 0;
    return MP_OKAY;
}

/*  s_mp_rshd(mp, p)
    Shift mp rightward by p digits.  Maintains the invariant that
    digits above the precision are all zero.  Digits shifted off the
    end are lost.  Cannot fail. */
static void s_mp_rshd(mp_int *mp, mp_size p)
{
    mp_size  ix;
    mp_digit *dp;
    if (p == 0)
	return;
    /* Shortcut when all digits are to be shifted off */
    if (p >= USED(mp)) {
	s_mp_setz(DIGITS(mp), ALLOC(mp));
	USED(mp) = 1;
	SIGN(mp) = MP_ZPOS;
	return;
    }
    /* Shift all the significant figures over as needed */
    dp = DIGITS(mp);
    for (ix = p; ix < USED(mp); ix++)
	dp[ix - p] = dp[ix];
    /* Fill the top digits with zeroes */
    ix -= p;
    while (ix < USED(mp))
	dp[ix++] = 0;
    /* Strip off any leading zeroes    */
    s_mp_clamp(mp);
}

/*  s_mp_div_2(mp)
    Divide by two -- take advantage of radix properties to do it fast */
static void s_mp_div_2(mp_int *mp)
{
    s_mp_div_2d(mp, 1);
}

/*  s_mp_mul_2(mp) */
static mp_err s_mp_mul_2(mp_int *mp)
{
    unsigned int ix;
    mp_digit kin = 0, kout, *dp = DIGITS(mp);
    mp_err   res;
    /* Shift digits leftward by 1 bit */
    for (ix = 0; ix < USED(mp); ix++) {
	kout = (dp[ix] >> (DIGIT_BIT - 1)) & 1;
	dp[ix] = (dp[ix] << 1) | kin;
	kin = kout;
    }
    /* Deal with rollover from last digit */
    if (kin) {
	if (ix >= ALLOC(mp)) {
	    if ((res = s_mp_grow(mp, ALLOC(mp) + 1)) != MP_OKAY)
		return res;
	    dp = DIGITS(mp);
	}
	dp[ix] = kin;
	USED(mp) += 1;
    }
    return MP_OKAY;
}

/*  s_mp_mod_2d(mp, d)
    Remainder the integer by 2^d, where d is a number of bits.  This
    amounts to a bitwise AND of the value, and does not require the full
    division code */
static void s_mp_mod_2d(mp_int *mp, mp_digit d)
{
    unsigned int  ndig = (d / DIGIT_BIT), nbit = (d % DIGIT_BIT);
    unsigned int  ix;
    mp_digit      dmask, *dp = DIGITS(mp);
    if (ndig >= USED(mp))
	return;
    /* Flush all the bits above 2^d in its digit */
    dmask = (1 << nbit) - 1;
    dp[ndig] &= dmask;
    /* Flush all digits above the one with 2^d in it */
    for (ix = ndig + 1; ix < USED(mp); ix++)
	dp[ix] = 0;
    s_mp_clamp(mp);
}

/*  s_mp_mul_2d(mp, d)
    Multiply by the integer 2^d, where d is a number of bits.  This
    amounts to a bitwise shift of the value, and does not require the
    full multiplication code. */
static mp_err s_mp_mul_2d(mp_int *mp, mp_digit d)
{
    mp_err   res;
    mp_digit save, next, mask, *dp;
    mp_size  used;
    unsigned int ix;
    if ((res = s_mp_lshd(mp, d / DIGIT_BIT)) != MP_OKAY)
	return res;
    dp = DIGITS(mp); used = USED(mp);
    d %= DIGIT_BIT;
    mask = (1 << d) - 1;
    /* If the shift requires another digit, make sure we've got one to
    work with */
    if ((dp[used - 1] >> (DIGIT_BIT - d)) & mask) {
	if ((res = s_mp_grow(mp, used + 1)) != MP_OKAY)
	    return res;
	dp = DIGITS(mp);
    }
    /* Do the shifting... */
    save = 0;
    for (ix = 0; ix < used; ix++) {
	next = (dp[ix] >> (DIGIT_BIT - d)) & mask;
	dp[ix] = (dp[ix] << d) | save;
	save = next;
    }
    /* If, at this point, we have a nonzero carryout into the next
    digit, we'll increase the size by one digit, and store it... */
    if (save) {
	dp[used] = save;
	USED(mp) += 1;
    }
    s_mp_clamp(mp);
    return MP_OKAY;
}

/*  s_mp_div_2d(mp, d)
    Divide the integer by 2^d, where d is a number of bits.  This
    amounts to a bitwise shift of the value, and does not require the
    full division code (used in Barrett reduction, see below) */
static void s_mp_div_2d(mp_int *mp, mp_digit d)
{
    int       ix;
    mp_digit  save, next, mask, *dp = DIGITS(mp);
    s_mp_rshd(mp, d / DIGIT_BIT);
    d %= DIGIT_BIT;
    mask = (1 << d) - 1;
    save = 0;
    for (ix = USED(mp) - 1; ix >= 0; ix--) {
	next = dp[ix] & mask;
	dp[ix] = (dp[ix] >> d) | (save << (DIGIT_BIT - d));
	save = next;
    }
    s_mp_clamp(mp);
}

/*  s_mp_norm(a, b)
    Normalize a and b for division, where b is the divisor.  In order
    that we might make good guesses for quotient digits, we want the
    leading digit of b to be at least half the radix, which we
    accomplish by multiplying a and b by a constant.  This constant is
    returned (so that it can be divided back out of the remainder at the
    end of the division process).
    We multiply by the smallest power of 2 that gives us a leading digit
    at least half the radix.  By choosing a power of 2, we simplify the
    multiplication and division steps to simple shifts. */
static mp_digit s_mp_norm(mp_int *a, mp_int *b)
{
    mp_digit  t, d = 0;
    t = DIGIT(b, USED(b) - 1);
    while (t < (RADIX / 2)) {
	t <<= 1;
	++d;
    }
    if (d != 0) {
	s_mp_mul_2d(a, d);
	s_mp_mul_2d(b, d);
    }
    return d;
}

/* Primitive digit arithmetic */

/*  s_mp_add_d(mp, d)
    Add d to |mp| in place */
static mp_err s_mp_add_d(mp_int *mp, mp_digit d)    /* unsigned digit addition */
{
    mp_word   w, k = 0;
    mp_size   ix = 1, used = USED(mp);
    mp_digit *dp = DIGITS(mp);
    w = dp[0] + d;
    dp[0] = ACCUM(w);
    k = CARRYOUT(w);
    while (ix < used && k) {
	w = dp[ix] + k;
	dp[ix] = ACCUM(w);
	k = CARRYOUT(w);
	++ix;
    }
    if (k != 0) {
	mp_err  res;
	if ((res = s_mp_pad(mp, USED(mp) + 1)) != MP_OKAY)
	    return res;
	DIGIT(mp, (mp_digit)ix) = (mp_digit)k;
    }
    return MP_OKAY;
}

/*  s_mp_sub_d(mp, d)
    Subtract d from |mp| in place, assumes |mp| > d */
static mp_err s_mp_sub_d(mp_int *mp, mp_digit d)    /* unsigned digit subtract */
{
    mp_word   w, b = 0;
    mp_size   ix = 1, used = USED(mp);
    mp_digit *dp = DIGITS(mp);
    /* Compute initial subtraction    */
    w = (RADIX + dp[0]) - d;
    b = CARRYOUT(w) ? 0 : 1;
    dp[0] = ACCUM(w);
    /* Propagate borrows leftward     */
    while (b && ix < used) {
	w = (RADIX + dp[ix]) - b;
	b = CARRYOUT(w) ? 0 : 1;
	dp[ix] = ACCUM(w);
	++ix;
    }
    /* Remove leading zeroes          */
    s_mp_clamp(mp);
    /* If we have a borrow out, it's a violation of the input invariant */
    if (b)
	return MP_RANGE;
    else
	return MP_OKAY;
}

/*  s_mp_mul_d(a, d)
    Compute a = a * d, single digit multiplication */
static mp_err s_mp_mul_d(mp_int *a, mp_digit d)
{
    mp_word w, k = 0;
    mp_size ix, max;
    mp_err  res;
    mp_digit *dp = DIGITS(a);
    /*	Single-digit multiplication will increase the precision of the
    output by at most one digit.  However, we can detect when this
    will happen -- if the high-order digit of a, times d, gives a
    two-digit result, then the precision of the result will increase;
    otherwise it won't.  We use this fact to avoid calling s_mp_pad()
    unless absolutely necessary. */
    max = USED(a);
    w = dp[max - 1] * d;
    if (CARRYOUT(w) != 0) {
	if ((res = s_mp_pad(a, max + 1)) != MP_OKAY)
	    return res;
	dp = DIGITS(a);
    }
    for (ix = 0; ix < max; ix++) {
	w = (dp[ix] * d) + k;
	dp[ix] = ACCUM(w);
	k = CARRYOUT(w);
    }
    /* If there is a precision increase, take care of it here; the above
    test guarantees we have enough storage to do this safely. */
    if (k) {
	dp[max] = (mp_digit)k;
	USED(a) = max + 1;
    }
    s_mp_clamp(a);
    return MP_OKAY;
}

/*  s_mp_div_d(mp, d, r)
    Compute the quotient mp = mp / d and remainder r = mp mod d, for a
    single digit d.  If r is null, the remainder will be discarded. */
static mp_err s_mp_div_d(mp_int *mp, mp_digit d, mp_digit *r)
{
    mp_word   w = 0, t;
    mp_int    quot;
    mp_err    res;
    mp_digit *dp = DIGITS(mp), *qp;
    int       ix;
    if (d == 0)
	return MP_RANGE;
    /* Make room for the quotient */
    if ((res = s_mp_init_size(&quot, USED(mp))) != MP_OKAY)
	return res;
    USED(&quot) = USED(mp); /* so clamping will work below */
    qp = DIGITS(&quot);
    /* Divide without subtraction */
    for (ix = USED(mp) - 1; ix >= 0; ix--) {
	w = (w << DIGIT_BIT) | dp[ix];
	if (w >= d) {
	    t = w / d;
	    w = w % d;
	}
	else {
	    t = 0;
	}
	qp[ix] = (mp_digit)t;
    }
    /* Deliver the remainder, if desired */
    if (r)
	*r = (mp_digit)w;
    s_mp_clamp(&quot);
    s_mp_exch(&quot, mp);
    mp_clear(&quot);
    return MP_OKAY;
}

/* Primitive full arithmetic */

/*  mp_abs(a, b)
Compute b = |a|.  'a' and 'b' may be identical. */
static mp_err s_mp_abs(mp_int *a, mp_int *b) {
    mp_err   res;
    ARGCHK(a != NULL && b != NULL, MP_BADARG);
    if ((res = mp_copy(a, b)) != MP_OKAY)
	return res;
    SIGN(b) = MP_ZPOS;
    return MP_OKAY;
}

/*  s_mp_add(a, b)
    Compute a = |a| + |b| */
static mp_err s_mp_add(mp_int *a, const mp_int *b)        /* magnitude addition */
{
    mp_word   w = 0;
    mp_digit *pa, *pb;
    mp_size   ix, used = USED(b);
    mp_err    res;
    /* Make sure a has enough precision for the output value */
    if ((used > USED(a)) && (res = s_mp_pad(a, used)) != MP_OKAY)
	return res;
    /*	Add up all digits up to the precision of b.  If b had initially
    the same precision as a, or greater, we took care of it by the
    padding step above, so there is no problem.  If b had initially
    less precision, we'll have to make sure the carry out is duly
    propagated upward among the higher-order digits of the sum. */
    pa = DIGITS(a);
    pb = DIGITS(b);
    for (ix = 0; ix < used; ++ix) {
	w += *pa + *pb++;
	*pa++ = ACCUM(w);
	w = CARRYOUT(w);
    }
    /* If we run out of 'b' digits before we're actually done, make
    sure the carries get propagated upward... */
    used = USED(a);
    while (w && ix < used) {
	w += *pa;
	*pa++ = ACCUM(w);
	w = CARRYOUT(w);
	++ix;
    }
    /* If there's an overall carry out, increase precision and include
    it.  We could have done this initially, but why touch the memory
    allocator unless we're sure we have to? */
    if (w) {
	if ((res = s_mp_pad(a, used + 1)) != MP_OKAY)
	    return res;
	DIGIT(a, (mp_digit)ix) = (mp_digit)w;  /* pa may not be valid after s_mp_pad() call */
    }
    return MP_OKAY;
}

/*  s_mp_sub(a, b)
    Compute a = |a| - |b|, assumes |a| >= |b| */
static mp_err s_mp_sub(mp_int *a, const mp_int *b)        /* magnitude subtract */
{
    mp_word   w = 0;
    mp_digit *pa, *pb;
    mp_size   ix, used = USED(b);
    /*	Subtract and propagate borrow.  Up to the precision of b, this
    accounts for the digits of b; after that, we just make sure the
    carries get to the right place.  This saves having to pad b out to
    the precision of a just to make the loops work right... */
    pa = DIGITS(a);
    pb = DIGITS(b);
    for (ix = 0; ix < used; ++ix) {
	w = (RADIX + *pa) - w - *pb++;
	*pa++ = ACCUM(w);
	w = CARRYOUT(w) ? 0 : 1;
    }
    used = USED(a);
    while (ix < used) {
	w = RADIX + *pa - w;
	*pa++ = ACCUM(w);
	w = CARRYOUT(w) ? 0 : 1;
	++ix;
    }
    /* Clobber any leading zeroes we created    */
    s_mp_clamp(a);
    /*	If there was a borrow out, then |b| > |a| in violation
    of our input invariant.  We've already done the work,
    but we'll at least complain about it... */
    if (w)
	return MP_RANGE;
    else
	return MP_OKAY;
}

static mp_err s_mp_reduce(mp_int *x, const mp_int *m, mp_int *mu)
{
    mp_int   q;
    mp_err   res;
    mp_size  um = USED(m);
    if ((res = s_mp_init_copy(&q, x)) != MP_OKAY)
	return res;
    s_mp_rshd(&q, um - 1);       /* q1 = x / b^(k-1)  */
    s_mp_mul(&q, mu);            /* q2 = q1 * mu      */
    s_mp_rshd(&q, um + 1);       /* q3 = q2 / b^(k+1) */
    /* x = x mod b^(k+1), quick (no division) */
    s_mp_mod_2d(x, (mp_digit)(DIGIT_BIT * (um + 1)));
    /* q = q * m mod b^(k+1), quick (no division), uses the short multiplier */
    s_mp_mul(&q, m);
    s_mp_mod_2d(&q, (mp_digit)(DIGIT_BIT * (um + 1)));
    /* x = x - q */
    if ((res = mp_sub(x, &q, x)) != MP_OKAY)
	goto CLEANUP;
    /* If x < 0, add b^(k+1) to it */
    if (s_mp_cmp_z(x) < 0) {
	s_mp_set(&q, 1);
	if ((res = s_mp_lshd(&q, um + 1)) != MP_OKAY)
	    goto CLEANUP;
	if ((res = mp_add(x, &q, x)) != MP_OKAY)
	    goto CLEANUP;
    }
    /* Back off if it's too big */
    while (mp_cmp(x, m) >= 0) {
	if ((res = s_mp_sub(x, m)) != MP_OKAY)
	    break;
    }
CLEANUP:
    mp_clear(&q);
    return res;
}

/*  s_mp_mul(a, b)
    Compute a = |a| * |b| */
static mp_err s_mp_mul(mp_int *a, const mp_int *b)
{
    mp_word   w, k = 0;
    mp_int    tmp;
    mp_err    res;
    mp_size   ix, jx, ua = USED(a), ub = USED(b);
    mp_digit *pa, *pb, *pt, *pbt;
    if ((res = s_mp_init_size(&tmp, ua + ub)) != MP_OKAY)
	return res;
    /* This has the effect of left-padding with zeroes... */
    USED(&tmp) = ua + ub;
    /* We're going to need the base value each iteration */
    pbt = DIGITS(&tmp);
    /* Outer loop:  Digits of b */
    pb = DIGITS(b);
    for (ix = 0; ix < ub; ++ix, ++pb) {
	if (*pb == 0)
	    continue;
	/* Inner product:  Digits of a */
	pa = DIGITS(a);
	for (jx = 0; jx < ua; ++jx, ++pa) {
	    pt = pbt + ix + jx;
	    w = *pb * *pa + k + *pt;
	    *pt = ACCUM(w);
	    k = CARRYOUT(w);
	}
	pbt[ix + jx] = (mp_digit)k;
	k = 0;
    }
    s_mp_clamp(&tmp);
    s_mp_exch(&tmp, a);
    mp_clear(&tmp);
    return MP_OKAY;
}

/*  s_mp_div(a, b)
    Compute a = a / b and b = a mod b.  Assumes b > a. */
static mp_err s_mp_div(mp_int *a, mp_int *b)
{
    mp_int   quot, rem, t;
    mp_word  q;
    mp_err   res;
    mp_digit d;
    int      ix;
    if (s_mp_cmp_z(b) == 0)
	return MP_RANGE;
    /* Shortcut if b is power of two */
    if ((ix = s_mp_ispow2(b)) >= 0) {
	mp_copy(a, b);  /* need this for remainder */
	s_mp_div_2d(a, (mp_digit)ix);
	s_mp_mod_2d(b, (mp_digit)ix);
	return MP_OKAY;
    }
    /* Allocate space to store the quotient */
    if ((res = s_mp_init_size(&quot, USED(a))) != MP_OKAY)
	return res;
    /* A working temporary for division     */
    if ((res = s_mp_init_size(&t, USED(a))) != MP_OKAY)
	goto T;
    /* Allocate space for the remainder     */
    if ((res = s_mp_init_size(&rem, USED(a))) != MP_OKAY)
	goto REM;
    /* Normalize to optimize guessing       */
    d = s_mp_norm(a, b);
    /* Perform the division itself...woo!   */
    ix = USED(a) - 1;
    while (ix >= 0) {
	/* Find a partial substring of a which is at least b */
	while (s_mp_cmp(&rem, b) < 0 && ix >= 0) {
	    if ((res = s_mp_lshd(&rem, 1)) != MP_OKAY)
		goto CLEANUP;
	    if ((res = s_mp_lshd(&quot, 1)) != MP_OKAY)
		goto CLEANUP;
	    DIGIT(&rem, 0) = DIGIT(a, ix);
	    s_mp_clamp(&rem);
	    --ix;
	}
	/* If we didn't find one, we're finished dividing    */
	if (s_mp_cmp(&rem, b) < 0)
	    break;
	/* Compute a guess for the next quotient digit       */
	q = DIGIT(&rem, USED(&rem) - 1);
	if (q <= DIGIT(b, USED(b) - 1) && USED(&rem) > 1)
	    q = (q << DIGIT_BIT) | DIGIT(&rem, USED(&rem) - 2);
	q /= DIGIT(b, USED(b) - 1);
	/* The guess can be as much as RADIX + 1 */
	if (q >= RADIX)
	    q = RADIX - 1;
	/* See what that multiplies out to                   */
	mp_copy(b, &t);
	if ((res = s_mp_mul_d(&t, (mp_digit)q)) != MP_OKAY)
	    goto CLEANUP;
	/* If it's too big, back it off.  We should not have to do this
	more than once, or, in rare cases, twice.  Knuth describes a
	method by which this could be reduced to a maximum of once, but
	I didn't implement that here. */
	while (s_mp_cmp(&t, &rem) > 0) {
	    --q;
	    s_mp_sub(&t, b);
	}
	/* At this point, q should be the right next digit */
	if ((res = s_mp_sub(&rem, &t)) != MP_OKAY)
	    goto CLEANUP;
	/* Include the digit in the quotient.  We allocated enough memory
	for any quotient we could ever possibly get, so we should not
	have to check for failures here */
	DIGIT(&quot, (mp_digit)0) = (mp_digit)q;
    }
    /* Denormalize remainder                */
    if (d != 0)
	s_mp_div_2d(&rem, d);
    s_mp_clamp(&quot);
    s_mp_clamp(&rem);
    /* Copy quotient back to output         */
    s_mp_exch(&quot, a);
    /* Copy remainder back to output        */
    s_mp_exch(&rem, b);
CLEANUP:
    mp_clear(&rem);
REM:
    mp_clear(&t);
T:
    mp_clear(&quot);

    return res;
}

/*  s_mp_2expt(a, k) */
static mp_err s_mp_2expt(mp_int *a, mp_digit k)
{
    mp_err    res;
    mp_size   dig, bit;
    dig = k / DIGIT_BIT;
    bit = k % DIGIT_BIT;
    s_mp_zero(a);
    if ((res = s_mp_pad(a, dig + 1)) != MP_OKAY)
	return res;
    DIGIT(a, dig) |= (1 << bit);
    return MP_OKAY;
}

/* Primitive modular arithmetic */

/*  s_mp_sqrmod(a, m, c) */
static mp_err s_mp_sqrmod(mp_int *a, const mp_int *m, mp_int *c) {
    mp_err  res;
    ARGCHK(a != NULL && m != NULL && c != NULL, MP_BADARG);
    if ((res = mp_copy(a, c)) != MP_OKAY)
	return res;
    if ((res = s_mp_mul(c, c)) != MP_OKAY)
	return res;
    SIGN(c) = MP_ZPOS;
    if ((res = s_mp_mod(c, m, c)) != MP_OKAY)
	return res;
    return MP_OKAY;
}

/*  s_mp_mod(a, m, c)
Compute c = a (mod m).  Result will always be 0 <= c < m. */
static mp_err s_mp_mod(mp_int *a, const mp_int *m, mp_int *c) {
    mp_err  res;
    int     mag;
    ARGCHK(a != NULL && m != NULL && c != NULL, MP_BADARG);
    if (SIGN(m) == MP_NEG)
	return MP_RANGE;
    /* If |a| > m, we need to divide to get the remainder and take the
    absolute value.
    If |a| < m, we don't need to do any division, just copy and adjust
    the sign (if a is negative).
    If |a| == m, we can simply set the result to zero.
    This order is intended to minimize the average path length of the
    comparison chain on common workloads -- the most frequent cases are
    that |a| != m, so we do those first. */
    if ((mag = s_mp_cmp(a, m)) > 0) {
	if ((res = mp_div(a, m, NULL, c)) != MP_OKAY)
	    return res;
	if (SIGN(c) == MP_NEG) {
	    if ((res = mp_add(c, m, c)) != MP_OKAY)
		return res;
	}
    }
    else if (mag < 0) {
	if ((res = mp_copy(a, c)) != MP_OKAY)
	    return res;
	if (s_mp_cmp_z(a) < 0) {
	    if ((res = mp_add(c, m, c)) != MP_OKAY)
		return res;
	}
    }
    else {
	s_mp_zero(c);
    }
    return MP_OKAY;
}

/*  mp_mod_d(a, d, c)
Compute c = a (mod d).  Result will always be 0 <= c < d */
static mp_err s_mp_mod_d(const mp_int *a, mp_digit d, mp_digit *c) {
    mp_err   res;
    mp_digit rem;
    ARGCHK(a != NULL && c != NULL, MP_BADARG);
    if (s_mp_cmp_d(a, d) > 0) {
	int      pow;

	if (d == 0)
	    return MP_RANGE;
	/* Shortcut for powers of two ... */
	if ((pow = s_mp_ispow2d(d)) >= 0) {
	    mp_digit  mask;
	    mask = (1 << pow) - 1;
	    rem = DIGIT(a, 0) & mask;
	}
	else {
	    /* If the quotient is actually going to be returned, we'll try to
	    avoid hitting the memory allocator by copying the dividend into it
	    and doing the division there.  This can't be any _worse_ than
	    always copying, and will sometimes be better (since it won't make
	    another copy)
	    If it's not going to be returned, we need to allocate a temporary
	    to hold the quotient, which will just be discarded. */
	    mp_int   qp;
	    if ((res = s_mp_init_copy(&qp, a)) != MP_OKAY)
		return res;
	    if ((res = s_mp_div_d(&qp, d, &rem)) != MP_OKAY)
		return res;
	    if (s_mp_cmp_d(&qp, 0) == 0)
		SIGN(&qp) = MP_ZPOS;
	    mp_clear(&qp);
	}
    }
    else {
	if (SIGN(a) == MP_NEG)
	    rem = d - DIGIT(a, 0);
	else
	    rem = DIGIT(a, 0);
    }
    if (c)
	*c = rem;
    return MP_OKAY;
}

/* Primitive comparisons */

/*  s_mp_cmp(a, b)
    Compare |a| <=> |b|, return 0 if equal, <0 if a<b, >0 if a>b  */
static int s_mp_cmp(const mp_int *a, const mp_int *b)
{
    mp_size   ua = USED(a), ub = USED(b);
    if (ua > ub)
	return MP_GT;
    else if (ua < ub)
	return MP_LT;
    else {
	int      ix = ua - 1;
	mp_digit *ap = DIGITS(a) + ix, *bp = DIGITS(b) + ix;
	while (ix >= 0) {
	    if (*ap > *bp)
		return MP_GT;
	    else if (*ap < *bp)
		return MP_LT;
	    --ap; --bp; --ix;
	}
	return MP_EQ;
    }
}

/*  s_mp_cmp_z(a)
Compare a <=> 0.  Returns <0 if a<0, 0 if a=0, >0 if a>0. */
static int s_mp_cmp_z(const mp_int *a) {
    if (SIGN(a) == MP_NEG)
	return MP_LT;
    else if (USED(a) == 1 && DIGIT(a, 0) == 0)
	return MP_EQ;
    else
	return MP_GT;
}

/*  s_mp_cmp_d(a, d)
    Compare |a| <=> d, return 0 if equal, <0 if a<d, >0 if a>d */
static int s_mp_cmp_d(const mp_int *a, mp_digit d)
{
    mp_size  ua = USED(a);
    mp_digit *ap = DIGITS(a);
    if (ua > 1)
	return MP_GT;
    if (*ap < d)
	return MP_LT;
    else if (*ap > d)
	return MP_GT;
    else
	return MP_EQ;
}

/*  s_mp_ispow2(v)
    Returns -1 if the value is not a power of two; otherwise, it returns
    k such that v = 2^k, i.e. lg(v). */
static int s_mp_ispow2(const mp_int *v)
{
    mp_digit d, *dp;
    mp_size  uv = USED(v);
    int      extra = 0, ix;
    d = DIGIT(v, uv - 1); /* most significant digit of v */
    while (d && ((d & 1) == 0)) {
	d >>= 1;
	++extra;
    }
    if (d == 1) {
	ix = uv - 2;
	dp = DIGITS(v) + ix;
	while (ix >= 0) {
	    if (*dp)
		return -1; /* not a power of two */
	    --dp; --ix;
	}
	return ((uv - 1) * (int)DIGIT_BIT) + extra;
    }
    return -1;
}

/*  s_mp_ispow2d(d) */
static int s_mp_ispow2d(mp_digit d)
{
    int   pow = 0;
    while ((d & 1) == 0) {
	++pow; d >>= 1;
    }
    if (d == 1)
	return pow;
    return -1;
}

/*  mp_xgcd(a, b, g, x, y)
Compute g = (a, b) and values x and y satisfying Bezout's identity
(that is, ax + by = g).  This uses the extended binary GCD algorithm
based on the Stein algorithm used for mp_gcd() */
static mp_err s_mp_xgcd(const mp_int *a, const mp_int *b, mp_int *g, mp_int *x, mp_int *y) {
    mp_int   gx, xc, yc, u, v, A, B, C, D;
    mp_int  *clean[9];
    mp_err   res;
    int      last = -1;
    if (s_mp_cmp_z(b) == 0)
	return MP_RANGE;
    /* Initialize all these variables we need */
    if ((res = mp_init(&u)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &u;
    if ((res = mp_init(&v)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &v;
    if ((res = mp_init(&gx)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &gx;
    if ((res = mp_init(&A)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &A;
    if ((res = mp_init(&B)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &B;
    if ((res = mp_init(&C)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &C;
    if ((res = mp_init(&D)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &D;
    if ((res = s_mp_init_copy(&xc, a)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &xc;
    s_mp_abs(&xc, &xc);
    if ((res = s_mp_init_copy(&yc, b)) != MP_OKAY) goto CLEANUP;
    clean[++last] = &yc;
    s_mp_abs(&yc, &yc);
    s_mp_set(&gx, 1);
    /* Divide by two until at least one of them is even */
    while (s_mp_iseven(&xc) == MP_YES && s_mp_iseven(&yc) == MP_YES) {
	s_mp_div_2(&xc);
	s_mp_div_2(&yc);
	if ((res = s_mp_mul_2(&gx)) != MP_OKAY)
	    goto CLEANUP;
    }
    mp_copy(&xc, &u);
    mp_copy(&yc, &v);
    s_mp_set(&A, 1); s_mp_set(&D, 1);
    /* Loop through binary GCD algorithm */
    for (;;) {
	while (s_mp_iseven(&u) == MP_YES) {
	    s_mp_div_2(&u);
	    if (s_mp_iseven(&A) == MP_YES && s_mp_iseven(&B) == MP_YES) {
		s_mp_div_2(&A); s_mp_div_2(&B);
	    }
	    else {
		if ((res = mp_add(&A, &yc, &A)) != MP_OKAY) goto CLEANUP;
		s_mp_div_2(&A);
		if ((res = mp_sub(&B, &xc, &B)) != MP_OKAY) goto CLEANUP;
		s_mp_div_2(&B);
	    }
	}
	while (s_mp_iseven(&v) == MP_YES) {
	    s_mp_div_2(&v);
	    if (s_mp_iseven(&C) == MP_YES && s_mp_iseven(&D) == MP_YES) {
		s_mp_div_2(&C); s_mp_div_2(&D);
	    }
	    else {
		if ((res = mp_add(&C, &yc, &C)) != MP_OKAY) goto CLEANUP;
		s_mp_div_2(&C);
		if ((res = mp_sub(&D, &xc, &D)) != MP_OKAY) goto CLEANUP;
		s_mp_div_2(&D);
	    }
	}
	if (mp_cmp(&u, &v) >= 0) {
	    if ((res = mp_sub(&u, &v, &u)) != MP_OKAY) goto CLEANUP;
	    if ((res = mp_sub(&A, &C, &A)) != MP_OKAY) goto CLEANUP;
	    if ((res = mp_sub(&B, &D, &B)) != MP_OKAY) goto CLEANUP;
	}
	else {
	    if ((res = mp_sub(&v, &u, &v)) != MP_OKAY) goto CLEANUP;
	    if ((res = mp_sub(&C, &A, &C)) != MP_OKAY) goto CLEANUP;
	    if ((res = mp_sub(&D, &B, &D)) != MP_OKAY) goto CLEANUP;
	}
	/* If we're done, copy results to output */
	if (s_mp_cmp_z(&u) == 0) {
	    if (x)
		if ((res = mp_copy(&C, x)) != MP_OKAY) goto CLEANUP;
	    if (y)
		if ((res = mp_copy(&D, y)) != MP_OKAY) goto CLEANUP;
	    if (g)
		if ((res = mp_mul(&gx, &v, g)) != MP_OKAY) goto CLEANUP;
	    break;
	}
    }
CLEANUP:
    while (last >= 0)
	mp_clear(clean[last--]);
    return res;
}

/*------------------------------------------------------------------------*/
/* Random generation functions */

static const int lnz[16] = {
    4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0
};

/* Counts the number of lsbs which are zero before the first zero bit */
int mp_cnt_lsb(const mp_int *a)
{
    unsigned int x;
    mp_digit q, qq;
    /* easy out */
    if (s_mp_iszero(a) == MP_YES) {
	return 0;
    }
    /* scan lower digits until non-zero */
    for (x = 0; (x < a->used) && (a->dp[x] == 0u); x++) {}
    q = a->dp[x];
    x *= DIGIT_BIT;
    /* now scan this digit until a 1 is found */
    if ((q & 1u) == 0u) {
	do {
	    qq = q & 15u;
	    x += lnz[qq];
	    q >>= 4;
	} while (qq == 0u);
    }
    return x;
}

/*  s_mp_rand_platform
    First the OS-specific special cases (*BSD, Windows) */
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
#define S_READ_ARC4RANDOM_C
static mp_err s_read_random(void *p, size_t n)
{
    arc4random_buf(p, n);
    return MP_OKAY;
}
#endif /* *BSD */

#if defined(_WIN32)
#define S_READ_WINCSP_C
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif /* !_WIN32_WINNT */
#ifndef WINVER
#define WINVER 0x0501
#endif /* !WINVER */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
static mp_err s_read_random(void *p, size_t n)
{
    static HCRYPTPROV hProv = 0;
    if (hProv == 0) {
	HCRYPTPROV h = 0;
	if (!CryptAcquireContextW(&h, NULL, MS_DEF_PROV_W, PROV_RSA_FULL,
	    (CRYPT_VERIFYCONTEXT | CRYPT_MACHINE_KEYSET)) &&
	    !CryptAcquireContextW(&h, NULL, MS_DEF_PROV_W, PROV_RSA_FULL,
		CRYPT_VERIFYCONTEXT | CRYPT_MACHINE_KEYSET | CRYPT_NEWKEYSET)) {
	    return MP_ERR;
	}
	hProv = h;
    }
    return CryptGenRandom(hProv, (DWORD)n, (BYTE *)p) ? MP_OKAY : MP_ERR;
}
#endif /* WIN32 */

#if !defined(S_READ_WINCSP_C) && defined(__linux__) && defined(__GLIBC_PREREQ)
#if __GLIBC_PREREQ(2, 25)
#define S_READ_GETRANDOM_C
#include <sys/random.h>
#include <errno.h>
static mp_err s_read_random(void *p, size_t n)
{
    char *q = (char *)p;
    while (n > 0u) {
	ssize_t ret = getrandom(q, n, 0);
	if (ret < 0) {
	    if (errno == EINTR) {
		continue;
	    }
	    return MP_ERR;
	}
	q += ret;
	n -= (size_t)ret;
    }
    return MP_OKAY;
}
#endif /* __GLIBC_PREREQ(2, 25) */
#endif /* !S_READ_WINCSP_C && __linux__ && __GLIBC_PREREQ */

#if !defined(S_READ_WINCSP_C) && !defined(S_READ_GETRANDOM_C) && !defined(S_READ_ARC4RANDOM_C)
#define S_READ_URANDOM_C
#ifndef MP_DEV_URANDOM
#define MP_DEV_URANDOM "/dev/urandom"
#endif /* !MP_DEV_URANDOM */
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
static mp_err s_read_random(void *p, size_t n)
{
    int fd;
    char *q = (char *)p;
    do {
	fd = open(MP_DEV_URANDOM, O_RDONLY);
    } while ((fd == -1) && (errno == EINTR));
    if (fd == -1) return MP_ERR;
    while (n > 0u) {
	ssize_t ret = read(fd, p, n);
	if (ret < 0) {
	    if (errno == EINTR) {
		continue;
	    }
	    close(fd);
	    return MP_ERR;
	}
	q += ret;
	n -= (size_t)ret;
    }
    close(fd);
    return MP_OKAY;
}
#endif  /* !S_READ_WINCSP_C && !S_READ_GETRANDOM_C && !S_READ_ARC4RANDOM_C */

mp_err mp_rand(mp_int *a, int digits)
{
    int i;
    mp_err err;
    s_mp_zero(a);
    if (digits <= 0) {
	return MP_OKAY;
    }
    if ((err = s_mp_grow(a, digits)) != MP_OKAY) {
	return err;
    }
    if ((err = s_read_random(a->dp, (size_t)digits * sizeof(mp_digit))) != MP_OKAY) {
	return err;
    }
    /* TODO: We ensure that the highest digit is nonzero. Should this be removed? */
    while ((a->dp[digits - 1] & MP_MASK) == 0u) {
	if ((err = s_read_random(a->dp + digits - 1, sizeof(mp_digit))) != MP_OKAY) {
	    return err;
	}
    }
    a->used = digits;
    for (i = 0; i < digits; ++i) {
	a->dp[i] &= MP_MASK;
    }
    return MP_OKAY;
}

static int s_mp_prime_miller_rabin(const mp_int *a, const mp_int *b, int *result)
{
    mp_int  n1, y, r;
    int     s, j, err;
    /* default */
    *result = MP_NO;
    /* ensure b > 1 */
    if (mp_cmp_d(b, 1uL) != MP_GT) {
	return MP_VAL;
    }
    /* get n1 = a - 1 */
    if ((err = s_mp_init_copy(&n1, a)) != MP_OKAY) {
	return err;
    }
    if ((err = mp_sub_d(&n1, 1uL, &n1)) != MP_OKAY) {
	goto LBL_N1;
    }
    /* set 2**s * r = n1 */
    if ((err = s_mp_init_copy(&r, &n1)) != MP_OKAY) {
	goto LBL_N1;
    }
    /* count the number of least significant bits
    * which are zero
    */
    s = mp_cnt_lsb(&r);
    /* now divide n - 1 by 2**s */
    s_mp_div_2d(&r, (mp_digit)s);
    /* compute y = b**r mod a */
    if ((err = mp_init(&y)) != MP_OKAY) {
	goto LBL_R;
    }
    if ((err = mp_exptmod(b, &r, a, &y)) != MP_OKAY) {
	goto LBL_Y;
    }
    /* if y != 1 and y != n1 do */
    if ((mp_cmp_d(&y, 1uL) != MP_EQ) && (mp_cmp(&y, &n1) != MP_EQ)) {
	j = 1;
	/* while j <= s-1 and y != n1 */
	while ((j <= (s - 1)) && (mp_cmp(&y, &n1) != MP_EQ)) {
	    if ((err = s_mp_sqrmod(&y, a, &y)) != MP_OKAY) {
		goto LBL_Y;
	    }
	    /* if y == 1 then composite */
	    if (mp_cmp_d(&y, 1uL) == MP_EQ) {
		goto LBL_Y;
	    }
	    ++j;
	}
	/* if y != n1 then composite */
	if (mp_cmp(&y, &n1) != MP_EQ) {
	    goto LBL_Y;
	}
    }
    /* probably prime now */
    *result = MP_YES;
LBL_Y:
    mp_clear(&y);
LBL_R:
    mp_clear(&r);
LBL_N1:
    mp_clear(&n1);
    return err;
}

static const mp_digit ltm_prime_tab[] = {
    0x0002, 0x0003, 0x0005, 0x0007, 0x000B, 0x000D, 0x0011, 0x0013,
    0x0017, 0x001D, 0x001F, 0x0025, 0x0029, 0x002B, 0x002F, 0x0035,
    0x003B, 0x003D, 0x0043, 0x0047, 0x0049, 0x004F, 0x0053, 0x0059,
    0x0061, 0x0065, 0x0067, 0x006B, 0x006D, 0x0071, 0x007F, 0x0083,
    0x0089, 0x008B, 0x0095, 0x0097, 0x009D, 0x00A3, 0x00A7, 0x00AD,
    0x00B3, 0x00B5, 0x00BF, 0x00C1, 0x00C5, 0x00C7, 0x00D3, 0x00DF,
    0x00E3, 0x00E5, 0x00E9, 0x00EF, 0x00F1, 0x00FB, 0x0101, 0x0107,
    0x010D, 0x010F, 0x0115, 0x0119, 0x011B, 0x0125, 0x0133, 0x0137,

    0x0139, 0x013D, 0x014B, 0x0151, 0x015B, 0x015D, 0x0161, 0x0167,
    0x016F, 0x0175, 0x017B, 0x017F, 0x0185, 0x018D, 0x0191, 0x0199,
    0x01A3, 0x01A5, 0x01AF, 0x01B1, 0x01B7, 0x01BB, 0x01C1, 0x01C9,
    0x01CD, 0x01CF, 0x01D3, 0x01DF, 0x01E7, 0x01EB, 0x01F3, 0x01F7,
    0x01FD, 0x0209, 0x020B, 0x021D, 0x0223, 0x022D, 0x0233, 0x0239,
    0x023B, 0x0241, 0x024B, 0x0251, 0x0257, 0x0259, 0x025F, 0x0265,
    0x0269, 0x026B, 0x0277, 0x0281, 0x0283, 0x0287, 0x028D, 0x0293,
    0x0295, 0x02A1, 0x02A5, 0x02AB, 0x02B3, 0x02BD, 0x02C5, 0x02CF,

    0x02D7, 0x02DD, 0x02E3, 0x02E7, 0x02EF, 0x02F5, 0x02F9, 0x0301,
    0x0305, 0x0313, 0x031D, 0x0329, 0x032B, 0x0335, 0x0337, 0x033B,
    0x033D, 0x0347, 0x0355, 0x0359, 0x035B, 0x035F, 0x036D, 0x0371,
    0x0373, 0x0377, 0x038B, 0x038F, 0x0397, 0x03A1, 0x03A9, 0x03AD,
    0x03B3, 0x03B9, 0x03C7, 0x03CB, 0x03D1, 0x03D7, 0x03DF, 0x03E5,
    0x03F1, 0x03F5, 0x03FB, 0x03FD, 0x0407, 0x0409, 0x040F, 0x0419,
    0x041B, 0x0425, 0x0427, 0x042D, 0x043F, 0x0443, 0x0445, 0x0449,
    0x044F, 0x0455, 0x045D, 0x0463, 0x0469, 0x047F, 0x0481, 0x048B,

    0x0493, 0x049D, 0x04A3, 0x04A9, 0x04B1, 0x04BD, 0x04C1, 0x04C7,
    0x04CD, 0x04CF, 0x04D5, 0x04E1, 0x04EB, 0x04FD, 0x04FF, 0x0503,
    0x0509, 0x050B, 0x0511, 0x0515, 0x0517, 0x051B, 0x0527, 0x0529,
    0x052F, 0x0551, 0x0557, 0x055D, 0x0565, 0x0577, 0x0581, 0x058F,
    0x0593, 0x0595, 0x0599, 0x059F, 0x05A7, 0x05AB, 0x05AD, 0x05B3,
    0x05BF, 0x05C9, 0x05CB, 0x05CF, 0x05D1, 0x05D5, 0x05DB, 0x05E7,
    0x05F3, 0x05FB, 0x0607, 0x060D, 0x0611, 0x0617, 0x061F, 0x0623,
    0x062B, 0x062F, 0x063D, 0x0641, 0x0647, 0x0649, 0x064D, 0x0653
};

static int s_mp_prime_is_divisible(const mp_int *a, int *result)
{
    int     err, ix;
    mp_digit res;
    /* default to not */
    *result = MP_NO;
    for (ix = 0; ix < PRIME_SIZE; ix++) {
	/* what is a mod LBL_prime_tab[ix] */
	if ((err = s_mp_mod_d(a, ltm_prime_tab[ix], &res)) != MP_OKAY) {
	    return err;
	}
	/* is the residue zero? */
	if (res == 0u) {
	    *result = MP_YES;
	    return MP_OKAY;
	}
    }
    return MP_OKAY;
}

/*  Sets result to 1 if probably prime, 0 otherwise */
static int s_mp_prime_is_prime(const mp_int *a, int t, int *result)
{
    mp_int  b;
    int     ix, err, res;
    /* default to no */
    *result = MP_NO;
    /* valid value of t? */
    if ((t <= 0) || (t > PRIME_SIZE)) {
	return MP_VAL;
    }
    /* is the input equal to one of the primes in the table? */
    for (ix = 0; ix < PRIME_SIZE; ix++) {
	if (mp_cmp_d(a, ltm_prime_tab[ix]) == MP_EQ) {
	    *result = 1;
	    return MP_OKAY;
	}
    }
    /* first perform trial division */
    if ((err = s_mp_prime_is_divisible(a, &res)) != MP_OKAY) {
	return err;
    }
    /* return if it was trivially divisible */
    if (res == MP_YES) {
	return MP_OKAY;
    }
    /* now perform the miller-rabin rounds */
    if ((err = mp_init(&b)) != MP_OKAY) {
	return err;
    }
    for (ix = 0; ix < t; ix++) {
	/* set the prime */
	s_mp_set(&b, ltm_prime_tab[ix]);
	if ((err = s_mp_prime_miller_rabin(a, &b, &res)) != MP_OKAY) {
	    goto LBL_B;
	}
	if (res == MP_NO) {
	    goto LBL_B;
	}
    }
    /* passed the test */
    *result = MP_YES;
LBL_B:
    mp_clear(&b);
    return err;
}

static const struct
{
    int k, t;
} sizes[] = {
    { 128,    28 },
    { 256,    16 },
    { 384,    10 },
    { 512,     7 },
    { 640,     6 },
    { 768,     5 },
    { 896,     4 },
    { 1024,     4 }
};

/*  returns # of RM trials required for a given bit size */
int mp_prime_rabin_miller_trials(int size)
{
    int x;
    for (x = 0; x < (int)(sizeof(sizes) / (sizeof(sizes[0]))); x++) {
	if (sizes[x].k == size) {
	    return sizes[x].t;
	}
	else if (sizes[x].k > size) {
	    return (x == 0) ? sizes[0].t : sizes[x - 1].t;
	}
    }
    return sizes[x - 1].t + 1;
}

/*  This is possibly the mother of all prime generation functions, muahahahahaha! */
int mp_prime_random_ex(mp_int *a, int t, int size, int flags, ltm_prime_callback cb)
{
    unsigned char *tmp, maskAND, maskOR_msb, maskOR_lsb;
    int res, err, bsize, maskOR_msb_offset;
    /* sanity check the input */
    if ((size <= 1) || (t <= 0)) {
	return MP_VAL;
    }
    /* calc the byte size */
    bsize = (size >> 3) + ((size & 7) ? 1 : 0);
    /* we need a buffer of bsize bytes */
    tmp = OPT_CAST(unsigned char) XMALLOC((size_t)bsize);
    if (tmp == NULL) {
	return MP_MEM;
    }
    /* calc the maskAND value for the MSbyte*/
    maskAND = ((size & 7) == 0) ? 0xFF : (0xFF >> (8 - (size & 7)));
    /* calc the maskOR_msb */
    maskOR_msb = 0;
    maskOR_msb_offset = ((size & 7) == 1) ? 1 : 0;
    /* get the maskOR_lsb */
    maskOR_lsb = 1;
    if ((flags & LTM_PRIME_BBS) != 0) {
	maskOR_lsb |= 3;
    }
    do {
	/* read the bytes */
	if (cb(tmp, bsize) != bsize) {
	    err = MP_VAL;
	    goto error;
	}
	/* work over the MSbyte */
	tmp[0] &= maskAND;
	tmp[0] |= 1 << ((size - 1) & 7);
	/* mix in the maskORs */
	tmp[maskOR_msb_offset] |= maskOR_msb;
	tmp[bsize - 1] |= maskOR_lsb;
	/* read it in */
	if ((err = mp_read_unsigned_bin(a, tmp, bsize)) != MP_OKAY) {
	    goto error;
	}
	/* is it prime? */
	if ((err = s_mp_prime_is_prime(a, t, &res)) != MP_OKAY) {
	    goto error;
	}
	if (res == MP_NO) {
	    continue;
	}
    } while (res == MP_NO);
error:
    XFREE(tmp);
    return err;
}

/*------------------------------------------------------------------------*/
/* HERE THERE BE DRAGONS                                                  */
/* crc==4242132123, version==2, Sat Feb 02 06:43:52 2002 */

/* $Source$ */
/* $Revision: 204105 $ */
/* $Date: 2019-12-19 14:04:56 +0300 (Чт, 19 дек 2019) $ */
