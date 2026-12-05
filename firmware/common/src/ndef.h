// NFC Forum Type 2 Tag memory image holding one NDEF URI record (read only).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ndef {

const size_t kUidLen = 7;

// Builds the URI record (with prefix compression). Returns its length or 0 if out is too small.
size_t build_uri_record(const char* uri, uint8_t* out, size_t cap);

// Builds the whole T2T memory (pages 0..N, 4 bytes each), padded to 16 bytes.
// uid: 7 bytes. Returns the memory size or 0 on error.
size_t build_t2t_image(const uint8_t uid[kUidLen], const char* uri, uint8_t* out, size_t cap);

}  // namespace ndef
