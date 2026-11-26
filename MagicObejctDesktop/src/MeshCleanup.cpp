#include "MeshCleanup.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace magic {
using namespace claro;

Piece CleanMesh(const Piece& piece)
{
    using Position=std::tuple<double,double,double>;
    using Corner=std::tuple<unsigned,double,double>;
    using FaceKey=std::tuple<int,bool,std::array<Corner,3>>;
    std::map<Position,unsigned> positions;
    std::set<FaceKey> seen;
    Piece cleaned;
    cleaned.sourceObject=piece.sourceObject;
    for (auto face : piece.faces) {
        const auto a=piece.vertices[face.v[0]], b=piece.vertices[face.v[1]], c=piece.vertices[face.v[2]];
        const auto cross=Cross(b-a,c-a);
        const auto area=Dot(cross,cross);
        if (!(area>0) || !std::isfinite(area))
            continue;
        std::array<Corner,3> key{};
        for (int i=0;i<3;++i) {
            const auto vertex=piece.vertices[face.v[i]];
            const auto [point,inserted]=positions.try_emplace({vertex.x,vertex.y,vertex.z},
                static_cast<unsigned>(cleaned.vertices.size()));
            if (inserted)
                cleaned.vertices.push_back(vertex);
            face.v[i]=point->second;
            const auto uv=face.mapped ? face.uv[i] : Point2{};
            key[i]={face.v[i],uv.x,uv.y};
        }
        std::rotate(key.begin(),std::min_element(key.begin(),key.end()),key.end());
        if (seen.emplace(face.material,face.mapped,key).second)
            cleaned.faces.push_back(face);
    }
    return cleaned.faces.empty() ? piece : std::move(cleaned);
}

std::vector<unsigned char> StructuralEdges(const Piece& piece)
{
    using EdgeKey=std::pair<unsigned,unsigned>;
    struct Edge { std::size_t face; unsigned bit; int uses; };
    std::map<EdgeKey,Edge> edges;
    std::vector<unsigned char> visible(piece.faces.size());
    std::vector<Vec3> normals;
    normals.reserve(piece.faces.size());
    for (const auto& face : piece.faces) {
        const auto a=piece.vertices[face.v[0]], b=piece.vertices[face.v[1]], c=piece.vertices[face.v[2]];
        normals.push_back(Unit(Cross(b-a,c-a)));
    }
    for (std::size_t index=0;index<piece.faces.size();++index) {
        const auto& face=piece.faces[index];
        for (unsigned i=0;i<3;++i) {
            const auto [line,inserted]=edges.try_emplace(
                std::minmax(face.v[i],face.v[(i+1)%3]),Edge{index,1u<<i,0});
            auto& first=line->second;
            if (++first.uses==1)
                visible[index]|=1u<<i;
            else if (first.uses==2 && piece.faces[first.face].material==face.material &&
                Dot(normals[first.face],normals[index])>.99985)
                visible[first.face]&=~first.bit;
            else
                visible[first.face]|=first.bit;
        }
    }
    return visible;
}
}
