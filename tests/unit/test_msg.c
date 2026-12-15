#include "itch/msg.h"
#include <inttypes.h>
#include <stdio.h>

static int failures = 0;

static void check(const char *name, uint8_t got, uint8_t want)
{
	if (got == want) {
		printf("PASS %-14s got %" PRIu8 "\n", name, got);
	} else {
		printf("FAIL %-14s got %" PRIu8 " want %" PRIu8 "\n", name, got, want);
		failures++;
	}
}

int main(void) 
{
	check("len S", itch_msg_len['S'], 12);
	check("len R", itch_msg_len['R'], 39);
	check("len H", itch_msg_len['H'], 25);
	check("len Y", itch_msg_len['Y'], 20);
	check("len L", itch_msg_len['L'], 26);
	check("len V", itch_msg_len['V'], 35);
	check("len W", itch_msg_len['W'], 12);
	check("len K", itch_msg_len['K'], 28);
	check("len J", itch_msg_len['J'], 35);
	check("len h", itch_msg_len['h'], 21);
	check("len A", itch_msg_len['A'], 36);
	check("len F", itch_msg_len['F'], 40);
	check("len E", itch_msg_len['E'], 31);
	check("len C", itch_msg_len['C'], 36);
	check("len X", itch_msg_len['X'], 23);
	check("len D", itch_msg_len['D'], 19);
	check("len U", itch_msg_len['U'], 35);
	check("len P", itch_msg_len['P'], 44);
	check("len Q", itch_msg_len['Q'], 40);
	check("len B", itch_msg_len['B'], 19);
	check("len I", itch_msg_len['I'], 50);
	check("len N", itch_msg_len['N'], 20);
	check("len O", itch_msg_len['O'], 48);

	check("len unknown 0x00", itch_msg_len[0x00], 0);
	check("len unknown 'Z'",  itch_msg_len['Z'],  0);
	check("len unknown 0xFF", itch_msg_len[0xFF], 0);

	int known = 0;

	for (int i = 0; i < 256; i++) {
		if (itch_msg_len[i] != 0) {
			known++;
		}
	}
	check("Known types", (uint8_t)known, 23);

	return failures ? 1 : 0;
}
