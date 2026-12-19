/*
 * Copyright (C) 2003-2006     Manuel Novoa III
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */
/* Define a maximal floating point type, and the associated constants
 * that are defined for the floating point types in float.h.
 *
 * This is to support archs that are missing long double, or even double.
 */

#ifndef _UCLIBC_FPMAX_H
#define _UCLIBC_FPMAX_H

#include <features.h>
#include <float.h>

#ifdef __UCLIBC_HAS_FLOATS__

#if defined(LDBL_MANT_DIG)

typedef long double __fpmax_t;
#define FPMAX_TYPE           3

#define FPMAX_MANT_DIG       LDBL_MANT_DIG
#define FPMAX_DIG            LDBL_DIG
#define FPMAX_EPSILON        LDBL_EPSILON
#define FPMAX_MIN_EXP        LDBL_MIN_EXP
#define FPMAX_MIN            LDBL_MIN
#define FPMAX_MIN_10_EXP     LDBL_MIN_10_EXP
#define FPMAX_MAX_EXP        LDBL_MAX_EXP
#define FPMAX_MAX            LDBL_MAX
#define FPMAX_MAX_10_EXP     LDBL_MAX_10_EXP

#elif defined(DBL_MANT_DIG)

typedef double __fpmax_t;
#define FPMAX_TYPE           2

#define FPMAX_MANT_DIG       DBL_MANT_DIG
#define FPMAX_DIG            DBL_DIG
#define FPMAX_EPSILON        DBL_EPSILON
#define FPMAX_MIN_EXP        DBL_MIN_EXP
#define FPMAX_MIN            DBL_MIN
#define FPMAX_MIN_10_EXP     DBL_MIN_10_EXP
#define FPMAX_MAX_EXP        DBL_MAX_EXP
#define FPMAX_MAX            DBL_MAX
#define FPMAX_MAX_10_EXP     DBL_MAX_10_EXP

#elif defined(FLT_MANT_DIG)

typedef float __fpmax_t;
#define FPMAX_TYPE           1

#define FPMAX_MANT_DIG       FLT_MANT_DIG
#define FPMAX_DIG            FLT_DIG
#define FPMAX_EPSILON        FLT_EPSILON
#define FPMAX_MIN_EXP        FLT_MIN_EXP
#define FPMAX_MIN            FLT_MIN
#define FPMAX_MIN_10_EXP     FLT_MIN_10_EXP
#define FPMAX_MAX_EXP        FLT_MAX_EXP
#define FPMAX_MAX            FLT_MAX
#define FPMAX_MAX_10_EXP     FLT_MAX_10_EXP

#else
#error unable to determine appropriate type for __fpmax_t!
#endif

#ifndef DECIMAL_DIG

#if !defined(FLT_RADIX) || (FLT_RADIX != 2)
#error unable to compensate for missing DECIMAL_DIG!
#endif

/*  ceil (1 + #mantissa * log10 (FLT_RADIX)) */
#define DECIMAL_DIG   (1 + (((FPMAX_MANT_DIG * 100) + 331) / 332))

#endif /* DECIMAL_DIG */

#if defined _LIBC && defined IS_IN_libc
/* prec: the type the result is rounded for, 0 float, 1 double, 2 __fpmax_t. */
extern __fpmax_t __strtofpmax(const char *str, char **endptr, int exp_adjust,
							  int prec) attribute_hidden;

#ifdef __UCLIBC_HAS_XLOCALE__
extern __fpmax_t __strtofpmax_l(const char *str, char **endptr, int exp_adjust,
								int prec, __locale_t locale_arg) attribute_hidden;
#endif

#ifdef __UCLIBC_HAS_WCHAR__
extern __fpmax_t __wcstofpmax(const wchar_t *wcs, wchar_t **endptr,
							  int exp_adjust, int prec) attribute_hidden;

#ifdef __UCLIBC_HAS_XLOCALE__
extern __fpmax_t __wcstofpmax_l(const wchar_t *wcs, wchar_t **endptr,
								int exp_adjust, int prec, __locale_t locale_arg) attribute_hidden;
#endif
#endif /* __UCLIBC_HAS_WCHAR__ */
#endif /* _LIBC */

/* Is an __fpmax_t 0 or +/- infinity?  Classified, not computed. */

#if FPMAX_TYPE == 3 && defined __m68k__ && !defined __HAVE_68881__ \
	&& LDBL_MANT_DIG == 64
/* m68k without an FPU: gcc tests isinf as !(|x| <= LDBL_MAX), and
   libgcc's XFmode comparisons convert to double, where LDBL_MAX is
   already infinite -- so infinity was never seen and printf("%g", inf)
   looped.  Read the 96-bit format instead: 15-bit exponent, 16 bits of
   padding, 64-bit mantissa whose explicit integer bit m68k ignores.  */
static __inline__ int __fpmax_isinf(__fpmax_t x)
{
	union {
		__fpmax_t x;
		struct {
			unsigned short se, pad;
			unsigned int hi, lo;
		} w;
	} u = { x };

	return (u.w.se & 0x7fff) == 0x7fff
		&& (u.w.hi & 0x7fffffff) == 0 && u.w.lo == 0;
}
#define __FPMAX_ZERO_OR_INF_CHECK(x)  ((x) == 0 || __fpmax_isinf(x))
#elif __GNUC_PREREQ (4,3)
#define __FPMAX_ZERO_OR_INF_CHECK(x)  ((x) == 0 || __builtin_isinf(x))
#else
/* Older gcc calls isinf, which is in libm; compare as later gcc do.  */
#define __FPMAX_ZERO_OR_INF_CHECK(x) \
	((x) == 0 || (x) > FPMAX_MAX || (x) < -FPMAX_MAX)
#endif

#endif /* __UCLIBC_HAS_FLOATS__ */

#endif /* _UCLIBC_FPMAX_H */
