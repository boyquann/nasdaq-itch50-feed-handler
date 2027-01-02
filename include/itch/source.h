#ifndef ITCH_SOURCE_H
#define ITCH_SOURCE_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct itch_map {
	const uint8_t *data; /* the file's first byte (NULL for an empty file) */
	size_t size; /* the file's size in bytes */
};

struct itch_reader {
	int fd;
	uint8_t *buf;
	size_t cap; /* buffer size */
	size_t len; /* number of valid bytes in buf */
	uint64_t base; /* file offset of buf[0] */
	bool eof; /* whether read() has returned 0 */
};

/* tail refers to the leftover bytes in the buffer */
enum itch_refill_status {
	ITCH_REFILL_OK, /* bytes were added after the tail. Refill was successful */
	ITCH_REFILL_EOF, /* read() returned 0. An empty tail means a clean end otherwise, it is a truncation at base */
	ITCH_REFILL_TOO_BIG, /* tail fills the buffer completely with no space, so refill is impossible */
	ITCH_REFILL_ERROR, /* read() failed. errno is set for the caller */
};

/* Map the file at `path`. Returns 0 on success, -1 on failure with errno set.
   An empty file succeeds with data == NULL and size == 0. */
int itch_map_open(struct itch_map *m, const char *path);

/* releases the mapping */
void itch_map_close(struct itch_map *m);

/* cap must be >= 1. At 65535 + 2 = 65537 bytes upwards, ITCH_REFILL_TOO_BIG cannot occur. 
 * path "-" reads from standard input. Returns 0 on success, -1 on failure with errno set. */
int itch_reader_open(struct itch_reader *r, const char *path, size_t cap);

/* Move the left end of tail to buf[0], advances base by consumed, reads more to refill 
 * Precondition: consumed MUST be <= len. Message pointers into buf expire here. */
enum itch_refill_status itch_reader_refill(struct itch_reader *r, size_t consumed);

void itch_reader_close(struct itch_reader *r);
#endif /* ITCH_SOURCE_H */
