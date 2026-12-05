#include "ndef.h"

#include <string.h>

namespace ndef {

// URI identifier codes (NFC Forum URI RTD), most common first.
struct Prefix {
  uint8_t code;
  const char* text;
};
static const Prefix kPrefixes[] = {
    {0x04, "https://"}, {0x02, "https://www."}, {0x03, "http://"}, {0x01, "http://www."},
};

size_t build_uri_record(const char* uri, uint8_t* out, size_t cap) {
  uint8_t code = 0x00;
  size_t best = 0;
  for (size_t i = 0; i < sizeof(kPrefixes) / sizeof(kPrefixes[0]); i++) {
    size_t pl = strlen(kPrefixes[i].text);
    if (pl > best && strncmp(uri, kPrefixes[i].text, pl) == 0) {
      best = pl;
      code = kPrefixes[i].code;
    }
  }
  const char* rest = uri + best;
  size_t rest_len = strlen(rest);
  size_t payload = 1 + rest_len;
  if (payload > 255) return 0;          // short record only
  size_t total = 4 + payload;
  if (total > cap) return 0;
  out[0] = 0xD1;                        // MB | ME | SR | TNF = well known
  out[1] = 0x01;                        // type length
  out[2] = (uint8_t)payload;
  out[3] = 'U';
  out[4] = code;
  memcpy(out + 5, rest, rest_len);
  return total;
}

size_t build_t2t_image(const uint8_t uid[kUidLen], const char* uri, uint8_t* out, size_t cap) {
  uint8_t rec[260];
  size_t rec_len = build_uri_record(uri, rec, sizeof(rec));
  if (rec_len == 0 || rec_len > 254) return 0;

  size_t data_len = 2 + rec_len + 1;            // NDEF TLV + terminator TLV
  size_t data_area = (data_len + 7) / 8 * 8;    // CC size field counts 8 byte units
  size_t total = 16 + data_area;
  total = (total + 15) / 16 * 16;               // READ returns 16 bytes
  if (total > cap || data_area / 8 > 255) return 0;
  memset(out, 0, total);

  // Pages 0..2: UID, check bytes, internal, lock (ISO/IEC 14443-3 cascade BCC).
  out[0] = uid[0];
  out[1] = uid[1];
  out[2] = uid[2];
  out[3] = (uint8_t)(0x88 ^ uid[0] ^ uid[1] ^ uid[2]);
  out[4] = uid[3];
  out[5] = uid[4];
  out[6] = uid[5];
  out[7] = uid[6];
  out[8] = (uint8_t)(uid[3] ^ uid[4] ^ uid[5] ^ uid[6]);
  out[9] = 0x48;  // internal byte as on NTAG21x
  out[10] = 0x00;
  out[11] = 0x00;
  // Page 3: capability container. NDEF 1.0, size, read free / write denied.
  out[12] = 0xE1;
  out[13] = 0x10;
  out[14] = (uint8_t)(data_area / 8);
  out[15] = 0x0F;
  // Page 4..: NDEF message TLV + terminator.
  out[16] = 0x03;
  out[17] = (uint8_t)rec_len;
  memcpy(out + 18, rec, rec_len);
  out[18 + rec_len] = 0xFE;
  return total;
}

}  // namespace ndef
