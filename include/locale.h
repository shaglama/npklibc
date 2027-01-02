#ifndef NPKLIBC_LOCALE_H
#define NPKLIBC_LOCALE_H
#include <bits/features.h>
#include <bits/null.h>
__NPK_BEGIN

#define LC_CTYPE 0
#define LC_NUMERIC 1
#define LC_TIME 2
#define LC_COLLATE 3
#define LC_MONETARY 4
#define LC_ALL 6

struct lconv {
    char *decimal_point, *thousands_sep, *grouping;
    char *int_curr_symbol, *currency_symbol;
    char *mon_decimal_point, *mon_thousands_sep, *mon_grouping;
    char *positive_sign, *negative_sign;
    char int_frac_digits, frac_digits;
    char p_cs_precedes, p_sep_by_space, n_cs_precedes, n_sep_by_space;
    char p_sign_posn, n_sign_posn;
    char int_p_cs_precedes, int_p_sep_by_space, int_n_cs_precedes, int_n_sep_by_space;
    char int_p_sign_posn, int_n_sign_posn;
};

char *setlocale(int, const char *);
struct lconv *localeconv(void);

#if __NPK_POSIX_ANY
#define LC_MESSAGES 5
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
#define LC_GLOBAL_LOCALE ((locale_t)-1L)
#define LC_CTYPE_MASK (1 << LC_CTYPE)
#define LC_NUMERIC_MASK (1 << LC_NUMERIC)
#define LC_TIME_MASK (1 << LC_TIME)
#define LC_COLLATE_MASK (1 << LC_COLLATE)
#define LC_MONETARY_MASK (1 << LC_MONETARY)
#define LC_MESSAGES_MASK (1 << LC_MESSAGES)
#define LC_ALL_MASK (LC_CTYPE_MASK | LC_NUMERIC_MASK | LC_TIME_MASK | \
                     LC_COLLATE_MASK | LC_MONETARY_MASK | LC_MESSAGES_MASK)
locale_t newlocale(int, const char *, locale_t);
locale_t duplocale(locale_t);
void freelocale(locale_t);
locale_t uselocale(locale_t);
#endif
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
const char *getlocalename_l(int, locale_t);
#endif
__NPK_END
#endif
