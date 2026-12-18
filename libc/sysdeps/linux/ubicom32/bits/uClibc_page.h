/* Supply an architecture specific value for PAGE_SIZE and friends.  */

#ifndef _UCLIBC_PAGE_H
#define _UCLIBC_PAGE_H

/* PAGE_SHIFT determines the page size: 16K on IP8K (v5), 4K before.  */
#ifdef __UBICOM32_V5__
# define PAGE_SHIFT	14
#else
# define PAGE_SHIFT	12
#endif

#endif /* _UCLIBC_PAGE_H */
