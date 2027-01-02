#ifndef NPKLIBC_ENDIAN_H
#define NPKLIBC_ENDIAN_H
#include <bits/features.h>
#include <stdint.h>
__NPK_BEGIN

#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN 4321
#define BYTE_ORDER LITTLE_ENDIAN
#if __NPK_GNU || __NPK_DEFAULT
#define PDP_ENDIAN 3412
#define __LITTLE_ENDIAN 1234
#define __BIG_ENDIAN 4321
#define __PDP_ENDIAN 3412
#define __BYTE_ORDER __LITTLE_ENDIAN
#endif

static inline uint16_t __npk_bswap16(uint16_t __x) {
    return (uint16_t)((__x >> 8) | (__x << 8));
}
static inline uint32_t __npk_bswap32(uint32_t __x) {
    return ((__x & 0xffU) << 24) | ((__x & 0xff00U) << 8) |
           ((__x >> 8) & 0xff00U) | (__x >> 24);
}
static inline uint64_t __npk_bswap64(uint64_t __x) {
    return ((uint64_t)__npk_bswap32((uint32_t)__x) << 32) |
           __npk_bswap32((uint32_t)(__x >> 32));
}

uint16_t htobe16(uint16_t);
uint16_t be16toh(uint16_t);
uint32_t htobe32(uint32_t);
uint32_t be32toh(uint32_t);
uint64_t htobe64(uint64_t);
uint64_t be64toh(uint64_t);
uint16_t htole16(uint16_t);
uint16_t le16toh(uint16_t);
uint32_t htole32(uint32_t);
uint32_t le32toh(uint32_t);
uint64_t htole64(uint64_t);
uint64_t le64toh(uint64_t);

#define htobe16(x) __npk_bswap16((uint16_t)(x))
#define be16toh(x) __npk_bswap16((uint16_t)(x))
#define htobe32(x) __npk_bswap32((uint32_t)(x))
#define be32toh(x) __npk_bswap32((uint32_t)(x))
#define htobe64(x) __npk_bswap64((uint64_t)(x))
#define be64toh(x) __npk_bswap64((uint64_t)(x))
#define htole16(x) ((uint16_t)(x))
#define le16toh(x) ((uint16_t)(x))
#define htole32(x) ((uint32_t)(x))
#define le32toh(x) ((uint32_t)(x))
#define htole64(x) ((uint64_t)(x))
#define le64toh(x) ((uint64_t)(x))
__NPK_END
#endif
