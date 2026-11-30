#include "Glb.hpp"
#include "SceneTextures.hpp"
#include "Import.hpp"

#include <assimp/Exporter.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/scene.h>
#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <tuple>

namespace magic {
namespace {

using claro::Piece;
using claro::Surface;
using claro::Vec3;

Surface PackMetallicRoughness(const TwinmotionMaps& maps)
{
    const auto& rough=maps.roughness;
    const auto& metal=maps.metallic;
    const auto width=std::max(rough.previewWidth,metal.previewWidth);
    const auto height=std::max(rough.previewHeight,metal.previewHeight);
    Surface packed;
    if (!width || !height) return packed;
    claro::Canvas image(width,height);
    const auto channel=[&](const Surface& map,int x,int y,std::uint32_t fallback) {
        if (map.preview.empty()) return fallback;
        const int mx=x*map.previewWidth/width,my=y*map.previewHeight/height;
        return (map.preview[std::size_t(my)*map.previewWidth+mx]>>16)&255;
    };
    for(int y=0;y<height;++y)
        for(int x=0;x<width;++x)
            image.pixels[std::size_t(y)*width+x]=0xffff0000u|(channel(rough,x,y,204)<<8)|channel(metal,x,y,0);
    packed.png=claro::EncodeReferenceCanvas(image);
    if (packed.png.empty()) throw std::runtime_error("Falha ao empacotar rugosidade e metalicidade.");
    return packed;
}

float Linear(double c)
{
    c = std::clamp(c, 0., 1.);
    return float(c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4));
}

aiVector3D Convert(Vec3 point)
{
    const aiVector3D value(float(point.x), float(point.z), float(-point.y));
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
        throw std::runtime_error("O modelo tem coordenadas fora do intervalo do GLB.");
    return value;
}

std::unique_ptr<aiTexture> Embedded(const Surface& surface)
{
    auto texture = std::make_unique<aiTexture>();
    texture->mWidth = static_cast<unsigned>(surface.png.size());
    texture->mHeight = 0;
    std::strcpy(texture->achFormatHint, "png");
    texture->pcData = new aiTexel[(surface.png.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)]{};
    std::memcpy(texture->pcData, surface.png.data(), surface.png.size());
    return texture;
}

struct SceneData {
    aiScene scene;
    const std::map<int, Surface>& surfaces;
    const bool fbx;
    const bool doubleSided;
    const std::map<int,TwinmotionMaps>* pbr;
    std::string textureFolder, textureTag;
    std::map<std::pair<int, bool>, unsigned> materialIndices;
    std::vector<std::unique_ptr<aiMaterial>> materials;
    std::vector<std::unique_ptr<aiTexture>> textures;
    std::vector<std::unique_ptr<aiMesh>> meshes;
    std::vector<std::unique_ptr<aiNode>> nodes;

    SceneData(const std::map<int, Surface>& colors,bool exportFbx,bool twoSided,std::string folder,std::string tag,
        const std::map<int,TwinmotionMaps>* maps) :
        surfaces(colors),fbx(exportFbx),doubleSided(twoSided),pbr(maps),textureFolder(std::move(folder)),textureTag(std::move(tag))
    {
        scene.mRootNode = new aiNode("MagicObejct");
    }

