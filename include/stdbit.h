#ifndef NPKLIBC_STDBIT_H
#define NPKLIBC_STDBIT_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <stdint.h>
__NPK_BEGIN

#define __STDC_VERSION_STDBIT_H__ 202311L
#define __STDC_ENDIAN_LITTLE__ 1234
#define __STDC_ENDIAN_BIG__ 4321
#define __STDC_ENDIAN_NATIVE__ __STDC_ENDIAN_LITTLE__

unsigned int stdc_leading_zeros_uc(unsigned char);
unsigned int stdc_leading_zeros_us(unsigned short);
unsigned int stdc_leading_zeros_ui(unsigned int);
unsigned int stdc_leading_zeros_ul(unsigned long);
unsigned int stdc_leading_zeros_ull(unsigned long long);

unsigned int stdc_leading_ones_uc(unsigned char);
unsigned int stdc_leading_ones_us(unsigned short);
unsigned int stdc_leading_ones_ui(unsigned int);
unsigned int stdc_leading_ones_ul(unsigned long);
unsigned int stdc_leading_ones_ull(unsigned long long);

unsigned int stdc_trailing_zeros_uc(unsigned char);
unsigned int stdc_trailing_zeros_us(unsigned short);
unsigned int stdc_trailing_zeros_ui(unsigned int);
unsigned int stdc_trailing_zeros_ul(unsigned long);
unsigned int stdc_trailing_zeros_ull(unsigned long long);

unsigned int stdc_trailing_ones_uc(unsigned char);
unsigned int stdc_trailing_ones_us(unsigned short);
unsigned int stdc_trailing_ones_ui(unsigned int);
unsigned int stdc_trailing_ones_ul(unsigned long);
unsigned int stdc_trailing_ones_ull(unsigned long long);

unsigned int stdc_first_leading_zero_uc(unsigned char);
unsigned int stdc_first_leading_zero_us(unsigned short);
unsigned int stdc_first_leading_zero_ui(unsigned int);
unsigned int stdc_first_leading_zero_ul(unsigned long);
unsigned int stdc_first_leading_zero_ull(unsigned long long);

unsigned int stdc_first_leading_one_uc(unsigned char);
unsigned int stdc_first_leading_one_us(unsigned short);
unsigned int stdc_first_leading_one_ui(unsigned int);
unsigned int stdc_first_leading_one_ul(unsigned long);
unsigned int stdc_first_leading_one_ull(unsigned long long);

unsigned int stdc_first_trailing_zero_uc(unsigned char);
unsigned int stdc_first_trailing_zero_us(unsigned short);
unsigned int stdc_first_trailing_zero_ui(unsigned int);
unsigned int stdc_first_trailing_zero_ul(unsigned long);
unsigned int stdc_first_trailing_zero_ull(unsigned long long);

unsigned int stdc_first_trailing_one_uc(unsigned char);
unsigned int stdc_first_trailing_one_us(unsigned short);
unsigned int stdc_first_trailing_one_ui(unsigned int);
unsigned int stdc_first_trailing_one_ul(unsigned long);
unsigned int stdc_first_trailing_one_ull(unsigned long long);

unsigned int stdc_count_zeros_uc(unsigned char);
unsigned int stdc_count_zeros_us(unsigned short);
unsigned int stdc_count_zeros_ui(unsigned int);
unsigned int stdc_count_zeros_ul(unsigned long);
unsigned int stdc_count_zeros_ull(unsigned long long);

unsigned int stdc_count_ones_uc(unsigned char);
unsigned int stdc_count_ones_us(unsigned short);
unsigned int stdc_count_ones_ui(unsigned int);
unsigned int stdc_count_ones_ul(unsigned long);
unsigned int stdc_count_ones_ull(unsigned long long);

__NPK_BOOL stdc_has_single_bit_uc(unsigned char);
__NPK_BOOL stdc_has_single_bit_us(unsigned short);
__NPK_BOOL stdc_has_single_bit_ui(unsigned int);
__NPK_BOOL stdc_has_single_bit_ul(unsigned long);
__NPK_BOOL stdc_has_single_bit_ull(unsigned long long);

unsigned int stdc_bit_width_uc(unsigned char);
unsigned int stdc_bit_width_us(unsigned short);
unsigned int stdc_bit_width_ui(unsigned int);
unsigned int stdc_bit_width_ul(unsigned long);
unsigned int stdc_bit_width_ull(unsigned long long);

unsigned char stdc_bit_floor_uc(unsigned char);
unsigned short stdc_bit_floor_us(unsigned short);
unsigned int stdc_bit_floor_ui(unsigned int);
unsigned long stdc_bit_floor_ul(unsigned long);
unsigned long long stdc_bit_floor_ull(unsigned long long);

unsigned char stdc_bit_ceil_uc(unsigned char);
unsigned short stdc_bit_ceil_us(unsigned short);
unsigned int stdc_bit_ceil_ui(unsigned int);
unsigned long stdc_bit_ceil_ul(unsigned long);
unsigned long long stdc_bit_ceil_ull(unsigned long long);

/* The type-generic forms need C. C++ callers name the typed functions. */
#ifndef __cplusplus
#define __NPK_STDBIT(fn, x) \
    _Generic((x), \
        unsigned char: fn##_uc, \
        unsigned short: fn##_us, \
        unsigned int: fn##_ui, \
        unsigned long: fn##_ul, \
        unsigned long long: fn##_ull)(x)

#define stdc_leading_zeros(x) __NPK_STDBIT(stdc_leading_zeros, (x))
#define stdc_leading_ones(x) __NPK_STDBIT(stdc_leading_ones, (x))
#define stdc_trailing_zeros(x) __NPK_STDBIT(stdc_trailing_zeros, (x))
#define stdc_trailing_ones(x) __NPK_STDBIT(stdc_trailing_ones, (x))
#define stdc_first_leading_zero(x) __NPK_STDBIT(stdc_first_leading_zero, (x))
#define stdc_first_leading_one(x) __NPK_STDBIT(stdc_first_leading_one, (x))
#define stdc_first_trailing_zero(x) __NPK_STDBIT(stdc_first_trailing_zero, (x))
#define stdc_first_trailing_one(x) __NPK_STDBIT(stdc_first_trailing_one, (x))
#define stdc_count_zeros(x) __NPK_STDBIT(stdc_count_zeros, (x))
#define stdc_count_ones(x) __NPK_STDBIT(stdc_count_ones, (x))
#define stdc_has_single_bit(x) __NPK_STDBIT(stdc_has_single_bit, (x))
#define stdc_bit_width(x) __NPK_STDBIT(stdc_bit_width, (x))
#define stdc_bit_floor(x) __NPK_STDBIT(stdc_bit_floor, (x))
#define stdc_bit_ceil(x) __NPK_STDBIT(stdc_bit_ceil, (x))

#endif
__NPK_END
#endif
