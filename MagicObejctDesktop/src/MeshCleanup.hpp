#pragma once
#include "Mesh.hpp"

namespace magic {
claro::Piece CleanMesh(const claro::Piece& piece);
std::vector<unsigned char> StructuralEdges(const claro::Piece& piece);
}