    unsigned Material(int id, bool mapped)
    {
        static const Surface fallback;
        const auto found = surfaces.find(id);
        const auto& source = found != surfaces.end() ? found->second : fallback;
        const auto extra=pbr ? pbr->find(id) : std::map<int,TwinmotionMaps>::const_iterator{};
        const bool hasExtra=pbr && extra!=pbr->end();
        const bool pbrMapped=mapped && hasExtra;
        const auto& surface=pbrMapped && !extra->second.baseColor.png.empty() ? extra->second.baseColor : source;
        const bool textured = mapped && !surface.png.empty();
        const auto [key, inserted] = materialIndices.try_emplace({id,pbrMapped || textured}, static_cast<unsigned>(materials.size()));
        if (!inserted)
            return key->second;

        auto material = std::make_unique<aiMaterial>();
        const auto label=hasExtra && extra->second.foliage ? L"Folhas_"+std::to_wstring(id)+L"_"+source.name : source.name;
        const aiString name(std::filesystem::path(label).u8string());
        if (name.length)
            material->AddProperty(&name, AI_MATKEY_NAME);
        const aiColor4D color = textured ? aiColor4D(1, 1, 1, 1) :
            aiColor4D(Linear(surface.r), Linear(surface.g), Linear(surface.b), 1);
        material->AddProperty(&color, 1, AI_MATKEY_BASE_COLOR);
        const aiColor3D diffuse(float(surface.r),float(surface.g),float(surface.b));
        material->AddProperty(&diffuse,1,AI_MATKEY_COLOR_DIFFUSE);
        const bool hasMR=pbrMapped && (!extra->second.roughness.preview.empty() || !extra->second.metallic.preview.empty());
        const auto* uniformRoughness=hasExtra && extra->second.roughness.preview.size()==1
            ? &extra->second.roughness.preview.front() : nullptr;
        const float metalness=hasMR ? 1.f : 0.f;
        const float roughness=hasMR ? 1.f : uniformRoughness ? ((*uniformRoughness>>16)&255)/255.f : .8f;
        const int twoSided = doubleSided || (hasExtra && extra->second.foliage);
        material->AddProperty(&metalness, 1, AI_MATKEY_METALLIC_FACTOR);
        material->AddProperty(&roughness, 1, AI_MATKEY_ROUGHNESS_FACTOR);
        material->AddProperty(&twoSided, 1, AI_MATKEY_TWOSIDED);
        if (textured) {
            const aiString location("*" + std::to_string(textures.size()));
            auto texture=Embedded(surface);
            if (fbx)
                texture->mFilename.Set(textureFolder+"/"+textureTag+"-"+std::to_string(textures.size())+".png");
            textures.push_back(std::move(texture));
            if (fbx)
                material->AddProperty(&location, AI_MATKEY_TEXTURE(aiTextureType_DIFFUSE, 0));
            else
                material->AddProperty(&location, AI_MATKEY_TEXTURE(aiTextureType_BASE_COLOR, 0));
            const int wrapU = surface.textureMask & 128 ? aiTextureMapMode_Mirror : aiTextureMapMode_Wrap;
            const int wrapV = surface.textureMask & 256 ? aiTextureMapMode_Mirror : aiTextureMapMode_Wrap;
            material->AddProperty(&wrapU, 1, AI_MATKEY_MAPPINGMODE_U(aiTextureType_BASE_COLOR, 0));
            material->AddProperty(&wrapV, 1, AI_MATKEY_MAPPINGMODE_V(aiTextureType_BASE_COLOR, 0));
            if (surface.textureMask & 1) {
                const aiString mode("MASK");
                const float cutoff = .5f;
                material->AddProperty(&mode, AI_MATKEY_GLTF_ALPHAMODE);
                material->AddProperty(&cutoff, 1, AI_MATKEY_GLTF_ALPHACUTOFF);
            }
        }
        if (pbrMapped) {
            const auto add=[&](const Surface& image,aiTextureType type) {
                if (image.png.empty()) return;
                const aiString location("*"+std::to_string(textures.size()));
                textures.push_back(Embedded(image));
                material->AddProperty(&location,AI_MATKEY_TEXTURE(type,0));
            };
            add(extra->second.normal,aiTextureType_NORMALS);
            if (hasMR) add(PackMetallicRoughness(extra->second),aiTextureType_DIFFUSE_ROUGHNESS);
        }
        materials.push_back(std::move(material));
        return key->second;
    }

