#include "itch/framer.h"

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

static int failures = 0;

static const char *status_name(enum itch_frame_status s)
{
	switch(s) {
		case ITCH_FRAME_MSG:
			return "MSG";
		case ITCH_FRAME_UNKNOWN_TYPE:
			return "UNKNOWN_TYPE";
		case ITCH_FRAME_BAD_LEN:
			return "BAD_LEN";
		case ITCH_FRAME_END:
			return "END";
		case ITCH_FRAME_PARTIAL:
			return "PARTIAL";
		case ITCH_FRAME_ZERO_LEN:
			return "ZERO_LEN";
	}

	return "?";
}

static void check_status(const char *name, enum itch_frame_status got, enum itch_frame_status want)
{
	if (got == want) {
		printf("PASS %-20s got %s\n", name, status_name(got));
	} else {
		printf("FAIL -%20s got %s, want %s\n", name, status_name(got), status_name(want));
		failures++;
	}
}

static void check_num(const char *name, uint64_t got, uint64_t want)
{
	if (got == want) {
		printf("PASS -%20s got %" PRIu64 "\n", name, got);
	} else {
		printf("FAIL -%20s got %" PRIu64 ", want %" PRIu64 "\n", name, got, want);
		failures++;
	}
}

static void check_true(const char *name, bool cond)
{
	if (cond) {
		printf("PASS -%20s\n", name);
	} else {
		printf("FAIL -%20s\n", name);
		failures++;
	}
}

/* Write one framed message at dst: a 2-byte big-endian length, then `len`
   bytes whose first byte is `type` and the rest zero. Returns 2 + len. */
static size_t put_msg(uint8_t *dst, uint8_t type, uint16_t len)
{
	dst[0] = (uint8_t)(len >> 8);
	dst[1] = (uint8_t)(len & 0xFF);

	memset(dst + 2, 0, (size_t)len);

	if (len > 0) {
		dst[2] = type;
	}

	return 2 + (size_t)len;
}

int main(void)
{
    uint8_t buf[256] = {0};
    struct itch_framer f;
    const uint8_t *msg = NULL;
    uint16_t mlen = 0;
    size_t n;

    /* 1. Empty block: END immediately */
    itch_framer_init(&f, buf, 0, 0);
    check_status("empty block", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_END);

    /* 2. One valid S message: MSG, then END */
    n = put_msg(buf, 'S', 12);
    itch_framer_init(&f, buf, n, 0);
    check_status("one S: first call", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_MSG);
    check_true("one S: msg points at type", msg == buf + 2);
    check_num("one S: msg_len", mlen, 12);
    check_num("one S: pos moved", f.pos, 14);
    check_status("one S: second call", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_END);

    /* 3. Two messages back to back: MSG, MSG, END */
    n  = put_msg(buf, 'S', 12);
    n += put_msg(buf + n, 'D', 19);
    itch_framer_init(&f, buf, n, 0);
    check_status("two msgs: S", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_MSG);
    check_status("two msgs: D", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_MSG);
    check_true("two msgs: D's type byte", msg[0] == 'D');
    check_num("two msgs: pos at end", f.pos, 14 + 21);
    check_status("two msgs: then END", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_END);

    /* 4. Only 1 byte: PARTIAL, and pos must NOT move */
    buf[0] = 0x00;
    itch_framer_init(&f, buf, 1, 0);
    check_status("1 byte", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_PARTIAL);
    check_num("1 byte: pos unchanged", f.pos, 0);

    /* 5. Prefix says 12, only 5 bytes follow: PARTIAL, pos unchanged */
    put_msg(buf, 'S', 12);
    itch_framer_init(&f, buf, 2 + 5, 0);
    check_status("short body", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_PARTIAL);
    check_num("short body: pos unchanged", f.pos, 0);

    /* 6. Zero length: ZERO_LEN, pos unchanged */
    buf[0] = 0x00; buf[1] = 0x00;
    itch_framer_init(&f, buf, 2, 0);
    check_status("zero length", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_ZERO_LEN);
    check_num("zero length: pos unchanged", f.pos, 0);

    /* 7. Unknown type: reported, but SKIPPED (pos moves past it) */
    n = put_msg(buf, 'Z', 5);
    itch_framer_init(&f, buf, n, 0);
    check_status("unknown type", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_UNKNOWN_TYPE);
    check_num("unknown type: skipped", f.pos, 7);
    check_status("unknown type: then END", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_END);

    /* 8. Known type, wrong length: BAD_LEN, also skipped */
    n = put_msg(buf, 'A', 12); /* an Add Order must be 36 bytes */
    itch_framer_init(&f, buf, n, 0);
    check_status("A with length 12", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_BAD_LEN);
    check_num("A with length 12: skipped", f.pos, 14);

    /* 9. Framing continues after a bad message, and reaches an ODD address */
    n  = put_msg(buf, 'Z', 5); /* 7 bytes: the next prefix starts at offset 7 */
    n += put_msg(buf + n, 'S', 12);
    itch_framer_init(&f, buf, n, 0);
    check_status("recover: unknown first", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_UNKNOWN_TYPE);
    check_status("recover: S at offset 7", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_MSG);
    check_true("recover: S type byte", msg[0] == 'S');

    /* 10. base + pos gives the true file offset of a partial message */
    n = put_msg(buf, 'S', 12);
    put_msg(buf + n, 'D', 19);
    itch_framer_init(&f, buf, n + 5, 1000); /* pretend buf[0] sits at file offset 1000 */
    check_status("base: S", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_MSG);
    check_status("base: D partial", itch_frame_next(&f, &msg, &mlen), ITCH_FRAME_PARTIAL);
    check_num("base: file offset", f.base + f.pos, 1014);

    return failures ? 1 : 0;
}
