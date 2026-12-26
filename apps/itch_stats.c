#include "itch/source.h"
#include "itch/decode.h"
#include "itch/framer.h"
#include "itch/msg.h"

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdbool.h>
#include <time.h>
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>

#define ITCH_LOCATES 65536u
#define TICKER_LEN 8u
#define SECONDS_PER_DAY 86400u
#define NS_PER_SECOND 10000000000u

struct stats {
	uint64_t by_type[256]; /* count of message per type byte */
	uint64_t unknown; /* framer reported ITCH_FRAME_UNKNOWN_TYPE */
	uint64_t bad_len; /* framer reported ITCH_FRAME_BAD_LEN */

	uint64_t stage_ts[256]; /* first timestamp per 'S' message event code */
	uint64_t stage_count[256]; /* count of S message per event code */

	uint64_t by_locate[ITCH_LOCATES]; /* count of messages per stock */
	uint8_t name[ITCH_LOCATES][TICKER_LEN]; /* ticker per locate, from R messages */

	uint64_t by_second[SECONDS_PER_DAY]; /* messages per second since midnight */
	uint64_t ts_out_of_range; /* messages with timestamps at or past 24:00:00 */
};

/* on_any: execute for every framed message */
static void note_any(void *ctx, const uint8_t *msg)
{
	struct stats *st = ctx;

	uint64_t sec = itch_hdr_timestamp(msg) / NS_PER_SECOND;
	st->by_type[itch_hdr_type(msg)]++;
	st->by_locate[itch_hdr_locate(msg)]++;

	if (sec < SECONDS_PER_DAY) { /* within the day */
		st->by_second[sec]++;
	} else {
		st->ts_out_of_range++;
	}
}

/* on_system: execute on 'S' messages. Keep the first timestamp of each event code */
static void note_stage(void *ctx, const uint8_t *msg)
{
	struct stats *st = ctx;
	uint8_t code = itch_sys_event(msg);

	if (st->stage_count[code] == 0) {
		st->stage_ts[code] = itch_hdr_timestamp(msg);
	}
	st->stage_count[code]++;
}

/* on_directory: 'R' messages. Copy the ticker.*/
static void note_ticker(void *ctx, const uint8_t *msg)
{
	struct stats *st = ctx;

	memcpy(st->name[itch_hdr_locate(msg)], itch_dir_stock(msg), TICKER_LEN);
}

static double elapsed_sec(struct timespec *a, struct timespec *b) 
{
	return (double)(b->tv_sec - a->tv_sec) + ((double)(b->tv_nsec - a->tv_nsec) / NS_PER_SECOND);
}

static uint64_t total_msgs(const struct stats *st)
{
	uint64_t count = 0;

	for (size_t i = 0; i < 256; i++) {
		count += st->by_type[i];
	}

	return count;
}

int main(int argc, char *argv[])
{
	if (argc < 2 || argc > 3) {
		fprintf(stderr, "usage %s <file> [csv_out]\n", argv[0]);
		return 1;
	}

	/* SOURCE */
	struct itch_map m;
	if (itch_map_open(&m, argv[1]) != 0) {
		perror(argv[1]);
		return 1;
	}

	/* LEDGER & POLICY */
	struct stats *st = calloc(1, sizeof(*st));

	if (st == NULL) {
		perror("calloc");
		itch_map_close(&m);
		return 1;
	}

	struct itch_handlers h = {
		.ctx = st,
		.on_any = note_any,
		.on_system = note_stage,
		.on_directory = note_ticker,
	};

	/* FRAMER */
	struct itch_framer f;
	itch_framer_init(&f, m.data, m.size, 0);

	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);

	int rec_code = 0;
	bool done = false;

	while (!done) {
		const uint8_t *msg = NULL;
		uint16_t mlen = 0;
		uint64_t at = f.base + f.pos; /* where this message's prefix starts */

		switch(itch_frame_next(&f, &msg, &mlen)) {
			case ITCH_FRAME_MSG:
				itch_dispatch(&h, msg);
				break;
			case ITCH_FRAME_UNKNOWN_TYPE:
				st->unknown++;
				break;
			case ITCH_FRAME_BAD_LEN:
				st->bad_len++;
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

	clock_gettime(CLOCK_MONOTONIC, &t1);

	/* REPORT */
	if (rec_code == 0) {
		double secs = elapsed_sec(&t0, &t1);
		uint64_t count = total_msgs(st);

		fprintf(stderr, "%" PRIu64 " messages, %zu bytes in %.3f s", count, f.pos, secs);
		if (secs > 0) {
			fprintf(stderr, ": %.0f msg/s, %.1f MB/s",
                    		(double)count / secs, (double)f.pos / 1000000u / secs);
		}
		fputc('\n', stderr);
	}

	free(st);
	itch_map_close(&m);
	return rec_code;
}