    void AddPiece(const Piece& piece, std::size_t index)
    {
        std::map<std::pair<int, bool>, std::vector<const claro::Triangle*>> groups;
        for (const auto& face : piece.faces)
            groups[{face.material, face.mapped}].push_back(&face);
        if (groups.empty())
            return;

        auto node = std::make_unique<aiNode>("Piece " + std::to_string(index + 1));
        node->mParent = scene.mRootNode;
        node->mNumMeshes = static_cast<unsigned>(groups.size());
        node->mMeshes = new unsigned[node->mNumMeshes];
        unsigned slot = 0;
        for (const auto& [group, faces] : groups) {
            auto mesh = std::make_unique<aiMesh>();
            mesh->mMaterialIndex = Material(group.first, group.second);
            mesh->mPrimitiveTypes = aiPrimitiveType_TRIANGLE;
            mesh->mNumFaces = static_cast<unsigned>(faces.size());
            mesh->mFaces = new aiFace[mesh->mNumFaces];

            // Keep UV seams and use imported corner normals in GLB when available.
            using Corner = std::tuple<unsigned, float, float, float, float, float>;
            std::map<Corner, unsigned> indices;
            std::vector<aiVector3D> vertices, normals, uv;
            for (unsigned i = 0; i < mesh->mNumFaces; ++i) {
                const auto& face = *faces[i];
                const auto a = piece.vertices.at(face.v[0]);
                const auto b = piece.vertices.at(face.v[1]);
                const auto c = piece.vertices.at(face.v[2]);
                const auto normal = Convert(claro::Unit(claro::Cross(claro::operator-(b, a), claro::operator-(c, a))));
                const auto geometricNormal=normal.SquareLength()>0 ? normal : aiVector3D(0,1,0);
                auto& out = mesh->mFaces[i];
                out.mNumIndices = 3;
                out.mIndices = new unsigned[3];
                for (unsigned j = 0; j < 3; ++j) {
                    auto direction=geometricNormal;
                    if (!fbx && face.normals[j]) {
                        const auto authored=Convert(claro::UnpackNormal(face.normals[j]));
                        if (authored*geometricNormal>0.f) direction=authored;
                    }
                    const auto coord = group.second ? face.uv[j] : claro::Point2{};
                    const float u = float(coord.x), v = float(coord.y);
                    if (!std::isfinite(u) || !std::isfinite(v))
                        throw std::runtime_error("O modelo tem coordenadas UV invÃ¡lidas.");
                    const auto [entry, inserted] = indices.try_emplace(
                        Corner{face.v[j], u, v, direction.x, direction.y, direction.z},
                        static_cast<unsigned>(vertices.size()));
                    if (inserted) {
                        vertices.push_back(Convert(piece.vertices.at(face.v[j])*(fbx ? 100. : 1.)));
                        normals.push_back(direction);
                        if (group.second)
                            uv.emplace_back(u, v, 0.f);
                    }
                    out.mIndices[j] = entry->second;
                }
            }
            mesh->mNumVertices = static_cast<unsigned>(vertices.size());
            mesh->mVertices = new aiVector3D[vertices.size()];
            mesh->mNormals = new aiVector3D[normals.size()];
            std::copy(vertices.begin(), vertices.end(), mesh->mVertices);
            std::copy(normals.begin(), normals.end(), mesh->mNormals);
            if (group.second) {
                mesh->mTextureCoords[0] = new aiVector3D[uv.size()];
                mesh->mNumUVComponents[0] = 2;
                std::copy(uv.begin(), uv.end(), mesh->mTextureCoords[0]);
            }
            node->mMeshes[slot++] = static_cast<unsigned>(meshes.size());
            meshes.push_back(std::move(mesh));
        }
        nodes.push_back(std::move(node));
    }

    template<class T>
    static void Transfer(std::vector<std::unique_ptr<T>>& from, unsigned& count, T**& to)
    {
        if (from.empty())
            return;
        to = new T*[from.size()];
        count = static_cast<unsigned>(from.size());
        for (unsigned i = 0; i < count; ++i)
            to[i] = from[i].release();
    }

    void Finalize()
    {
        if (meshes.empty())
            throw std::runtime_error("O modelo nÃ£o contÃ©m triÃ¢ngulos para salvar.");
        Transfer(meshes, scene.mNumMeshes, scene.mMeshes);
        Transfer(materials, scene.mNumMaterials, scene.mMaterials);
        Transfer(textures, scene.mNumTextures, scene.mTextures);
        Transfer(nodes, scene.mRootNode->mNumChildren, scene.mRootNode->mChildren);
    }
};

}

