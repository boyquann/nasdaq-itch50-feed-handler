#include "itch/decode.h"
#include "itch/msg.h"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

static int failures = 0;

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

int main(void)
{
	/* A: Add Event */
	const uint8_t add[36] = {
		'A',                                        /* 0 type */
        	0x00, 0x0D,                                 /* 1-2 locate = 13 */
        	0x00, 0x00,                                 /* 3-4 tracking = 0 */
        	0x0a, 0x11, 0xea, 0x0e, 0x8c, 0x43,         /* 5-10 timestamp */
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xE9, /* 11-18 order ref = 1001 */
        	'B',                                        /* 19 side */
        	0x00, 0x00, 0x00, 0x64, /* 20-23  shares = 100 */
        	'A', 'A', 'P', 'L', ' ', ' ', ' ', ' ',  /* 24-31  stock "AAPL    " */
        	0x00, 0x16, 0xE3, 0x60, /* 32-35  price = 1500000 ($150.00) */
    	};
   
    	check_num("type", itch_hdr_type(add), 'A');
    	check_num("locate", itch_hdr_locate(add), 13);
    	check_num("tracking", itch_hdr_tracking(add), 0);
    	check_num("timestamp", itch_hdr_timestamp(add), 11072057543747);
    	check_num("ref", itch_add_ref(add), 1001);
    	check_num("side", itch_add_side(add),'B');
    	check_num("shares", itch_add_shares(add), 100);
    	check_true("stock", memcmp(itch_add_stock(add), "AAPL    ", 8) == 0);
    	check_num("price", itch_add_price(add), 1500000);

    	/* E: 40 shares of order 1001 executed, match number 7777 */
    	const uint8_t exec[31] = {
        	'E', 0x00, 0x0D, 0x00, 0x00, 0, 0, 0, 0, 0, 0,
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xE9, /* 11-18 ref = 1001   */
        	0x00, 0x00, 0x00, 0x28, /* 19-22 shares = 40  */
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x61, /* 23-30 match = 7777 */
    	};
    	check_num("E ref",    itch_exec_ref(exec),    1001);
    	check_num("E shares", itch_exec_shares(exec), 40);
    	check_num("E match",  itch_exec_match(exec),  7777);

    	/* C: order 2001, 100 shares at $150.00, match 8888, not printable */
    	const uint8_t execp[36] = {
        	'C', 0x00, 0x0D, 0x00, 0x00, 0, 0, 0, 0, 0, 0,
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xD1, /* 11-18 ref = 2001 */
        	0x00, 0x00, 0x00, 0x64, /* 19-22 shares = 100 */
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x22, 0xB8, /* 23-30 match = 8888 */
        	'N', /* 31    printable       */
        	0x00, 0x16, 0xE3, 0x60, /* 32-35 price = 1500000 */
    	};
    	check_num("C ref", itch_execp_ref(execp), 2001);
    	check_num("C shares", itch_execp_shares(execp), 100);
    	check_num("C match", itch_execp_match(execp), 8888);
    	check_num("C printable", itch_execp_printable(execp), 'N');
    	check_num("C price", itch_execp_price(execp), 1500000);

    	/* X: 200 shares of order 1015 cancelled */
    	const uint8_t cancel[23] = {
        	'X', 0x00, 0x0D, 0x00, 0x00, 0, 0, 0, 0, 0, 0,
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xF7, /* 11-18 ref = 1015  */
        	0x00, 0x00, 0x00, 0xC8, /* 19-22 shares = 200 */
    	};
    	check_num("X ref", itch_cancel_ref(cancel), 1015);
    	check_num("X shares", itch_cancel_shares(cancel), 200);

   	 /* D: order 1018 deleted */
    	const uint8_t del[19] = {
        	'D', 0x00, 0x0D, 0x00, 0x00, 0, 0, 0, 0, 0, 0,
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xFA, /* 11-18 ref = 1018 */
    	};
    	check_num("D ref", itch_delete_ref(del), 1018);

    	/* U: order 1001 replaced by 1002, 50 shares at $150.01 */
    	const uint8_t repl[35] = {
        	'U', 0x00, 0x0D, 0x00, 0x00, 0, 0, 0, 0, 0, 0,
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xE9, /* 11-18 old ref = 1001 */
        	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xEA, /* 19-26 new ref = 1002 */
        	0x00, 0x00, 0x00, 0x32, /* 27-30 shares = 50    */
        	0x00, 0x16, 0xE3, 0xC4, /* 31-34 price = 1500100 */
    	};
    	check_num("U old ref", itch_replace_old_ref(repl), 1001);
    	check_num("U new ref", itch_replace_new_ref(repl), 1002);
    	check_num("U shares",  itch_replace_shares(repl), 50);
    	check_num("U price",   itch_replace_price(repl), 1500100);

    	check_num("A size", sizeof(add), itch_msg_len['A']);
    	check_num("E size", sizeof(exec), itch_msg_len['E']);
    	check_num("C size", sizeof(execp), itch_msg_len['C']);
    	check_num("X size", sizeof(cancel),itch_msg_len['X']);
    	check_num("D size", sizeof(del), itch_msg_len['D']);
    	check_num("U size", sizeof(repl), itch_msg_len['U']);

	/* R: Stock Directory, locate number 13, "AAPL    ", market category 'Q'.
   	Bytes 20 - 38 are left out, so they are set to zero. */
	const uint8_t dir_msg[39] = {
		'R',
		0x00, 0x0D, /* locate number: 13*/
		0x00, 0x00, /* tracking number */
		0x0a, 0x11, 0xea, 0x0e, 0x8c, 0x43, /* timestamp */
		'A', 'A', 'P', 'L', ' ', ' ', ' ', ' ', /* stock at offset 11 */
		'Q', /* market category */
	};

	check_num("R size", sizeof(dir_msg), itch_msg_len['R']);
	check_num("R locate", itch_hdr_locate(dir_msg), 13);
	check_true("R stock bytes", memcmp(itch_dir_stock(dir_msg), "AAPL    ", 8) == 0);
	check_true("R stock points into msg", itch_dir_stock(dir_msg) == dir_msg + 11);

	const uint8_t sys_msg[12] = {
		'S',
		0x00, 0x00, /* locate */
		0x00, 0x00, /* tracking number */
		0x0a, 0x11, 0xea, 0x0e, 0x8c, 0x43, /* timestamp */
		'O', /* event code at offset 11 */
	};

	check_num("S size", itch_msg_len['S'], sizeof(sys_msg));
	check_num("S event code", itch_sys_event(sys_msg), 'O');

    	return failures ? 1 : 0;
}
