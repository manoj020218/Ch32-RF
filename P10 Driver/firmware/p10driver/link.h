// Master link: USART1 115200 8N1 on D5 (TX) / D6 (RX), RS485 direction on D4.
// Frame (PROJECT_MASTER.md section 6):
//   0x7E ver dst src seq cmd len_lo len_hi payload[len] crc_lo crc_hi
//   CRC-16/CCITT-FALSE over ver..payload. dst 0xFF = all boards, no reply.
#ifndef LINK_H
#define LINK_H
#include <stdint.h>

#define LINK_MAX_PAYLOAD 1024   // bigger pictures come in PICTURE + PICTURE_MORE parts
#define LINK_VER 1
#define LINK_BROADCAST 0xFF

// Called for every good frame addressed to us (or broadcast). Fill reply[]
// (after the status byte) and set *rlen; return the status (0 = OK).
typedef uint8_t (*link_handler_t)(uint8_t cmd, const uint8_t *p, uint16_t len,
                                  uint8_t *reply, uint16_t *rlen);

void link_init(uint8_t address, link_handler_t handler);
void link_set_address(uint8_t address);
void link_poll(void);                  // call often from the main loop
uint32_t link_quiet_ms(void);          // ms since the last received byte

typedef struct { uint32_t ok, crc_err, len_err, timeout, overrun, not_mine; } link_stats_t;
const link_stats_t *link_stats(void);

uint16_t crc16_ccitt(const uint8_t *d, uint32_t n, uint16_t crc);

#endif
