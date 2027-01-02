#ifndef NPKLIBC_STDC_PREDEF_H
#define NPKLIBC_STDC_PREDEF_H
#ifndef _STDC_PREDEF_H
#define _STDC_PREDEF_H 1
#endif

/* Pre-included by GCC and npkcee in hosted builds without -nostdinc.
   Keep free of feature-test macros and public identifiers. */
#ifndef __STDC_ISO_10646__
#define __STDC_ISO_10646__ 201706L
#endif
#if !defined(__STDC_IEC_559__) && (!defined(__GCC_IEC_559) || __GCC_IEC_559 > 0)
#define __STDC_IEC_559__ 1
#endif
#ifndef __STDC_UTF_16__
#define __STDC_UTF_16__ 1
#endif
#ifndef __STDC_UTF_32__
#define __STDC_UTF_32__ 1
#endif
#endif
