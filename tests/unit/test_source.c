#include "itch/source.h"
#include "itch/framer.h"
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <inttypes.h>

#define FIXTURE_BYTES 5996291u /* size of tests/fixture/psx200k.bin */
#define FIXTURE_MESSAGES 200000u /* number of messages cut into it */

static int failures = 0;

static void check_true(const char *name, bool cond)
{
	printf("%s %s\n", cond ? "PASS" : "FAIL", name);

	if (!cond) {
		failures++;
	}
}

static void check_num(const char *name, uint64_t got, uint64_t want)
{
	if (got == want) {
		printf("PASS -%30s, got %" PRIu64 "\n", name, got);
	} else {
		printf("FAIL -%30s got %" PRIu64 ", want %" PRIu64 "\n", name, got, want);
		failures++;
	}
}

int main(int argc, char *argv[])
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s <fixture file>\n", argv[0]);
		return 2;
	}

	struct itch_map m;
	struct itch_framer f;
	const uint8_t *msg = NULL;
	uint16_t mlen = 0;
	enum itch_frame_status s;
	int status, err;

	/* A file that doesn't exist */
	status = itch_map_open(&m, "/nonexistent/itch_no_such_file");
	err = errno;
	check_true("missing: returns -1", status == -1);
	check_true("missing: errno ENOENT", err == ENOENT);
	check_true("missing: map left empty", m.data == NULL && m.size == 0);

	/* A directory, not a regular file */
	status = itch_map_open(&m, "/tmp");
	err = errno;
	check_true("directory: returns -1", status == -1);
	check_true("directory: errno EINVAL", err == EINVAL);

	/* An empty file */
	char tmp[] = "/tmp/itch_empty_XXXXXX";
	int fd = mkstemp(tmp);
	if (fd < 0) {
		perror("mkstemp");
		return 2;
	}

	close(fd);
	status = itch_map_open(&m, tmp);
	check_true("empty: returns 0", status == 0);
	check_num("empty: size", m.size, 0); 

	itch_framer_init(&f, m.data, m.size, 0);
	check_true("empty: framer reports END", itch_frame_next(&f, &msg, &mlen) == ITCH_FRAME_END);
	itch_map_close(&m);
	unlink(tmp);

	/* Using the fixture, end to end, from source to framer */
	status = itch_map_open(&m, argv[1]);

	if (status != 0) {
		perror(argv[0]);
		return 1;
	}

	check_num("fixture: size", m.size, FIXTURE_BYTES);
	check_true("fixture: starts 00 0c 'S'", m.size >= 3 && m.data[0] == 0x00 && m.data[1] == 0x0c && m.data[2] == 'S');

	uint64_t msgs = 0, unknown = 0, bad = 0;
	itch_framer_init(&f, m.data, m.size, 0);

	for (;;) {
		s = itch_frame_next(&f, &msg, &mlen);
		if (s == ITCH_FRAME_MSG) {
			msgs++;
		} else if (s == ITCH_FRAME_UNKNOWN_TYPE) {
			unknown++;
		} else if (s == ITCH_FRAME_BAD_LEN) {
			bad++;
		} else {
			break; /* PARTIAL, ZERO_LEN, END */
		}
	}
	
	check_true("fixture: ended with END", s == ITCH_FRAME_END);
	check_num("fixture: messages", msgs, FIXTURE_MESSAGES);
	check_num("fixture: unknown", unknown, 0);
	check_num("fixture: bad", bad, 0);
	check_num("fixture: framer used it all", f.pos, m.size);

	/* Closing twice is harmless */
	itch_map_close(&m);
	itch_map_close(&m);
	check_true("close twice: map empty", m.data == NULL && m.size == 0);

	return failures ? 1 : 0;
}














