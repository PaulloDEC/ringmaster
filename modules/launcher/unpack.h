/* SHA-256 and DEFLATE (RFC 1951) decompression for the installer. No Windows here. */
#ifndef RM_UNPACK_H
#define RM_UNPACK_H
#include <stddef.h>
#include <stdint.h>
typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; unsigned n; } Sha256;
void sha256_init(Sha256 *s);
void sha256_add(Sha256 *s, const void *data, size_t n);
void sha256_end(Sha256 *s, uint8_t out[32]);
/* raw deflate; 1 if exactly outlen bytes came out and the data was sound */
int inflate_raw(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen);
#endif
