#pragma once

#include "Mesh.hpp"
#include <filesystem>
#include <set>

namespace magic {
struct TwinmotionMaps {
    claro::Surface baseColor, normal, roughness, metallic;
    bool foliage=false;
};
void SaveGlb(const std::filesystem::path& destination, const std::vector<claro::Piece>& pieces,
    const std::map<int, claro::Surface>& surfaces);
std::size_t ExportTwinmotionGlb(const std::filesystem::path& destination, const std::vector<claro::Piece>& pieces,
    const std::map<int, claro::Surface>& surfaces, bool twoSided,
    const std::map<int,TwinmotionMaps>& maps,
    const std::set<unsigned>& groups={},bool separateMaps=false);
void SaveFbx(const std::filesystem::path& destination, const std::vector<claro::Piece>& pieces,
    const std::map<int, claro::Surface>& surfaces);
}
