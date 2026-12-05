// HAL: photo storage (FAT volume shared with USB) and settings.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "../ble_proto.h"
#include "../photo_list.h"

namespace hal {

namespace flash {
bool begin();
bool writable();                   // false while a USB host owns the volume
bool readable();                   // same: photo reads are skipped while the host owns it
bool take_changed();               // the host changed files since last call
uint8_t album_count();             // 1 (main folder) + subfolders
bool list_photos(uint8_t album, NameList& out);
uint16_t total_photos();
bool open_photo(uint8_t album, const char* name);
bool read_photo(uint32_t file_offset, uint8_t* buf, uint32_t len);
void close_photo();
proto::UploadStore& upload_store();
bool load_state(void* buf, size_t len);
bool save_state(const void* buf, size_t len);
bool append_session(const char* csv_line);   // also refreshes STATS.CSV when possible
}  // namespace flash

}  // namespace hal
