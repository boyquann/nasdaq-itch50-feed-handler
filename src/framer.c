#include "itch/framer.h"
#include "itch/byteorder.h"
#include "itch/msg.h"

#define LEN_PREFIX 2

void itch_framer_init(struct itch_framer *f, const uint8_t *buf, size_t len, uint64_t base)
{
	f->buf = buf;
	f->len = len;
	f->pos = 0;
	f->base = base;
}

enum itch_frame_status itch_frame_next(struct itch_framer *f, const uint8_t **msg, uint16_t *msg_len)
{
	size_t remaining = f->len - f->pos;

	if (remaining == 0) {
		return ITCH_FRAME_END;
	}

	if (remaining < LEN_PREFIX) {
		return ITCH_FRAME_PARTIAL;
	}

	const uint8_t *p = f->buf + f->pos;
	uint16_t len = load_be16(p);

	if (len == 0) {
		return ITCH_FRAME_ZERO_LEN;
	}

	if ((size_t)len > remaining - LEN_PREFIX) {
		return ITCH_FRAME_PARTIAL;
	}

	*msg = p + LEN_PREFIX;
	*msg_len = len;
	f->pos  += LEN_PREFIX + (size_t)len;

	uint8_t expected = itch_msg_len[(*msg)[0]];
	if (expected == 0) {
		return ITCH_FRAME_UNKNOWN_TYPE;
	}

	if (len != expected) {
		return ITCH_FRAME_BAD_LEN;
	}

	return ITCH_FRAME_MSG;
}
