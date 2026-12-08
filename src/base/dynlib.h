// Loading an optional library at run time (RADE, ONNX Runtime). Returns
// nullptr when the file is missing or cannot be loaded.
#pragma once

#include <filesystem>

namespace styxmtr::dynlib {

// Always with the full path. On Windows, the library's own folder is searched
// for its dependencies (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR), and nothing from the
// current directory or PATH: Windows ships its own, older onnxruntime.dll in
// System32 (Windows ML), which must not be the one that gets loaded.
// Elsewhere dlopen with RTLD_NOW | RTLD_LOCAL.
void* open(const std::filesystem::path& path);

// The address of an exported symbol, or nullptr.
void* symbol(void* library, const char* name);

} // namespace styxmtr::dynlib
