#include "itch/decode.h"
#include "itch/framer.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>

static int failures = 0;

static void check_num(const char *name, uint64_t got, uint64_t want) 
{
	if (got == want) {
		printf("PASS -%20s, got %" PRIu64 "\n", name, got);
	} else {
		printf("FAIL -%20s, got %" PRIu64 ", want %" PRIu64 "\n", name, got, want);
		failures++;
	}
}

static size_t put_msg(uint8_t *dst, uint8_t type, uint8_t len)
{
        dst[0] = (uint8_t)(len >> 8);
        dst[1] = (uint8_t)(len & 0xFF);

        memset(dst + 2, 0, (size_t)len);

        if (len != 0) {
                dst[2] = type;
        }

        return 2 + (size_t)len;
}

/* The program's data and handlers */
struct counts { int any, system, add, del, other; };

static void count_any(void *ctx, const uint8_t *msg)
{ 
	struct counts *p = ctx; 
	p->any++;
    	(void)msg; 
}

static void count_system(void *ctx, const uint8_t *msg)
{ 
	struct counts *p = ctx; 
	p->system++;
       	(void)msg; 
}

static void count_add(void *ctx, const uint8_t *msg)
{ 
	struct counts *p = ctx; 
	p->add++;
    	(void)msg; 
}

static void count_del(void *ctx, const uint8_t *msg)
{ 
	struct counts *p = ctx;
       	p->del++;
    	(void)msg; 
}

static void count_other(void *ctx, const uint8_t *msg)
{ 
	struct counts *p = ctx;
       	p->other++;
      	(void)msg; 
}

int main(void)
{
	/* SOURCE: a block of bytes built by hand */
    	uint8_t buf[256] = {0};
    	size_t lenValid = 0;
    	lenValid += put_msg(buf + lenValid, 'S', 12);
   	lenValid += put_msg(buf + lenValid, 'A', 36);
    	lenValid += put_msg(buf + lenValid, 'F', 40);
   	lenValid += put_msg(buf + lenValid, 'E', 31); /* on_exec is left empty: only on_any sees it */
       	lenValid += put_msg(buf + lenValid, 'D', 19);
   	lenValid += put_msg(buf + lenValid, 'H', 25); /* A known type but no dedicated slot: on_other */
    	lenValid += put_msg(buf + lenValid, 'Z', 5);  /* unknown type: stopped by the framer, never dispatched */

	/* The program's data and routing table */
	struct counts c = {0};
	struct itch_handlers h = {
		.ctx = &c, .on_any = count_any, .on_system = count_system, .on_add = count_add, .on_delete = count_del, .on_other = count_other,
	};

	/* FRAMER */
	struct itch_framer f;
	itch_framer_init(&f, buf, lenValid, 0);
	enum itch_frame_status s;
	const uint8_t *msg = NULL;
	uint16_t mlen;
	int unknown = 0;

	/* Loops from  framer to decoder to this program's handlers */
	while ((s = itch_frame_next(&f, &msg, &mlen)) != ITCH_FRAME_END) {
		if (s == ITCH_FRAME_MSG) {
			itch_dispatch(&h, msg);
		} else if (s == ITCH_FRAME_UNKNOWN_TYPE) {
			unknown++;
		} else {
			break;
		}
	}

	/* REPORT: check every tally */
    	check_num("on_any calls", (uint64_t)c.any, 6);
    	check_num("system", (uint64_t)c.system, 1);
    	check_num("add (A and F)", (uint64_t)c.add, 2);
    	check_num("delete", (uint64_t)c.del, 1);
    	check_num("other (H)", (uint64_t)c.other, 1);
    	check_num("unknown type", (uint64_t)unknown, 1);

	return failures? 1 : 0;
}











