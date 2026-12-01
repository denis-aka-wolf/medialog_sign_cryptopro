/* LibTomCrypt, modular cryptographic library -- Tom St Denis
 *
 * LibTomCrypt is a library that provides various cryptographic
 * algorithms in a highly modular and flexible manner.
 *
 * The library is free for all purposes without any express
 * guarantee it works.
 */
#include "tomcrypt.h"
#include <stdarg.h>

 /**
   @file crypt_inits.c

   Provide math library functions for dynamic languages
   like Python - Larry Bugbee, February 2013
 */

void crypt_argchk(const char *v, const char *s, int d)
{
    fprintf(stderr, "LTC_ARGCHK '%s' failure on line %d of file %s\n", v, d, s);
    abort();
}

int ltc_init_multi(void **a, ...)
{
    void    **cur = a;
    int       np = 0;
    va_list   args;
    va_start(args, a);
    while (cur != NULL) {
	if (mp_init(cur) != CRYPT_OK) {
	    /* failed */
	    va_list clean_list;

	    va_start(clean_list, a);
	    cur = a;
	    while (np--) {
		mp_clear(*cur);
		cur = va_arg(clean_list, void**);
	    }
	    va_end(clean_list);
	    va_end(args);
	    return CRYPT_MEM;
	}
	++np;
	cur = va_arg(args, void**);
    }
    va_end(args);
    return CRYPT_OK;
}

void ltc_deinit_multi(void *a, ...)
{
    void     *cur = a;
    va_list   args;
    va_start(args, a);
    while (cur != NULL) {
	mp_clear(cur);
	cur = va_arg(args, void *);
    }
    va_end(args);
}

void ltc_cleanup_multi(void **a, ...)
{
    void **cur = a;
    va_list args;
    va_start(args, a);
    while (cur != NULL) {
	if (*cur != NULL) {
	    mp_clear(*cur);
	    *cur = NULL;
	}
	cur = va_arg(args, void**);
    }
    va_end(args);
}

/* ref:         HEAD -> develop */
/* git commit:  a94b02be9468d8cc0e21dd4794917b245a62ed90 */
/* commit time: 2018-05-24 17:08:28 +0200 */
