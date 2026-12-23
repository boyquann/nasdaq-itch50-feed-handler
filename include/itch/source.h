#ifndef ITCH_SOURCE_H
#define ITCH_SOURCE_H

#include <stddef.h>
#include <stdint.h>

struct itch_map {
	const uint8_t *data; /* the file's first byte (NULL for an empty file) */
	size_t size; /* the file's size in bytes */
};

/* Map the file at `path`. Returns 0 on success, -1 on failure with errno set.
   An empty file succeeds with data == NULL and size == 0. */
int itch_map_open(struct itch_map *m, const char *path);

/* releases the mapping */
void itch_map_close(struct itch_map *m);

#endif /* ITCH_SOURCE_H */
