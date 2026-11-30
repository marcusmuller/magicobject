
#pragma once

#include "Dialog.hpp"
#include "PbrPreview.hpp"
#include <map>

namespace claro {

struct ProjectSettings {
    std::filesystem::path file, source, textureFolder;
    bool embedded = true, silhouette = false, clean = false, refined = false, proportional = true;
    int detail = 70, unit = 0, displayUnit = 0;
    Vec3 dimensions{};
    OriginAlignment alignment;
    std::optional<Bounds> region;
    std::wstring name;
    AuthorProfile author;
    Surface reference;
    std::map<int,MaterialPbrEdit> pbrEdits;
    std::map<int,std::array<std::wstring,4>> pbrNames;
    std::map<std::pair<int,Symbol>,std::vector<std::vector<Line>>> drawings;
    std::map<std::pair<int,Symbol>,std::pair<std::size_t,std::vector<FillPolygon>>> coverage;
    std::map<unsigned,Point2> hatchSeeds;
    unsigned drawingGroup=1;
    double azimuth=45, elevation=35.2643897;
    bool isometric=true;
};

std::optional<std::filesystem::path> AskProjectPath(HWND owner,bool save,const std::filesystem::path& suggested={});
void WriteProject(const ProjectSettings& settings,const Model& model);
ImportedSource ReadProject(const std::filesystem::path& file);

}

