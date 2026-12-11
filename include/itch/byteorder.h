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

#endif /* ITCH_BYTEORDER_H */
