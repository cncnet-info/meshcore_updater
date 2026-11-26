#include "zip_reader.h"

#include "storage.h"
#include <rom/crc.h>

namespace zip_reader {

namespace {

constexpr uint32_t kLfhSig = 0x04034b50;   // "PK\x03\x04"
constexpr uint32_t kCdSig  = 0x02014b50;   // central directory entry — stop walking when we hit it

File     g_file;
uint32_t g_cursor = 0;   // position of the next LFH to parse

bool seek_file(uint32_t position) {
  return g_file.seek(position);
}

template <typename T>
bool read_le(uint16_t off, T* out) {
  uint8_t buf[sizeof(T)];
  if (g_file.read(buf, sizeof(T)) != (int)sizeof(T)) return false;
  T v = 0;
  for (size_t i = 0; i < sizeof(T); i++) v |= ((T)buf[i]) << (8 * i);
  *out = v;
  (void)off;
  return true;
}

}  // namespace

bool open(const char* path) {
  close();
  g_file = storage::fs().open(path, "r");
  if (!g_file) return false;
  g_cursor = 0;
  return true;
}

void close() {
  if (g_file) g_file.close();
  g_cursor = 0;
}

bool next(Entry* out) {
  if (!g_file) return false;
  if (!seek_file(g_cursor)) return false;

  uint32_t sig;
  if (!read_le<uint32_t>(0, &sig)) return false;
  if (sig != kLfhSig) return false;        // central directory or EOF — done

  // Local File Header layout (after the signature):
  //   2 version, 2 flags, 2 method, 2 mtime, 2 mdate,
  //   4 crc32, 4 csize, 4 usize, 2 namelen, 2 extralen
  uint16_t flags, method, namelen, extralen;
  uint32_t csize, usize;
  if (g_cursor > g_file.size() || g_file.size() - g_cursor < 30) return false;
  if (!seek_file(g_cursor + 6)) return false;
  if (!read_le<uint16_t>(0, &flags)) return false;
  if (!read_le<uint16_t>(0, &method)) return false;
  if (!seek_file(g_cursor + 14)) return false;
  if (!read_le<uint32_t>(0, &out->crc32)) return false;
  if (!read_le<uint32_t>(0, &csize))  return false;
  if (!read_le<uint32_t>(0, &usize))  return false;
  if (!read_le<uint16_t>(0, &namelen)) return false;
  if (!read_le<uint16_t>(0, &extralen)) return false;

  if (method != 0 || csize != usize || (flags & ~0x0800)) {
    return false;
  }

  uint64_t data_offset = static_cast<uint64_t>(g_cursor) + 30 + namelen + extralen;
  if (namelen == 0 || data_offset + csize > g_file.size()) return false;

  // Filename starts at g_cursor + 30.
  if (!seek_file(g_cursor + 30)) return false;
  uint16_t name_to_read = namelen;
  if (name_to_read >= sizeof(out->name)) name_to_read = sizeof(out->name) - 1;
  if (g_file.read(reinterpret_cast<uint8_t*>(out->name), name_to_read) != name_to_read) return false;
  out->name[name_to_read] = '\0';

  out->data_offset = static_cast<uint32_t>(data_offset);
  out->size        = usize;

  g_cursor = out->data_offset + csize;
  return true;
}

bool find(const char* name, Entry* out) {
  if (!g_file) return false;
  g_cursor = 0;
  Entry e;
  while (next(&e)) {
    if (strcmp(e.name, name) == 0) {
      *out = e;
      return true;
    }
  }
  return false;
}

int read(const Entry& e, uint32_t offset, void* buf, uint32_t len) {
  if (!g_file) return -1;
  if (offset >= e.size) return 0;
  if (len > e.size - offset) len = e.size - offset;
  if (!seek_file(e.data_offset + offset)) return -1;
  return g_file.read(static_cast<uint8_t*>(buf), len);
}

bool validate() {
  if (!g_file) return false;
  g_cursor = 0;
  Entry entry;
  uint32_t entries = 0;
  uint8_t buffer[512];
  while (next(&entry)) {
    ++entries;
    uint32_t checksum = 0;
    uint32_t offset = 0;
    while (offset < entry.size) {
      uint32_t count = entry.size - offset;
      if (count > sizeof(buffer)) count = sizeof(buffer);
      if (read(entry, offset, buffer, count) != static_cast<int>(count)) return false;
      checksum = crc32_le(checksum, buffer, count);
      offset += count;
      delay(1);
    }
    if (checksum != entry.crc32) return false;
  }
  uint32_t signature = 0;
  return entries > 0 && seek_file(g_cursor) && read_le<uint32_t>(0, &signature) && signature == kCdSig;
}

}  // namespace zip_reader
