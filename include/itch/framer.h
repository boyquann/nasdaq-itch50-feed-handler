#ifndef ITCH_FRAMER_H
#define ITCH_FRAMER_H

#include <stddef.h>
#include <stdint.h>

struct itch_framer {
    const uint8_t *buf;   /* the block of bytes */
    size_t len;   /* number of valid bytes in buf */
    size_t pos;   /* where the next length prefix starts within buf */
    uint64_t base;  /* file offset of buf[0] */
};

enum itch_frame_status {
    ITCH_FRAME_MSG,           /* whole message, known type, correct length */
    ITCH_FRAME_UNKNOWN_TYPE,  /* whole message, type byte not an ITCH type */
    ITCH_FRAME_BAD_LEN,       /* whole message, length doesn't match its type */
    ITCH_FRAME_END,           /* no bytes left: the block ended between messages */
    ITCH_FRAME_PARTIAL,       /* the block ends partway through a message */
    ITCH_FRAME_ZERO_LEN,      /* a length of 0: framing cannot continue */
};

void itch_framer_init(struct itch_framer *f, const uint8_t *buf, size_t len, uint64_t base);

enum itch_frame_status itch_frame_next(struct itch_framer *f, const uint8_t **msg, uint16_t *msg_len);

#endif /* ITCH_FRAMER_H */
