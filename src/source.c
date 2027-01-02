#include "itch/source.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

static int fail_close(int fd) 
{
	int saved = errno;
	close(fd);
	errno = saved;
	return -1;
}

int itch_map_open(struct itch_map *m, const char *path)
{
	m->data = NULL;
	m->size = 0;

	int fd = open(path, O_RDONLY);

	if (fd < 0) {
		return -1; /* errno set by open */
	}

	struct stat st;
	if (fstat(fd, &st) != 0) {
		return fail_close(fd); /* errno set by fstat */
	}

	/* cannot be mapped if it's not a regular file. */
	if (!S_ISREG(st.st_mode)) {
		errno = EINVAL;
		return fail_close(fd);
	}

	if (st.st_size == 0) {
		close(fd);
		return 0; /* empty file */
	}

	size_t size  = (size_t)st.st_size;
	void *p = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
	if (p == MAP_FAILED) {
		return fail_close(fd); /* errno set by mmap */
	}

	close(fd); /* the mapping survives even when the descriptor is closed */
	(void)madvise(p, size, MADV_SEQUENTIAL); /* read ahead hint to kernel */

	m->data = p;
	m->size = size;
	return 0;
}

void itch_map_close(struct itch_map *m)
{
	if(m->size > 0) {
		munmap((void *)m->data, m->size);
	}

	m->data = NULL;
	m->size = 0;
}

int itch_reader_open(struct itch_reader *r, const char *path, size_t cap)
{
	*r = (struct itch_reader){ .fd = -1 };

	int fd;
	if (cap == 0) {
		errno = EINVAL;
		return -1;
	}

	if (strcmp(path, "-") == 0) {
		fd = STDIN_FILENO;
	} else if ((fd = open(path, O_RDONLY)) < 0) {
		return -1;
	}

	uint8_t *buf = malloc(cap);
	if (buf == NULL) {
		if (fd != STDIN_FILENO) {
			return fail_close(fd); /* returns malloc's ENOMEM */
		}

		return -1;
	}

	(void)posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);

	r->fd = fd;
	r->buf = buf;
	r->cap = cap;
	return 0;
}

enum itch_refill_status itch_reader_refill(struct itch_reader *r, size_t consumed)
{
	size_t tail = r->len - consumed;

	if (consumed > 0) {
		memmove(r->buf, r->buf + consumed, tail);
		r->base += consumed;
		r->len = tail;
	}

	if (r->eof) {
		return ITCH_REFILL_EOF;
	}

	if (r->len == r->cap) {
		return ITCH_REFILL_TOO_BIG;
	}

	for (;;) {
		ssize_t bytes_read = read(r->fd, r->buf + r->len, r->cap - r->len);

		if (bytes_read > 0) {
			r->len += (size_t)bytes_read;
			return ITCH_REFILL_OK;
		}
	       
		if (bytes_read == 0) {
			return ITCH_REFILL_EOF;
		}
		
		if (errno != EINTR) { /* on a signal interrupt, we would want to retry, otherwise it is one read() per refill */
			return ITCH_REFILL_ERROR;
		}
	}
}

void itch_reader_close(struct itch_reader *r)
{
	if (r->fd >= 0 && r->fd != STDIN_FILENO) {
		close(r->fd);
	}
	
	free(r->buf); /* free(NULL) is safe */

	*r = (struct itch_reader){ .fd = -1 };
}
