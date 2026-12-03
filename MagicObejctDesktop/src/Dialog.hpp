#pragma once

#include "Mesh.hpp"
#include "Glb.hpp"
#include <set>
#include <filesystem>
#include <functional>
#include <optional>
#include <memory>
#include <string>
#include <windows.h>

namespace claro {

enum class Destination { Gsm, Lcf, Glb, Fbx };

struct OriginAlignment {
    enum class Horizontal { Initial, Center, Corner } xy=Horizontal::Initial;
    enum class Vertical { Initial, Base, Middle, Top } z=Vertical::Initial;
    std::optional<Vec3> vertex;
    std::array<std::optional<double>,3> fraction;
};

inline Vec3 AlignedOrigin(const Bounds& bounds,Vec3 initial,OriginAlignment alignment)
{
    const auto center=(bounds.low+bounds.high)*.5;
    initial=alignment.vertex.value_or(initial);
    if (alignment.xy==OriginAlignment::Horizontal::Center) {
        initial.x=center.x;
        initial.y=center.y;
    } else if (alignment.xy==OriginAlignment::Horizontal::Corner) {
        initial.x=bounds.low.x;
        initial.y=bounds.low.y;
    }
    if (alignment.z==OriginAlignment::Vertical::Base) initial.z=bounds.low.z;
    if (alignment.z==OriginAlignment::Vertical::Middle) initial.z=center.z;
    if (alignment.z==OriginAlignment::Vertical::Top) initial.z=bounds.high.z;
    double Vec3::* const axes[]{&Vec3::x,&Vec3::y,&Vec3::z};
    const auto span=bounds.high-bounds.low;
    auto coordinate=std::array{initial.x,initial.y,initial.z};
    for (int i=0;i<3;++i)
        if (alignment.fraction[i]) coordinate[i]=(bounds.low.*axes[i])+(span.*axes[i]) * *alignment.fraction[i];
    return {coordinate[0],coordinate[1],coordinate[2]};
}

struct ProjectSettings;

struct ImportedSource {
    std::filesystem::path file;
    Model model;
    std::shared_ptr<ProjectSettings> project;
};

struct AuthorProfile {
    std::wstring name, email, phone, region, website, productLink, description, keywords;
    Surface logo;
};

struct ExportProtection {
    std::wstring password;
    ~ExportProtection() { SecureZeroMemory(password.data(),password.size()*sizeof(wchar_t)); }
};

struct Choices {
    std::filesystem::path sourceFile;
    std::shared_ptr<ProjectSettings> project;
    std::wstring name;
    AuthorProfile author;
    std::shared_ptr<ExportProtection> protection;
    std::size_t sceneObjects = 0;
    Vec3 scaleFactors{1.,1.,1.};
    std::vector<Piece> pieces;
    std::map<int,magic::TwinmotionMaps> glbMaps;
    std::set<unsigned> glbGroups;
    bool glbTwoSided=false,glbSeparateMaps=false,glbOriginal=false;
    Symbols symbols;
    SymbolFills symbolFills;
    bool replace = true;
    bool placeAfterImport = false;
    Destination destination = Destination::Gsm;
    Detail detail = Detail::Balanced;
    bool silhouette = false;
    bool cleanMesh = false;
    bool refinedSymbols = false;
    OriginAlignment alignment;
    Vec3 originalDimensions{};
    std::optional<Bounds> region;
    std::optional<ImportedSource> input;
    std::vector<std::filesystem::path> batchFiles;
    std::size_t batchIndex = 0, batchTotal = 0;
    std::optional<std::filesystem::path> textureFolder;
    bool useSelection = false;
    std::vector<char> referencePng;
    int inputUnit = 0;
    int displayUnit = 0;
    bool proportional = true;
    bool fileBatch = false;
    bool nextGroup = false;
};

struct SaveOutcome {
    bool saved = false;
    bool nextGroup = false;
    bool batch = false;
};
using PrepareSave = std::function<void(Destination)>;
using SaveObject = std::function<SaveOutcome(HWND,const PrepareSave&)>;

bool Configure(HWND parent, Model& model, const std::wstring& sourceName, Choices& choices,
               std::size_t instances = 1, bool moreGroups = false, bool imported = false, SaveObject saveObject = {});

} // namespace claro
