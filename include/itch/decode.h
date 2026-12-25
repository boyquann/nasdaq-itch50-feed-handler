#ifndef ITCH_DECODE_H
#define ITCH_DECODE_H

#include "itch/byteorder.h"
#include <stdint.h>

/* Dispatch */

/* Handler: one of the PROGRAM's functions, called for one kind of message.
   ctx: the program's own data, passed through.
   msg: the message, pointing at its type byte. */
typedef void (*itch_msg_fn)(void *ctx, const uint8_t *msg);

/* The routing table: one slot per kind of message.
   The program fills in the slots it needs. NULL is skipped. */
struct itch_handlers {
    void *ctx; /* the program's own data, passed to every handler */
    itch_msg_fn on_any; /* called first, for EVERY message */
    itch_msg_fn on_system; /* 'S' */
    itch_msg_fn on_directory; /* 'R' */
    itch_msg_fn on_add; /* 'A' and 'F' */
    itch_msg_fn on_exec; /* 'E' */
    itch_msg_fn on_exec_price; /* 'C' */
    itch_msg_fn on_cancel; /* 'X' */
    itch_msg_fn on_delete; /* 'D' */
    itch_msg_fn on_replace; /* 'U' */
    itch_msg_fn on_other; /* every other known type */
};

/* Route one message to the program's handlers.
   Precondition: msg came from itch_frame_next() with status ITCH_FRAME_MSG. */
void itch_dispatch(const struct itch_handlers *h, const uint8_t *msg);

/* Accessors */

/* All accessors take `msg` pointing at the message's type byte,
   as returned by itch_frame_next() with status ITCH_FRAME_MSG.
   Offsets are from the Nasdaq TotalView-ITCH 5.0 specification. */

/* Common header: every message type */
static inline uint8_t itch_hdr_type(const uint8_t *msg)
{
	return msg[0];
}

static inline uint16_t itch_hdr_locate(const uint8_t *msg)
{
	return load_be16(msg + 1);
}

static inline uint16_t itch_hdr_tracking(const uint8_t *msg)
{
	return load_be16(msg + 3);
}

static inline uint64_t itch_hdr_timestamp(const uint8_t *msg)
{
	return load_be48(msg + 5);
}

/* Add Order: 'A' (36 bytes) and 'F' (40 bytes) share these offsets */
static inline uint64_t itch_add_ref (const uint8_t *msg)
{
	return load_be64(msg + 11);
}

static inline uint8_t itch_add_side(const uint8_t *msg)
{
	return msg[19]; /* 'B' or 'S' */
}

static inline uint32_t itch_add_shares(const uint8_t *msg)
{
	return load_be32(msg + 20);
}

static inline const uint8_t *itch_add_stock(const uint8_t *msg)
{
	return msg + 24; /* 8 bytes */
}

static inline uint32_t itch_add_price(const uint8_t *msg)
{
	return load_be32(msg + 32);
}

/* 'F' only: the market participant ID, 4 bytes */
static inline const uint8_t *itch_addf_mpid(const uint8_t *msg)
{ 
	return msg + 36; 
}

/* Order Executed: 'E' (31 bytes) */
static inline uint64_t itch_exec_ref(const uint8_t *msg)    
{ 
	return load_be64(msg + 11); 
}

static inline uint32_t itch_exec_shares(const uint8_t *msg) 
{ 
	return load_be32(msg + 19); 
}

static inline uint64_t itch_exec_match(const uint8_t *msg)  
{
       	return load_be64(msg + 23); 
}

/* Order Executed with Price: 'C' (36 bytes) */
static inline uint64_t itch_execp_ref(const uint8_t *msg)
{ 
	return load_be64(msg + 11); 
}

static inline uint32_t itch_execp_shares(const uint8_t *msg)
{ 
	return load_be32(msg + 19); 
}

static inline uint64_t itch_execp_match(const uint8_t *msg)
{ 
	return load_be64(msg + 23); 
}

static inline uint8_t  itch_execp_printable(const uint8_t *msg)
{ 
	return msg[31]; /* 'Y' or 'N' */
} 

static inline uint32_t itch_execp_price(const uint8_t *msg)
{ 
	return load_be32(msg + 32); 
}

/* Order Cancel: 'X' (23 bytes) */
static inline uint64_t itch_cancel_ref(const uint8_t *msg) 
{ 
	return load_be64(msg + 11); 
}

static inline uint32_t itch_cancel_shares(const uint8_t *msg)
{ 
	return load_be32(msg + 19); 
}

/* Order Delete: 'D' (19 bytes) */
static inline uint64_t itch_delete_ref(const uint8_t *msg)
{ 
	return load_be64(msg + 11); 
}

/* Order Replace: 'U' (35 bytes) */
static inline uint64_t itch_replace_old_ref(const uint8_t *msg) 
{ 
	return load_be64(msg + 11); 
}

static inline uint64_t itch_replace_new_ref(const uint8_t *msg) 
{ 
	return load_be64(msg + 19); 
}

static inline uint32_t itch_replace_shares(const uint8_t *msg)
{ 
	return load_be32(msg + 27); 
}

static inline uint32_t itch_replace_price(const uint8_t *msg) 
{ 
	return load_be32(msg + 31); 
}

/* 'R':  Stock Directory (39 bytes) */
static inline const uint8_t *itch_dir_stock(const uint8_t *msg)
{
	return msg + 11;
}

/* System Message Event Code */
static inline uint8_t itch_sys_event(const uint8_t *msg)
{
	return msg[11];
}

#endif /* ITCH_DECODE_H */
