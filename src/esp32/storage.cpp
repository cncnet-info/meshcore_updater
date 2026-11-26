#include "../storage.h"
#include <LittleFS.h>

namespace storage {

bool begin() { return LittleFS.begin(false, "/littlefs", 10, "storage"); }
fs::FS& fs() { return LittleFS; }

bool delete_file(const char* name) { return LittleFS.remove(name); }

}