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
#define NS_PER_SECOND 1000000000u
#define TOP_STOCKS_NUM 20u

struct rank {
	uint32_t locate;
	uint64_t count;
};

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

	bool have_ts; /* the very first dispatched message's timestamp has been "seen" */
	uint64_t first_ts; /* first timestamp of the first dispatched message */
	uint64_t last_ts;  /* timestamp of the most recent one */
	uint64_t ts_backwards; /* messages earlier than the one before */
};

/* on_any: execute for every framed message */
static void note_any(void *ctx, const uint8_t *msg)
{
	struct stats *st = ctx;
	uint64_t ts = itch_hdr_timestamp(msg);

	uint64_t sec = ts / NS_PER_SECOND;
	st->by_type[itch_hdr_type(msg)]++;
	st->by_locate[itch_hdr_locate(msg)]++;

	if (!st->have_ts) {
		st->first_ts = ts;
		st->have_ts = true;
	} else if (ts < st->last_ts) {
		st->ts_backwards++;
	}

	st->last_ts = ts;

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

static const char spec_stages[] = "OSQMEC"; /* System Event codes, in day order */

/* ns since midnight converted to hh:mm:ss.nnnnnnnnn */
static void print_time(FILE *out, uint64_t ns)
{
	uint64_t sec = ns / NS_PER_SECOND;

	fprintf(out, "%02" PRIu64 ":%02" PRIu64 ":%02" PRIu64 ".%09" PRIu64,
            sec / 3600, sec / 60 % 60, sec % 60, ns % NS_PER_SECOND);

}

static void print_stage(FILE *out, const struct stats *st, uint8_t code)
{
	uint64_t n = st->stage_count[code];

	if (n == 0) {
		fprintf(out, "stage %c missing\n", code);
		return;
	}

	fprintf(out, "stage %c ", code);
    	print_time(out, st->stage_ts[code]);
    	fprintf(out, " count %" PRIu64 "%s\n", n, n == 1 ? "" : " (expected 1)");
}

/* Busiest stocks first (biggest to smallest). Equal message counts keep the lower locate first.
   Locate 0 is skipped as it carries system-wide messages. Returns how many were filled. */
static size_t top_stocks(const struct stats *st, struct rank out[TOP_STOCKS_NUM])
{
        size_t stock_count = 0;

        for (uint32_t loc = 1; loc < ITCH_LOCATES; loc++) {
                uint64_t count = st->by_locate[loc];

                if (count == 0) {
                        continue;
                }

                if ( stock_count == TOP_STOCKS_NUM && count <= out[TOP_STOCKS_NUM - 1].count) {
                        continue;
                }

                size_t idx = (stock_count < TOP_STOCKS_NUM) ? stock_count++ : TOP_STOCKS_NUM - 1;
                while (idx > 0  && out[idx - 1].count < count) {
                        out[idx] = out[idx - 1];
                        idx--;
                }

                out[idx].locate = loc;
                out[idx].count = count;
        }

        return stock_count;
}

/* Length of the ticker without its trailing space padding. */
static int ticker_len(const uint8_t *name)
{
        int len = (int)TICKER_LEN;

        while (len > 0 && name[len - 1] == ' ') {
                len--;
        }

        return len;
}


static void print_top(FILE *out, const struct stats *st)
{
        struct rank top[TOP_STOCKS_NUM];
        size_t stock_count = top_stocks(st, top);

        fprintf(out, "\n# top %u stocks by messages\n", TOP_STOCKS_NUM);
        fprintf(out, "system_wide %" PRIu64 "\n", st->by_locate[0]);

        for (size_t i = 0; i < stock_count; i++) {
                const uint8_t *nm = st->name[top[i].locate];

                fprintf(out, "%2zu ", i + 1);

                if (nm[0] == 0) { /* a stock name that starts with a zero byte doesn't exist so the 0 must have been from calloc() */
                        fprintf(out, "%-8s", "-");
                } else {
                        fprintf(out, "%-8.*s", ticker_len(nm), (const char *)nm);
                        fprintf(out, " %" PRIu64 " locate %" PRIu32 "\n", top[i].count, top[i].locate);
                }
        }
}

static void print_report(FILE *out, const struct stats *st)
{
	fputs("# messages by type\n", out);
	for (size_t i = 0; i < 256; i++) {
		if(st->by_type[i] != 0) {
			fprintf(out, "type %c %" PRIu64 "\n", (int)i, st->by_type[i]);
		}
	}
	fprintf(out, "total %" PRIu64 "\n", total_msgs(st));
	fprintf(out, "unknown %" PRIu64 "\n", st->unknown);
	fprintf(out, "bad_len %" PRIu64 "\n", st->bad_len);
	fprintf(out, "ts_out_of_range %" PRIu64 "\n", st->ts_out_of_range);

	if (st->have_ts) {
		fputs("first ts: ", out);
		print_time(out, st->first_ts);
		fputs("\nlast_ts: ", out);
		print_time(out, st->last_ts);
		fputc('\n', out);
	} else {
		fputs("first_ts none\nlast_ts none\n", out);
	}

	fprintf(out, "ts_backwards %" PRIu64 "\n", st->ts_backwards);

	fputs("\n# system events\n", out);
	for (size_t i = 0; i < sizeof(spec_stages) - 1; i++) {
		print_stage(out, st, (uint8_t)spec_stages[i]);
	}

	for (size_t code = 0; code < 256; code++) {
		if (st->stage_count[code] != 0 && memchr(spec_stages, (int)code, sizeof(spec_stages) - 1) == NULL) {
			fprintf(out, "stage unexpected 0x%02zx count %" PRIu64 "\n", code, st->stage_count[code]);
		}
	}

	print_top(out, st);
}

static int write_csv(const char *path, const struct stats *st)
{
	FILE *fp = fopen(path, "w");

	if (fp == NULL) {
		perror("fopen");
		return -1;
	}

	fputs("second,time,messages\n", fp);
	for (uint32_t s = 0; s < SECONDS_PER_DAY; s++) {
		if (st->by_second[s] != 0) {
			fprintf(fp, "%" PRIu32 ", %02" PRIu32 ":%02" PRIu32 ":%02" PRIu32 ", %" PRIu64 "\n", s, s / 3600, s / 60 % 60, s % 60, st->by_second[s]);
		}
	}

	bool bad = ferror(fp);

	if ((fclose(fp) != 0) || bad) {
		perror("path");
		return -1;
	}

	return 0;
}

/* Every message is counted three times. The three totals must agree. */
static int check_ledger(const struct stats *st)
{
	uint64_t total = total_msgs(st);
	uint64_t by_loc = 0;
	uint64_t by_sec = st->ts_out_of_range;

	for (size_t i = 0; i < SECONDS_PER_DAY; i++) {
		by_sec += st->by_second[i];
	}

	for (size_t j = 0; j < ITCH_LOCATES; j++) {
		by_loc += st->by_locate[j];
	}

	if (by_loc == total && by_sec == total) {
		return 0;
	}

	fprintf(stderr, "internal error: ledger totals disagree: by_type %" PRIu64
            ", by_locate %" PRIu64 ", by_second %" PRIu64 "\n", total, by_loc, by_sec);

	return -1;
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

		if (check_ledger(st) != 0) {
			rec_code = 1;
		} else {
			print_report(stdout, st);

			if (argc == 3 && (write_csv(argv[2], st) != 0)) {
				rec_code = 1;
			}
			
			if (fflush(stdout) != 0 || ferror(stdout)) {
				perror("stdout");
				rec_code = 1;
			}
		}
	}

	free(st);
	itch_map_close(&m);
	return rec_code;
}
