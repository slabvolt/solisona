#pragma once

#include <cstddef>
#include <cstdint>

namespace solisona {

// CRC-16/CCITT-FALSE matching docs/ble-gatt-spec.md and app/src/protocol/crc16.ts:
// polynomial 0x1021, initial value 0xFFFF, no reflection, no final XOR.
// Check value for ASCII "123456789" is 0x29B1.
inline uint16_t crc16_ccitt_false(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFFu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (int bit = 0; bit < 8; ++bit) {
      if (crc & 0x8000u) {
        crc = static_cast<uint16_t>((crc << 1) ^ 0x1021u);
      } else {
        crc = static_cast<uint16_t>(crc << 1);
      }
    }
  }
  return crc;
}

inline void append_crc16_le(uint8_t* buf, size_t body_len) {
  const uint16_t crc = crc16_ccitt_false(buf, body_len);
  buf[body_len] = static_cast<uint8_t>(crc & 0xFFu);
  buf[body_len + 1] = static_cast<uint8_t>((crc >> 8) & 0xFFu);
}

inline bool verify_crc16_le(const uint8_t* buf, size_t total_len) {
  if (total_len < 3) return false;
  const uint16_t stored = static_cast<uint16_t>(buf[total_len - 2]) |
                          (static_cast<uint16_t>(buf[total_len - 1]) << 8);
  return stored == crc16_ccitt_false(buf, total_len - 2);
}

}  // namespace solisona
