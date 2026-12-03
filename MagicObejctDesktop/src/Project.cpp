#include "Language.hpp"

#include "Project.hpp"
#include "Assistant.hpp"
#include "Import.hpp"
#include "SketchUpSetup.hpp"

#include <commdlg.h>
#include <objbase.h>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <type_traits>

namespace claro {
namespace fs=std::filesystem;
namespace {

constexpr char Signature[]="MagicOb/v4";
constexpr std::uint32_t Limit=50'000'000;

class Archive {
    std::istream* input=nullptr;
    std::ostream* output=nullptr;
    std::uint64_t remaining=0;

public:
    Archive(std::istream& stream,std::uint64_t bytes) : input(&stream),remaining(bytes) {}
    Archive(std::ostream& stream) : output(&stream) {}
    bool Reading() const { return input!=nullptr; }
    bool preserveNormals=true;

    static void Invalid() { throw std::runtime_error("Projeto MagicObejct inválido, incompleto ou de versão incompatível."); }

    void Bytes(void* data,std::size_t size)
    {
        if (input) {
            if (size>remaining || !input->read(static_cast<char*>(data),size)) Invalid();
            remaining-=size;
        } else if (!output->write(static_cast<const char*>(data),size)) {
            throw std::runtime_error("Não foi possível gravar o projeto.");
        }
    }

    template<class T> void Value(T& value)
    {
        static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T,bool>);
        Bytes(&value,sizeof(value));
        if constexpr (std::is_floating_point_v<T>)
            if (!std::isfinite(value)) Invalid();
    }
    void Value(bool& value)
    {
        unsigned char flag=value;
        Value(flag);
        if (flag>1) Invalid();
        if (Reading()) value=flag!=0;
    }

