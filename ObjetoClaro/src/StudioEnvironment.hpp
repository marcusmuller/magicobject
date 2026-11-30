#pragma once
#include <filesystem>
#include <cstdint>
#include <memory>
#include <vector>

namespace claro {
struct StudioEnvironment {
    int width=0,height=0;
    std::vector<float> rgba;
    int panoramaWidth=0,panoramaHeight=0;
    std::vector<std::uint16_t> panorama;
};
std::shared_ptr<const StudioEnvironment> LoadStudioEnvironment(const std::filesystem::path& file);
}
