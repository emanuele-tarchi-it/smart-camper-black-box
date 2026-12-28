#pragma once
#include <stddef.h>
#include <stdint.h>

// CRC-32 comune (IEEE 802.3), lo stesso di zip e PNG.
uint32_t crc32(const void* data, size_t length);
