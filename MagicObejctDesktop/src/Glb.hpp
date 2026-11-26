#pragma once

#include "Mesh.hpp"
#include <filesystem>

namespace magic {
void SaveGlb(const std::filesystem::path& destination, const std::vector<claro::Piece>& pieces,
    const std::map<int, claro::Surface>& surfaces);
void SaveFbx(const std::filesystem::path& destination, const std::vector<claro::Piece>& pieces,
    const std::map<int, claro::Surface>& surfaces);
}
