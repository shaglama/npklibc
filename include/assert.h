/* Re-evaluate NDEBUG on every inclusion. */
#undef assert
#undef static_assert
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#define static_assert _Static_assert
#endif
#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
_Noreturn void __npk_assert_fail(const char *, const char *, int, const char *);
#define assert(expr) ((expr) ? (void)0 : __npk_assert_fail(#expr, __FILE__, __LINE__, __func__))
#endif