    template<class T> void Values(T& list,std::uint32_t limit=Limit)
    {
        if (list.size()>limit) Invalid();
        auto n=static_cast<std::uint32_t>(list.size());
        Value(n);
        if (n>limit || (Reading() && n>remaining)) Invalid();
        if (Reading()) list.resize(n);
        using Item=typename T::value_type;
        if constexpr (std::is_same_v<Item,char>) {
            if (n) Bytes(list.data(),n);
        } else {
            for (auto& item : list) Value(item);
        }
    }
    void Value(std::string& value) { Values(value,262'144); }
    void Value(std::wstring& value)
    {
        auto utf8=Reading() ? std::string{} : magic::Utf8(value);
        Value(utf8);
        if (Reading()) value=magic::FromUtf8(utf8);
    }
    void Value(fs::path& path)
    {
        auto value=path.wstring();
        Value(value);
        if (Reading()) path=fs::path(value);
    }
    template<class T> void Optional(std::optional<T>& item)
    {
        auto present=item.has_value();
        Value(present);
        if (Reading()) {
            if (present) item.emplace();
            else item.reset();
        }
        if (item) Value(*item);
    }
    void Value(Vec3& v) { Value(v.x); Value(v.y); Value(v.z); }
    void Value(Point2& p) { Value(p.x); Value(p.y); }
    void Value(Bounds& bounds) { Value(bounds.low); Value(bounds.high); }
    void Value(Line& line)
    {
        Value(line.a); Value(line.b); Value(line.group); Value(line.rgb);
        Value(line.decoration); Value(line.annotation); Value(line.filled);
    }
    void Value(Triangle& face)
    {
        for (auto& index : face.v) Value(index);
        Value(face.material);
        for (auto& corner : face.uv) Value(corner);
        Value(face.mapped);
        if (preserveNormals)
            for (auto& normal:face.normals) Value(normal);
    }
    void Value(Piece& piece)
    {
        Value(piece.sourceObject);
        Values(piece.vertices);
        Values(piece.faces);
        if (Reading())
            for (const auto& face : piece.faces)
                for (const auto index : face.v)
                    if (index>=piece.vertices.size()) Invalid();
    }
    template<class T> void Value(std::vector<T>& list) { Values(list); }

    void Image(Surface& surface,bool embedded)
    {
        Value(surface.r); Value(surface.g); Value(surface.b); Value(surface.name); Value(surface.projectIndex);
        Value(surface.width); Value(surface.height); Value(surface.textureMask); Value(surface.textured);
        Value(surface.picture); Value(surface.externalTexture);
        if (embedded) {
            Values(surface.png,256'000'000);
            if (Reading() && !surface.png.empty()) {
                auto image=DecodeProjectImage(surface.png);
                if (image.preview.empty()) Invalid();
                surface.preview=std::move(image.preview);
                surface.previewWidth=image.previewWidth;
                surface.previewHeight=image.previewHeight;
                surface.mipmaps=std::move(image.mipmaps);
            }
        }
    }

    void Settings(ProjectSettings& s,bool extended=true)
    {
        Value(s.source); Value(s.textureFolder); Value(s.embedded); Value(s.silhouette); Value(s.clean);
        Value(s.refined); Value(s.proportional); Value(s.detail); Value(s.unit); Value(s.displayUnit);
        Value(s.dimensions); Value(s.azimuth); Value(s.elevation); Value(s.isometric);
        if (s.detail<0 || s.detail>90 || s.unit<0 || s.unit>5 || s.displayUnit<0 || s.displayUnit>2 ||
            s.dimensions.x<=0 || s.dimensions.y<=0 || s.dimensions.z<=0 || std::abs(s.azimuth)>360 ||
            std::abs(s.elevation)>90) Invalid();
        auto xy=static_cast<int>(s.alignment.xy), z=static_cast<int>(s.alignment.z);
        Value(xy); Value(z);
        if (xy<0 || xy>2 || z<0 || z>3) Invalid();
        s.alignment.xy=static_cast<OriginAlignment::Horizontal>(xy);
        s.alignment.z=static_cast<OriginAlignment::Vertical>(z);
        Optional(s.alignment.vertex);
        for (auto& at : s.alignment.fraction) {
            Optional(at);
            if (at && (*at<0 || *at>1)) Invalid();
        }
        Optional(s.region);
        Value(s.name);
        Value(s.author.name); Value(s.author.email); Value(s.author.phone);
        Value(s.author.region); Value(s.author.website); Value(s.author.productLink);
        if (extended) { Value(s.author.description); Value(s.author.keywords); }
        Image(s.author.logo,true);
        Image(s.reference,true);
        Value(s.drawingGroup);
        auto exchange=[&](auto& list, unsigned limit, auto entry) {
            auto count=static_cast<unsigned>(list.size());
            Value(count);
            if (count>limit) Invalid();
            if (Reading()) {
                while (count--) {
                    typename std::decay_t<decltype(list)>::key_type key{};
                    typename std::decay_t<decltype(list)>::mapped_type data{};
                    entry(key,data);
                    if (!list.emplace(key,std::move(data)).second) Invalid();
                }
            } else {
                for (auto& [key,data] : list) {
                    auto copy=key;
                    entry(copy,data);
                }
            }
        };
        const auto key=[&](std::pair<int,Symbol>& k) {
            auto i=static_cast<int>(k.second);
            Value(k.first); Value(i);
            if (k.first<0 || k.first>3 || i<0 || i>3) Invalid();
            k.second=static_cast<Symbol>(i);
        };
        exchange(s.drawings,16,[&](auto& k,auto& history) { key(k); Values(history,4000); });
        exchange(s.coverage,12,[&](auto& k,auto& coverage) {
            key(k); Value(coverage.first); Values(coverage.second);
        });
        exchange(s.hatchSeeds,1'000'000,[&](auto& id,auto& seed) { Value(id); Value(seed); });
    }

    void Pbr(ProjectSettings& settings)
    {
        auto count=static_cast<unsigned>(settings.pbrEdits.size());
        Value(count);
        if (count>100'000) Invalid();
        const auto transfer=[&](int key,MaterialPbrEdit& edit) {
            Value(edit.roughness); Value(edit.normalStrength); Value(edit.bump);
            if (edit.roughness< -1 || edit.roughness>100 || edit.normalStrength<0 || edit.normalStrength>200)
                Invalid();
            Image(edit.source.baseColor,true); Image(edit.source.normal,true);
            Image(edit.source.roughness,true); Image(edit.source.metallic,true);
            for (auto& name:settings.pbrNames[key]) Value(name);
        };
        if (Reading()) {
            while (count--) {
                int key{};
                Value(key);
                const auto [entry,inserted]=settings.pbrEdits.try_emplace(key);
                if (!inserted) Invalid();
                transfer(key,entry->second);
            }
        } else {
            for (auto& [id,edit]:settings.pbrEdits) {
                auto key=id;
                Value(key);
                transfer(key,edit);
            }
        }
    }

    void Mesh(Model& model,bool embedded)
    {
        Value(model.sourceUnit); Value(model.sourceFormat); Value(model.sourceExtension);
        Optional(model.sourceMetersPerUnit);
        Values(model.pieces,500'000);
        Values(model.hotspots);
        auto n=static_cast<unsigned>(model.colors.size());
        Value(n);
        if (n>100'000) Invalid();
        if (Reading()) {
            while (n--) {
                int key{};
                Value(key);
                if (model.colors.count(key)) Invalid();
                Image(model.colors[key],embedded);
            }
        } else {
            for (auto& [key,surface] : model.colors) {
                auto id=key;
                Value(id); Image(surface,embedded);
            }
        }
    }
};

void RestoreLinked(const ProjectSettings& settings,Model& model)
{
    std::error_code error;
    if (!fs::is_regular_file(settings.source,error))
        throw std::runtime_error("O arquivo de origem vinculado está ausente: "+magic::Utf8(settings.source.wstring()));
    RequireSketchUpReader(settings.source);
    const auto original=ImportModel(settings.source);
    for (auto& [key,material] : model.colors) {
        if (!material.textured) continue;
        Surface texture;
        if (!material.externalTexture.empty()) {
            const auto path=fs::u8path(material.externalTexture);
            for (const auto& folder : {settings.source.parent_path(),settings.textureFolder}) {
                if (folder.empty() || !fs::is_regular_file(folder/path,error)) continue;
                texture=ReadTexture(folder/path);
                if (!texture.preview.empty()) break;
            }
        }
        if (texture.preview.empty()) {
            const auto found=original.colors.find(key);
            if (found!=original.colors.end() && found->second.externalTexture==material.externalTexture)
                texture=found->second;
        }
        if (!texture.preview.empty()) {
            material.png=std::move(texture.png);
            material.preview=std::move(texture.preview);
            material.mipmaps=std::move(texture.mipmaps);
            material.previewWidth=texture.previewWidth;
            material.previewHeight=texture.previewHeight;
        } else {
            material.textured=false;
        }
    }
    if (!settings.textureFolder.empty()) SupplyTextures(model,settings.textureFolder);
}
}

std::optional<fs::path> AskProjectPath(HWND owner,bool save,const fs::path& suggested)
{
    std::wstring path(32768,L'\0');
    const auto name=suggested.wstring();
    if (name.size()<path.size()) std::copy(name.begin(),name.end(),path.begin());
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=owner;
    dialog.lpstrTitle=save ? desktop::Tr(L"Salvar projeto MagicObejct") : desktop::Tr(L"Abrir projeto MagicObejct");
    dialog.lpstrFilter=L"Projeto MagicObejct (*.magicob)\0*.magicob\0";
    dialog.lpstrFile=path.data();
    dialog.nMaxFile=static_cast<DWORD>(path.size());
    dialog.lpstrDefExt=L"magicob";
    dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|
        (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog))) return std::nullopt;
    return fs::path(path.c_str());
}

void WriteProject(const ProjectSettings& settings,const Model& model)
{
    GUID id{};
    wchar_t uuid[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,uuid,40))
        throw std::runtime_error("Não foi possível preparar o arquivo temporário do projeto.");
    const auto temp=settings.file.parent_path()/uuid;
    struct Cleanup {
        fs::path file;
        ~Cleanup() { std::error_code error; fs::remove(file,error); }
    } cleanup{temp};
    std::ofstream stream(temp,std::ios::binary);
    Archive archive(stream);
    auto signature=std::string(settings.pbrEdits.empty() ? "MagicOb/v3" : Signature);
    auto copy=settings;
    archive.Value(signature);
    archive.Settings(copy);
    // The write archive only reads model values.
    archive.Mesh(const_cast<Model&>(model),settings.embedded);
    if (signature==Signature) archive.Pbr(copy);
    stream.close();
    if (!stream || !MoveFileExW(temp.c_str(),settings.file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Não foi possível concluir a gravação do projeto.");
}

ImportedSource ReadProject(const fs::path& file)
{
    std::ifstream stream(file,std::ios::binary);
    Archive archive(stream,fs::file_size(file));
    std::string signature;
    archive.Value(signature);
    if (signature!=Signature && signature!="MagicOb/v3" && signature!="MagicOb/v2" && signature!="MagicOb/v1") Archive::Invalid();
    auto settings=std::make_shared<ProjectSettings>();
    settings->file=file;
    archive.preserveNormals=signature==Signature || signature=="MagicOb/v3";
    archive.Settings(*settings,signature!="MagicOb/v1");
    Model model;
    archive.Mesh(model,settings->embedded);
    if (signature==Signature) archive.Pbr(*settings);
    if (model.pieces.empty() || !Count(model.pieces) || stream.peek()!=std::char_traits<char>::eof()) Archive::Invalid();
    if (!settings->embedded) RestoreLinked(*settings,model);
    return {settings->source.empty() ? file : settings->source,std::move(model),std::move(settings)};
}

}

