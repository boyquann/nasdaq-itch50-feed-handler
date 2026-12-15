#ifndef ITCH_MSG_H
#define ITCH_MSG_H

#include <stdint.h>

/* Length in bytes of each ITCH 5.0 message type, indexed by their type byte. 
 * 0 means "not a known type". These values are from the NASDAQ TotalView-ITCH 5.0 specification */
extern const uint8_t itch_msg_len[256];

#endif /* ITCH_MSG_H */
