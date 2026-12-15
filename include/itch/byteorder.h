#ifndef ITCH_BYTEORDER_H
#define ITCH_BYTEORDER_H

#include <stdint.h>
#include <string.h>
#include <endian.h> /* glibc; Linux-specific */

static inline uint16_t load_be16(const uint8_t *p)
{
	uint16_t raw;
	memcpy(&raw, p, sizeof(raw));
	return be16toh(raw);
}

static inline uint32_t load_be32(const uint8_t *p)
{
	uint32_t raw;
	memcpy(&raw, p, sizeof(raw));
	return be32toh(raw);
}

static inline uint64_t load_be48(const uint8_t *p)
{
	return ((uint64_t)load_be16(p) << 32 | load_be32(p + 2));
}

static inline uint64_t load_be64(const uint8_t *p)
{
	uint64_t raw;
	memcpy(&raw, p, sizeof(raw));
	return be64toh(raw);
}

#endif /* ITCH_BYTEORDER_H */
