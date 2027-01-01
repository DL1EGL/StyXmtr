/* The functions of zstddeclib.c (Zstandard 1.5.7) that StyXmtr calls. */
#ifndef STYXMTR_ZSTDDEC_H
#define STYXMTR_ZSTDDEC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Unpacks one frame; returns its size or an error, see ZSTD_isError. */
size_t ZSTD_decompress(void* dst, size_t dstCapacity, const void* src, size_t compressedSize);
unsigned ZSTD_isError(size_t code);

#ifdef __cplusplus
}
#endif

#endif
