#pragma once

#include <cstddef>
#include <string>

namespace Sexy {
bool WriteSaveFile(const std::string& path, const void* bytes, std::size_t size);
#ifndef __EMSCRIPTEN__
bool WriteSaveFileOnWorker(const std::string& path, const void* bytes, std::size_t size);
#endif
}
