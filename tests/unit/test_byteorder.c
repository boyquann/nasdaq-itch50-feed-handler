#include "itch/byteorder.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

static int failures = 0;

static void check(const char *name, uint64_t got, uint64_t want)
{
	if (got == want) {
		printf("PASS %-24s got %" PRIu64 " (0x%" PRIx64 ")\n", name, got, got);
	} else {
		printf("FAIL %-24s got %" PRIu64 "(0x: %" PRIx64 "), want %" PRIu64 "(0x: %" PRIx64 ")\n", name, got, got, want, want);
		failures++;
	}
}

int main(void)
{
	/* 2-byte numbers */
	const uint8_t a[2] = {0x00, 0x27};
	const uint8_t b[2] = {0x01, 0x00};
	const uint8_t c[2] = {0xFF, 0xFF};
	const uint8_t d[2] = {0x12, 0x34};

	/* 4-byte numbers */
	const uint8_t e[4] = {0x00, 0x00, 0x00, 0x27};
	const uint8_t f[4] = {0x12, 0x34, 0x56, 0x78};
	const uint8_t g[4] = {0xFF, 0xFF, 0xFF, 0xFF};

	/* 8-byte numbers */
	const uint8_t h[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
	const uint8_t i[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xE9};
	const uint8_t j[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

	/* 6-byte numbers */
	const uint8_t k[6] = {0x0a, 0x11, 0xea, 0x0e, 0x8c, 0x43};
	const uint8_t l[6] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x00};
	const uint8_t m[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

	/* see the each byte tier value before the byte-order */
	uint16_t raw_16;
	memcpy(&raw_16, a, sizeof(raw_16));
	printf("raw_16 BEFORE be16toh: %u (0x%04x)\n", (unsigned)raw_16, (unsigned)raw_16);

	uint32_t raw_32;
	memcpy(&raw_32, e, sizeof(raw_32));
	printf("raw_32 BEFORE be32toh: %u (0x%04x)\n", (unsigned)raw_32, (unsigned)raw_32);

	uint64_t raw_48 = 0;
	memcpy(&raw_48, k, 6);
	printf("raw_48 BEFORE to host-order: %" PRIu64 "(0x%04" PRIx64")\n", raw_48, raw_48);

	uint64_t raw_64;
	memcpy(&raw_64, h, sizeof(raw_64));
	printf("raw_64 BEFORE be64toh: %" PRIu64 "(0x%04" PRIx64")\n", raw_64, raw_64);
	
	/* check the known inputs */
	check("00 27", load_be16(a), 39);
	check("01 00", load_be16(b), 256);
	check("FF FF", load_be16(c), 65535);
	check("12 34", load_be16(d), 0x1234); /* 4660 */
	
	check("00 00 00 27", load_be32(e), 39);
	check("12 34 56 78", load_be32(f), 0x12345678);
	check("FF FF FF FF", load_be32(g), 0xFFFFFFFF);

	check("01 02 03 04 05 06 07 08", load_be64(h), 0x0102030405060708);
	check("00 00 00 00 00 00 03 E9", load_be64(i), 1001);
	check("FF FF FF FF FF FF FF FF", load_be64(j), 0xFFFFFFFFFFFFFFFF);

	check("0a 11 ea 0e 8c 43", load_be48(k), 11072057543747);
	check("00 01 00 00 00 00", load_be48(l), 4294967296);
	check("FF FF FF FF FF FF", load_be48(m), 0xFFFFFFFFFFFF);

	/* An odd address. _Alignas(64) makes buf start with a multiple 
	  of 64, so buf + 55 is guaranteed to be odd. */
	_Alignas(64) uint8_t buf[64] = {0};
	buf[55] = 0x01;
	buf[56] = 0x02;
       	buf[57] = 0x03;
       	buf[58]	= 0x04;
       	buf[59] = 0x05;
       	buf[60] = 0x06;
       	buf[61] = 0x07;
       	buf[62] = 0x08;	

	if (((uintptr_t)(buf + 55) & 1u) == 0) {
		printf("buf + 55 is not odd\n");
		failures++;
	}

	check("be16 offset 55", load_be16(buf + 55), 0x0102);
	check("be32 offset 55", load_be32(buf + 55), 0x01020304);
	check("be48 offset 55", load_be48(buf + 55), 0x010203040506);
	check("be64 offset 55", load_be64(buf + 55), 0x0102030405060708);

#ifdef SHOW_BAD_CAST
	/* Deliberately wrong: pretend a uint16_t lives at an odd address */
	uint16_t bad = *(const uint16_t *)(buf + 55);
	printf("bad cast gave %u\n", (unsigned)bad);

#endif
	return failures ? 1 : 0;
}

