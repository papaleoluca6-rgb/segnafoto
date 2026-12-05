// hal_flash: photos on a FAT volume in the QSPI flash (shared with USB), settings and
// session log in the internal flash (LittleFS, invisible to the USB host).
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
#include <segnafoto.h>

#include "config.h"
#include "flash_shared.h"

static Adafruit_FlashTransport_QSPI s_transport;
Adafruit_SPIFlash g_flash(&s_transport);
FatVolume g_fat;
volatile bool g_fat_changed = false;

namespace {

const char kStateFile[] = "/state.bin";
const char kStateTmp[] = "/state.tmp";
const char kLogFile[] = "/sessions.csv";
const char kLogOld[] = "/sessions.old";
const char kCsvHeader[] = "data,minuti,libro\n";

bool g_ready = false;
NameList g_albums;  // subfolders of FOTO/, sorted
bool g_albums_valid = false;
FatFile g_photo;

void scan_albums() {
  g_albums.clear();
  FatFile dir, f;
  if (dir.open(CFG_PHOTO_DIR, O_RDONLY)) {
    char name[NameList::kNameMax + 1];
    while (f.openNext(&dir, O_RDONLY)) {
      if (f.isDir() && f.getName(name, sizeof(name)) && name[0] != '.' && name[0] != '_') {
        g_albums.add(name);
      }
      f.close();
    }
    dir.close();
  }
  g_albums.sort();
  g_albums_valid = true;
}

void album_path(uint8_t album, char* out, size_t n) {
  if (!g_albums_valid) scan_albums();
  if (album == 0 || album > g_albums.count()) {
    snprintf(out, n, "%s", CFG_PHOTO_DIR);
  } else {
    snprintf(out, n, "%s/%s", CFG_PHOTO_DIR, g_albums.at(album - 1));
  }
}

bool is_photo_name(const char* name) {
  return name[0] != '_' && name[0] != '.' && NameList::has_ext(name, CFG_PHOTO_EXT);
}

uint16_t count_in(const char* path) {
  FatFile dir, f;
  uint16_t n = 0;
  char name[NameList::kNameMax + 1];
  if (!dir.open(path, O_RDONLY)) return 0;
  while (f.openNext(&dir, O_RDONLY)) {
    if (f.isFile() && f.getName(name, sizeof(name)) && is_photo_name(name)) n++;
    f.close();
  }
  dir.close();
  return n;
}

// ---- BLE upload into a temporary file, renamed on commit ----
class FlashUploadStore : public proto::UploadStore {
 public:
  proto::Result begin(uint32_t length, uint8_t album) override {
    if (!g_ready || !hal::flash::writable()) return proto::kBusy;
    abort();
    if (!g_albums_valid) scan_albums();
    if (album > g_albums.count()) {
      // Unknown album number: create FOTO/ALBUM<n>.
      snprintf(dir_, sizeof(dir_), "%s/%s%u", CFG_PHOTO_DIR, CFG_ALBUM_PREFIX, (unsigned)album);
      if (!g_fat.exists(dir_) && !g_fat.mkdir(dir_)) return proto::kUnknown;
      g_albums_valid = false;
    } else {
      album_path(album, dir_, sizeof(dir_));
    }
    uint64_t free_bytes = (uint64_t)g_fat.freeClusterCount() * g_fat.bytesPerCluster();
    if (free_bytes < length) return proto::kFull;
    if (!file_.open(CFG_UPLOAD_TMP, O_RDWR | O_CREAT | O_TRUNC)) return proto::kUnknown;
    return proto::kOk;
  }

  bool write(uint32_t offset, const uint8_t* data, size_t len) override {
    if (!file_.isOpen() || !hal::flash::writable()) return false;  // host mounted mid upload
    if (offset > file_.fileSize()) {
      // Gap (out of order write): pad with zeros up to offset.
      static const uint8_t zeros[64] = {0};
      if (!file_.seekEnd()) return false;
      while (file_.fileSize() < offset) {
        uint32_t n = offset - file_.fileSize();
        if (n > sizeof(zeros)) n = sizeof(zeros);
        if (file_.write(zeros, n) != n) return false;
      }
    }
    return file_.seekSet(offset) && file_.write(data, len) == len;
  }

