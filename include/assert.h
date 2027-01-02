/* Re-evaluate NDEBUG on every inclusion. */
#undef assert
#undef static_assert
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#define static_assert _Static_assert
#endif
#ifdef NDEBUG
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#define assert(...) ((void)0)
#else
#define assert(expr) ((void)0)
#endif
#else
_Noreturn void __npk_assert_fail(const char *, const char *, int, const char *);
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#define assert(...) ((__VA_ARGS__) ? (void)0 : __npk_assert_fail(#__VA_ARGS__, __FILE__, __LINE__, __func__))
#else
#define assert(expr) ((expr) ? (void)0 : __npk_assert_fail(#expr, __FILE__, __LINE__, __func__))
#endif
#endif
