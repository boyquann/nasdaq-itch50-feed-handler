#include "itch/source.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>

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