  bool read(uint32_t offset, uint8_t* data, size_t len) override {
    return file_.isOpen() && file_.seekSet(offset) && file_.read(data, len) == (int)len;
  }

  proto::Result commit(uint16_t* photo_count) override {
    if (!file_.isOpen()) return proto::kUnknown;
    file_.sync();
    file_.close();
    char path[96];
    bool found = false;
    const uint32_t kMaxSeq = 99999;  // 5 digits in the name
    for (uint32_t i = 1; i <= kMaxSeq && !found; i++) {
      snprintf(path, sizeof(path), "%s/%s%05lu%s", dir_, CFG_UPLOAD_PREFIX, (unsigned long)i,
               CFG_PHOTO_EXT);
      found = !g_fat.exists(path);
    }
    if (!found || !g_fat.rename(CFG_UPLOAD_TMP, path)) {
      g_fat.remove(CFG_UPLOAD_TMP);
      return proto::kUnknown;
    }
    g_flash.syncBlocks();
    *photo_count = hal::flash::total_photos();
    return proto::kOk;
  }

  void abort() override {
    if (file_.isOpen()) file_.close();
    if (g_ready && g_fat.exists(CFG_UPLOAD_TMP)) g_fat.remove(CFG_UPLOAD_TMP);
  }

 private:
  FatFile file_;
  char dir_[64];
};

FlashUploadStore g_store;

bool format_volume() {
  hal::log("flash: formatting FAT volume\n");
  static uint8_t sector[512];
  FatFormatter fmt;
  if (!fmt.format(&g_flash, sector, nullptr)) return false;
  g_flash.syncBlocks();
  return g_fat.begin(&g_flash);
}

// Rewrites STATS.CSV on the USB volume from the internal session log (read only there).
void refresh_stats_csv() {
  if (!g_ready || !hal::flash::writable()) return;
  FatFile out;
  if (out.open(CFG_STATS_CSV, O_RDONLY)) {
    out.attrib(0);  // clear read only so it can be replaced
    out.close();
    g_fat.remove(CFG_STATS_CSV);
  }
  if (!out.open(CFG_STATS_CSV, O_WRONLY | O_CREAT | O_TRUNC)) return;
  out.write(kCsvHeader, sizeof(kCsvHeader) - 1);
  const char* logs[2] = {kLogOld, kLogFile};
  uint8_t buf[128];
  for (int i = 0; i < 2; i++) {
    Adafruit_LittleFS_Namespace::File in(InternalFS);
    if (!in.open(logs[i], Adafruit_LittleFS_Namespace::FILE_O_READ)) continue;
    int n;
    while ((n = in.read(buf, sizeof(buf))) > 0) out.write(buf, (size_t)n);
    in.close();
  }
  out.close();
  if (out.open(CFG_STATS_CSV, O_RDONLY)) {
    out.attrib(FS_ATTRIB_READ_ONLY);
    out.close();
  }
  g_flash.syncBlocks();
}

}  // namespace

