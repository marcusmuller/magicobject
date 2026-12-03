#pragma once

#include "Mesh.hpp"
#include "TextureMapping.hpp"
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>

namespace claro {
std::vector<char> PreviewForAnalysis(const Canvas& image, bool compare);
}

namespace magic {

struct Advice {
    std::wstring summary;
    std::wstring name;
    double scale = 1.;
    int reduction = 0;
    bool silhouette = false;
};

struct ModelReview {
    std::wstring name;
    claro::Vec3 size{};
    std::size_t faces = 0, reducedFaces = 0, objects = 0;
    int currentReduction = 0;
};

struct ModelAdvice {
    std::wstring message;
    std::optional<Advice> proposal;
    double targetHeight = 0.;
    bool needsSetup = false;
};
class OllamaUnavailable : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

std::map<unsigned,std::size_t> SceneObjects(const std::vector<claro::Piece>& pieces);
void ConsolidateSceneMeshes(claro::Model& model);
Advice InspectModel(const ModelReview& model);
ModelAdvice AskLocalModel(const std::wstring& modelName,const ModelReview& review,const Advice& baseline,
    const std::vector<char>& image = {}, const std::wstring& instructions = {});
std::string AskVision(const std::wstring& preferred,const std::string& prompt,std::string_view schema,
    const std::vector<std::vector<char>>& images);
struct UvAdvice {
    UvMapping mapping;
    std::wstring explanation;
};
UvAdvice ReviewUv(const std::wstring& preferred,const std::vector<char>& checker,const UvMapping& current);
void DownloadLocalModel(const std::wstring& modelName,const std::function<void(std::wstring)>& progress);
bool LocalModelInstalled(const std::wstring& modelName);
std::filesystem::path LocalModelsPath();
std::string Utf8(const std::wstring& value);
std::wstring FromUtf8(const std::string& value);

}
