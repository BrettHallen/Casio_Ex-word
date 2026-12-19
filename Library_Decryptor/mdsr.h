/* mdsr.h - portable MDSR2 cipher (CASIO EX-word add-on encryption) */
#ifndef MDSR_H
#define MDSR_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t  iv[16];      /* first 16 bytes of the key, zero padded */
    uint32_t seed;        /* key bytes 4..7, little endian           */
    uint32_t sched[16];   /* key schedule                            */
} mdsr_ctx;

/* Equivalent of XMDSRInitEncryption2 / XMDSRInitDecryption2. */
void mdsr_init(mdsr_ctx *ctx, const uint8_t *key, uint32_t len);
/* Equivalent of XMDSREncryption2 / XMDSRDecryption2 (whole buffer). */
void mdsr_encrypt(const mdsr_ctx *ctx, const uint8_t *src, uint8_t *dst, size_t size);
void mdsr_decrypt(const mdsr_ctx *ctx, const uint8_t *src, uint8_t *dst, size_t size);

#endif