namespace hal {
namespace flash {

bool begin() {
  InternalFS.begin();
  static const SPIFlash_Device_t kDevice = CFG_QSPI_FLASH_DEVICE;
  if (!g_flash.begin(&kDevice, 1)) {
    hal::log("flash: QSPI chip not recognised\n");
    return false;
  }
  hal::log("flash: JEDEC %06lX, %lu KB\n", (unsigned long)g_flash.getJEDECID(),
           (unsigned long)(g_flash.size() / 1024));
  if (!g_fat.begin(&g_flash) && !format_volume()) return false;
  if (!g_fat.exists(CFG_PHOTO_DIR)) g_fat.mkdir(CFG_PHOTO_DIR);
  if (g_fat.exists(CFG_UPLOAD_TMP)) g_fat.remove(CFG_UPLOAD_TMP);
  g_flash.syncBlocks();
  g_ready = true;
  scan_albums();
  return true;
}

bool writable() { return g_ready && !hal::usb::mounted(); }

bool readable() { return writable(); }

bool take_changed() {
  if (!g_fat_changed) return false;
  g_fat_changed = false;
  g_albums_valid = false;
  return true;
}

uint8_t album_count() {
  if (!g_albums_valid) scan_albums();
  return (uint8_t)(1 + g_albums.count());
}

bool list_photos(uint8_t album, NameList& out) {
  out.clear();
  if (!g_ready) return false;
  char path[64];
  album_path(album, path, sizeof(path));
  FatFile dir, f;
  if (!dir.open(path, O_RDONLY)) return false;
  char name[NameList::kNameMax + 1];
  while (f.openNext(&dir, O_RDONLY)) {
    if (f.isFile() && f.getName(name, sizeof(name)) && is_photo_name(name)) out.add(name);
    f.close();
  }
  dir.close();
  out.sort();
  return true;
}

uint16_t total_photos() {
  if (!g_ready) return 0;
  uint16_t n = count_in(CFG_PHOTO_DIR);
  char path[64];
  for (uint8_t a = 1; a < album_count(); a++) {
    album_path(a, path, sizeof(path));
    n += count_in(path);
  }
  return n;
}

bool open_photo(uint8_t album, const char* name) {
  if (!g_ready) return false;
  if (g_photo.isOpen()) g_photo.close();
  char path[112];
  album_path(album, path, sizeof(path) - NameList::kNameMax - 2);
  size_t len = strlen(path);
  snprintf(path + len, sizeof(path) - len, "/%s", name);
  return g_photo.open(path, O_RDONLY);
}

bool read_photo(uint32_t file_offset, uint8_t* buf, uint32_t len) {
  return g_photo.isOpen() && g_photo.seekSet(file_offset) && g_photo.read(buf, len) == (int)len;
}

void close_photo() {
  if (g_photo.isOpen()) g_photo.close();
}

proto::UploadStore& upload_store() { return g_store; }

bool load_state(void* buf, size_t len) {
  Adafruit_LittleFS_Namespace::File f(InternalFS);
  // A leftover temporary file means the swap was interrupted after a complete write.
  if (!InternalFS.exists(kStateFile) && InternalFS.exists(kStateTmp)) {
    InternalFS.rename(kStateTmp, kStateFile);
  }
  if (!f.open(kStateFile, Adafruit_LittleFS_Namespace::FILE_O_READ)) return false;
  bool ok = f.size() == len && f.read(buf, len) == (int)len;
  f.close();
  return ok;
}

bool save_state(const void* buf, size_t len) {
  // Write a temporary file, then swap: a power loss never leaves no state at all.
  InternalFS.remove(kStateTmp);  // FILE_O_WRITE appends
  Adafruit_LittleFS_Namespace::File f(InternalFS);
  if (!f.open(kStateTmp, Adafruit_LittleFS_Namespace::FILE_O_WRITE)) return false;
  bool ok = f.write((const uint8_t*)buf, len) == len;
  f.close();
  if (!ok) return false;
  InternalFS.remove(kStateFile);
  return InternalFS.rename(kStateTmp, kStateFile);
}

bool append_session(const char* csv_line) {
  {
    Adafruit_LittleFS_Namespace::File f(InternalFS);
    if (f.open(kLogFile, Adafruit_LittleFS_Namespace::FILE_O_READ)) {
      uint32_t size = f.size();
      f.close();
      if (size > CFG_STATS_LOG_MAX) {
        InternalFS.remove(kLogOld);
        InternalFS.rename(kLogFile, kLogOld);
      }
    }
  }
  Adafruit_LittleFS_Namespace::File f(InternalFS);
  if (!f.open(kLogFile, Adafruit_LittleFS_Namespace::FILE_O_WRITE)) return false;
  bool ok = f.write(csv_line) == strlen(csv_line) && f.write("\n") == 1;
  f.close();
  refresh_stats_csv();
  return ok;
}

}  // namespace flash
}  // namespace hal
