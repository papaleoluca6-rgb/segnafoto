// CRC-32 IEEE 802.3 (reflected, poly 0xEDB88320), same as zlib/Python binascii.crc32.
#pragma once
#include <stddef.h>
#include <stdint.h>

// Start with crc = 0, feed chunks, the result is the final CRC.
uint32_t crc32_update(uint32_t crc, const uint8_t* data, size_t len);
