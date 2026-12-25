#pragma once
#include "ofFileUtils.h"
#include <filesystem>

namespace assetPaths {
// The executable lives in bin/, even when launched from another directory.
inline std::filesystem::path sourceRoot() {
    return (ofFilePath::getCurrentExeDirFS() / ".." / "src").lexically_normal();
}

inline std::filesystem::path scene(const char* folder) {
    return sourceRoot() / "scenes" / folder;
}

inline std::filesystem::path sharedShaders() {
    return sourceRoot() / "rendering" / "shaders";
}
}
