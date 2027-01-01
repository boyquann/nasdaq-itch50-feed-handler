#include "itch/source.h"
#include "itch/decode.h"
#include "itch/framer.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <inttypes.h>

struct dump {
	FILE *out;
	uint64_t offset; /* file offset at message's length prefix */
};

static void put_alpha(FILE *out, const char *name, const uint8_t *p, size_t n)
{
	fprintf(out, " %s=\"", name);
	fwrite(p, 1, n, out);
	fputc('"', out);
}

/* on_any: starts every line */
static void dump_header(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, "%" PRIu64 " %c" " locate=%" PRIu16 " track=%" PRIu16 " ts=%" PRIu64, d->offset, itch_hdr_type(msg), itch_hdr_locate(msg), itch_hdr_tracking(msg), itch_hdr_timestamp(msg));
}

/* 'S' */
static void dump_system(void *ctx, const uint8_t *msg) 
{
	struct dump *d = ctx;

	fprintf(d->out, " event=%c", itch_sys_event(msg));
}

/* 'R' */
static void dump_directory(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	put_alpha(d->out, "stock", itch_dir_stock(msg), 8);
}

/* 'A' and 'F'  */
static void dump_add(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " ref=%" PRIu64 " side=%c shares=%" PRIu32, itch_add_ref(msg), itch_add_side(msg), itch_add_shares(msg));
	put_alpha(d->out, "stock", itch_add_stock(msg), 8);
	fprintf(d->out, " price=%" PRIu32, itch_add_price(msg));

	if (itch_hdr_type(msg) == 'F') {
		put_alpha(d->out, "mpid", itch_addf_mpid(msg), 4);
	}
}

/* 'E' */
static void dump_exec(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " ref=%" PRIu64 " shares=%" PRIu32 " match=%" PRIu64, itch_exec_ref(msg), itch_exec_shares(msg), itch_exec_match(msg));
}

/* 'C' */
static void dump_execp(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " ref=%" PRIu64 " shares=%" PRIu32 " match=%" PRIu64 " printable=%c price=%" PRIu32, itch_execp_ref(msg), itch_execp_shares(msg), itch_execp_match(msg), itch_execp_printable(msg), itch_execp_price(msg));
}

/* 'X' */
static void dump_cancel(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " ref=%" PRIu64 " shares=%" PRIu32, itch_cancel_ref(msg), itch_cancel_shares(msg));
}

/* 'D' */
static void dump_delete(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " ref=%" PRIu64, itch_delete_ref(msg));
}

/* 'U' */
static void dump_replace(void *ctx, const uint8_t *msg)
{
	struct dump *d = ctx;

	fprintf(d->out, " old_ref=%" PRIu64 " new_ref=%" PRIu64 " shares=%" PRIu32 " price=%" PRIu32, itch_replace_old_ref(msg), itch_replace_new_ref(msg), itch_replace_shares(msg), itch_replace_price(msg));

}

int main(int argc, char *argv[])
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s <file>\n", argv[0]);
		return 1;
	}

	/* SOURCE */
	struct itch_map m;
	if (itch_map_open(&m, argv[1]) != 0) {
		perror("path");
		return 1;
	}

	/* HANDLER POLICY */
	struct dump d = {
		.out = stdout,
		.offset = 0,
	};

	struct itch_handlers h = {
		.ctx = &d,
		.on_any = dump_header,
		.on_system = dump_system,
		.on_directory = dump_directory,
		.on_add = dump_add,
		.on_exec = dump_exec,
		.on_exec_price = dump_execp,
		.on_cancel = dump_cancel,
		.on_delete = dump_delete,
		.on_replace = dump_replace,
	};

	/* FRAMER */
	struct itch_framer f;
	itch_framer_init(&f, m.data, m.size, 0);
	bool done = false;
	int rec_code = 0;

	while (!done) {
		const uint8_t *msg = NULL;
		uint16_t mlen = 0;
		uint64_t at = f.pos + f.base;
		switch(itch_frame_next(&f, &msg, &mlen)) {
				case ITCH_FRAME_MSG:
					d.offset = at;
					itch_dispatch(&h, msg);
					fputc('\n', d.out);
					break;
				case ITCH_FRAME_UNKNOWN_TYPE: case ITCH_FRAME_BAD_LEN:
					break;
				case ITCH_FRAME_END:
					done = true;
					break;
				case ITCH_FRAME_PARTIAL:
					fprintf(stderr, "error: truncated message at offset %" PRIu64 "\n", at);
					rec_code = 1;
					done = true;
					break;
				case ITCH_FRAME_ZERO_LEN:
					fprintf(stderr, "error: zero-length message at offset %" PRIu64 "\n", at);
					rec_code = 1;
					done = true;
					break;
		}
	}

	if (fflush(stdout) != 0 || ferror(stdout)) {
		perror("stdout");
		rec_code = 1;
	}

	return rec_code;
}
