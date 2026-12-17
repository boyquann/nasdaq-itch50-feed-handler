#include "itch/decode.h"
#include <stddef.h>

/* Call fn if the program filled that slot, otherwise skip it if the slot is empty. */
static void call(itch_msg_fn fn, void *ctx, const uint8_t *msg)
{
	if (fn != NULL) {
		fn(ctx, msg);
	}
}

void itch_dispatch(const struct itch_handlers *h, const uint8_t *msg)
{
	call(h->on_any, h->ctx, msg);

	switch(itch_hdr_type(msg)) {
		case 'S':
			call(h->on_system, h->ctx, msg);
			break;
		case 'R':
			call(h->on_directory, h->ctx, msg);
			break;

		case 'A': case 'F':
			call(h->on_add, h->ctx, msg);
			break;
		case 'E':
			call(h->on_exec, h->ctx, msg);
			break;
		case 'C':
			call(h->on_exec_price, h->ctx, msg);
			break;
		case 'X':
			call(h->on_cancel, h->ctx, msg);
			break;
		case 'D':
			call(h->on_delete, h->ctx, msg);
			break;
		case 'U':
			call(h->on_replace, h->ctx, msg);
			break;
		default:
			call(h->on_other, h->ctx, msg);
			break;
	}
}