static std::size_t SaveMesh(const std::filesystem::path& destination,const std::vector<Piece>& pieces,
    const std::map<int,Surface>& surfaces,bool fbx,bool twoSided=true,const std::map<int,TwinmotionMaps>* maps=nullptr)
{
    GUID id{};
    wchar_t token[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, token, 40))
        throw std::runtime_error("NÃ£o foi possÃ­vel preparar o arquivo temporÃ¡rio.");
    const auto tag=std::filesystem::path(std::wstring(token+1,36)).u8string();
    const auto assets=destination.stem().wstring()+L".fbm";
    SceneData data(surfaces,fbx,twoSided,std::filesystem::path(assets).u8string(),tag,maps);
    for (std::size_t i = 0; i < pieces.size(); ++i)
        data.AddPiece(pieces[i], i);
    data.Finalize();

    Assimp::Exporter exporter;
    const auto* blob = exporter.ExportToBlob(&data.scene,fbx ? "fbx" : "glb2");
    if (!blob || !blob->size || blob->next)
        throw std::runtime_error(std::string(fbx ? "NÃ£o foi possÃ­vel gerar o FBX. " : "NÃ£o foi possÃ­vel gerar o GLB. ") + exporter.GetErrorString());
    if (destination.empty()) return blob->size;
    const auto staging = destination.parent_path() / (std::wstring(L"MagicObejct-") + token + L".tmp");
    struct Cleanup {
        const std::filesystem::path& file;
        ~Cleanup() { DeleteFileW(file.c_str()); }
    } cleanup{staging};
    std::ofstream stream(staging, std::ios::binary | std::ios::trunc);
    stream.write(static_cast<const char*>(blob->data), static_cast<std::streamsize>(blob->size));
    stream.close();
    if (!stream)
        throw std::runtime_error("NÃ£o foi possÃ­vel gravar o modelo temporÃ¡rio.");
    std::vector<std::filesystem::path> written;
    written.reserve(data.scene.mNumTextures);
    const auto directory=destination.parent_path()/assets;
    bool created=false;
    try {
        if (fbx && data.scene.mNumTextures) {
            created=std::filesystem::create_directory(directory);
            for (unsigned i=0;i<data.scene.mNumTextures;++i) {
                const auto& texture=*data.scene.mTextures[i];
                const auto path=directory/std::filesystem::u8path(texture.mFilename.C_Str()).filename();
                written.push_back(path);
                std::ofstream png(path,std::ios::binary);
                png.write(reinterpret_cast<const char*>(texture.pcData),texture.mWidth);
                png.close();
                if (!png)
                    throw std::runtime_error("NÃ£o foi possÃ­vel salvar as texturas na pasta .fbm.");
            }
        }
        if (!MoveFileExW(staging.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("NÃ£o foi possÃ­vel gravar no destino. Confira o acesso Ã  pasta e feche o arquivo se estiver aberto.");
    } catch (...) {
        std::error_code ignored;
        for (const auto& path : written)
            std::filesystem::remove(path,ignored);
        if (created)
            std::filesystem::remove(directory,ignored);
        throw;
    }
    return blob->size;
}

std::size_t ExportTwinmotionGlb(const std::filesystem::path& destination,const std::vector<Piece>& pieces,
    const std::map<int,Surface>& surfaces,bool twoSided,const std::map<int,TwinmotionMaps>& maps,
    const std::set<unsigned>& groups,bool separateMaps)
{
    if (groups.empty() && !separateMaps)
        return SaveMesh(destination,pieces,surfaces,false,twoSided,&maps);
    auto colors=surfaces;
    auto overrides=maps;
    auto remapped=groups.empty() ? std::vector<Piece>{} : pieces;
    std::map<int,int> leafMaterials;
    int next=-1;
    for (auto& piece : remapped) {
        if (!groups.count(piece.sourceObject)) continue;
        for (auto& face : piece.faces) {
            const auto [entry,inserted]=leafMaterials.try_emplace(face.material,0);
            if (inserted) {
                while (colors.count(next) || overrides.count(next)) --next;
                entry->second=next--;
                if (auto found=surfaces.find(face.material); found!=surfaces.end())
                    colors[entry->second]=found->second;
                if (auto found=maps.find(face.material); found!=maps.end())
                    overrides[entry->second]=found->second;
                overrides[entry->second].foliage=true;
            }
            face.material=entry->second;
        }
    }
    const auto& mesh=groups.empty() ? pieces : remapped;
    const auto bytes=SaveMesh(destination,mesh,colors,false,twoSided,&overrides);
    if (separateMaps && !destination.empty()) {
        const auto& file=destination;
        const auto folder=file.parent_path()/(file.stem().wstring()+L"-Mapas");
        std::filesystem::create_directory(folder);
        const auto textures=magic::CollectSceneTextures(mesh,colors);
        bool complete=magic::WriteSceneTextures(folder,textures)==textures.size();
        std::set<int> used;
        for (const auto& piece : mesh)
            for (const auto& face : piece.faces)
                if (face.mapped) used.insert(face.material);
        for (const auto& [key,maps] : overrides) {
            if (!used.count(key)) continue;
            auto material=folder/(L"Material-"+std::to_wstring(key));
            for (const auto& item : {std::pair{&maps.baseColor,L"BaseColor"}, {&maps.normal,L"Normal"},
                     {&maps.roughness,L"Roughness"},{&maps.metallic,L"Metallic"}}) {
                if (item.first->png.empty()) continue;
                const auto subfolder=material/item.second;
                std::filesystem::create_directories(subfolder);
                if (magic::WriteSceneTextures(subfolder,{item.first})!=1) complete=false;
            }
        }
        if (!complete) throw std::runtime_error("GLB salvo. Algumas texturas nÃ£o foram gravadas.");
    }
    return bytes;
}

void SaveGlb(const std::filesystem::path& destination,const std::vector<Piece>& pieces,
    const std::map<int,Surface>& surfaces)
{
    SaveMesh(destination,pieces,surfaces,false);
}

void SaveFbx(const std::filesystem::path& destination,const std::vector<Piece>& pieces,
    const std::map<int,Surface>& surfaces)
{
    SaveMesh(destination,pieces,surfaces,true);
}

}

