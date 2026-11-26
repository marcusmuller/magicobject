#pragma once

#include "Mesh.hpp"
#include <array>
#include <optional>
#include <string>

namespace magic {

struct DrawingReview {
    std::array<std::vector<claro::Line>,4> before, after;
    bool hasAxon=false;
    std::array<std::optional<std::vector<claro::FillPolygon>>,3> coverage;
    unsigned joined=0, restored=0, simplifiedViews=0, wovenViews=0;
    std::wstring explanation;
};

bool SameDrawing(const std::vector<claro::Line>& a,const std::vector<claro::Line>& b);
DrawingReview ReviewDrawing(const std::wstring& model,const std::vector<claro::Piece>& mesh,
    claro::Symbols current,bool silhouette,const std::wstring& instructions,
    std::array<bool,3> generated={true,true,true},const std::map<int,claro::Surface>* colors=nullptr,
    const std::vector<claro::Line>* axon=nullptr,double azimuth=45.,double elevation=35.2643897,
    claro::Vec3 factors={1,1,1});

} // namespace magic
