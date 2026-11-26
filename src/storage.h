#pragma once

#include <FS.h>

namespace storage {

bool begin();

fs::FS& fs();

bool delete_file(const char* name);

}  // namespace storage
