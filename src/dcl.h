#ifndef DCL_H
#define DCL_H
#include <stddef.h>
#include <stdint.h>
/* Returns 0 on success; *produced = bytes written. */
int dcl_explode(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen, size_t *produced);
#endif
