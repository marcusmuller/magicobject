#include "Language.hpp"
#include "Import.hpp"

#include <assimp/DefaultIOSystem.h>
#include <assimp/Importer.hpp>
#include <assimp/ZipArchiveIOSystem.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <commdlg.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <rapidjson/document.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>
#include <sstream>
#include <iterator>
#include <set>

namespace claro {
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

namespace {

constexpr auto MaxBytes = std::size_t(256) * 1024 * 1024;
constexpr wchar_t ModelFilter[] = L"Modelos 3D\0*.skp;*.dae;*.zip;*.fbx;*.glb;*.gltf;*.obj;*.stl;*.blend;*.rfa\0";

std::string Lower(std::string value)
{
    for (auto& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

std::string Utf8Path(const fs::path& path)
{
    const auto bytes = path.generic_u8string();
    return std::string(bytes.begin(), bytes.end());
}

class ModelDirectoryIO : public Assimp::DefaultIOSystem {
    fs::path root;
    bool obj;

    std::string Resolve(const char* filename) const
    {
        if (!filename || !*filename) return {};
        auto path = fs::u8path(filename);
        if (path.has_root_name() && !path.is_absolute()) return {};
        std::error_code error;
        if (!path.is_absolute()) path = root / path;
        path = fs::weakly_canonical(path, error);
        if (error) return {};
        const auto regularIn=[&](const fs::path& folder,const fs::path& file) -> std::string {
            const auto relative=file.lexically_relative(folder);
            if (relative.empty() || *relative.begin()==L"..") return {};
            std::error_code pathError;
            const auto length=fs::file_size(file,pathError);
            return !pathError && length<=MaxBytes ? Utf8Path(file) : std::string{};
        };
        if (auto original=regularIn(root,path);!original.empty()) return original;
        if (!obj || Lower(Utf8Path(path.extension()))!=".mtl" || root.parent_path()==root) return {};
        // Some OBJ exports put the MTL in the matlib folder next to export.
        for (const auto& folder : {root/L"matlib",root.parent_path()/L"matlib"}) {
            auto library=fs::weakly_canonical(folder,error);
            if (error || library!=folder) continue;
            auto candidate=fs::weakly_canonical(library/path.filename(),error);
            if (!error) {
                if (auto found=regularIn(library,candidate);!found.empty()) return found;
            }
        }
        return {};
    }

public:
    explicit ModelDirectoryIO(fs::path folder,bool isObj) : root(fs::canonical(folder)),obj(isObj) {}

    bool Exists(const char* filename) const override { return !Resolve(filename).empty(); }

    Assimp::IOStream* Open(const char* filename, const char* mode) override
    {
        if (!mode || (std::string_view(mode) != "rb" && std::string_view(mode) != "r")) return nullptr;
        auto path = Resolve(filename);
        if (path.empty() && filename && std::string_view(filename).find('%') != std::string_view::npos) {
            std::string encoded(filename);
            std::string decoded(encoded.size() + 1, '\0');
            DWORD length = static_cast<DWORD>(decoded.size());
            if (SUCCEEDED(UrlUnescapeA(encoded.data(), decoded.data(), &length, 0)) &&
                    std::string_view(decoded.data(), length).find('\0') == std::string_view::npos)
                path = Resolve(decoded.c_str());
        }
        return path.empty() ? nullptr : DefaultIOSystem::Open(path.c_str(), mode);
    }
};

fs::path FindBlender()
{
    const auto locate = [](const wchar_t* folder) {
        std::error_code error;
        const auto* path = _wgetenv(folder);
        if (!path || !*path) return fs::path{};
        const auto root = fs::path(path) / L"Blender Foundation";
        fs::path best;
        int version = 0;
        for (fs::directory_iterator item(root, error), end; !error && item != end; item.increment(error)) {
            const auto candidate = item->path() / L"blender.exe";
            int major = 0, minor = 0;
            if (swscanf_s(item->path().filename().c_str(), L"Blender %d.%d", &major, &minor) != 2 ||
                    major < 4 || major > 99 || minor < 0 || minor > 99)
                continue;
            std::error_code check;
            if (major * 100 + minor > version && fs::is_regular_file(candidate, check)) {
                best = candidate;
                version = major * 100 + minor;
            }
        }
        return best;
    };
    if (const auto* custom = _wgetenv(L"MAGICOBEJCT_BLENDER")) {
        const fs::path path(custom);
        if (path.is_absolute() && fs::is_regular_file(path)) return path;
    }
    auto installed = locate(L"ProgramFiles");
    return installed.empty() ? locate(L"ProgramW6432") : installed;
}

Model ImportBlend(const fs::path& path)
{
    const auto blender = FindBlender();
    if (blender.empty())
        throw std::runtime_error("Instale o Blender 4 ou posterior para importar .blend. Para uma instalação portátil, defina MAGICOBEJCT_BLENDER com o caminho completo de blender.exe.");
    GUID id{};
    wchar_t suffix[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,suffix,40))
        throw std::runtime_error("Não foi possível preparar a importação do Blender.");
    const auto temp = fs::temp_directory_path() / (std::wstring(L"MagicObejct-Blend-") + suffix);
    if (!fs::create_directory(temp))
        throw std::runtime_error("Não foi possível criar a pasta temporária do Blender.");
    struct Cleanup {
        fs::path folder;
        ~Cleanup() { std::error_code ignored; fs::remove_all(folder,ignored); }
    } cleanup{temp};
    const auto output = temp / L"model.glb";
    const auto script = temp / L"export.py";
    std::ofstream python(script);
    python << R"PY(import bpy, json, re, sys
from pathlib import Path

source = Path(bpy.data.filepath).parent
formats = {'.png', '.jpg', '.jpeg', '.webp', '.bmp', '.tif', '.tiff', '.tga'}
def key(name):
    return re.sub(r'[^a-z0-9]', '', name.casefold())

local_names = ('textures', 'texture', 'maps', 'texturas')
layers = []
for parent in (source, source.parent, source.parent.parent):
    folders = [parent / name for name in local_names]
    if parent == source:
        folders.insert(0, source)
    textures = {}
    for folder in folders:
        if folder.is_dir():
            for candidate in folder.iterdir():
                if candidate.suffix.lower() in formats and candidate.is_file():
                    textures.setdefault(key(candidate.stem), set()).add(candidate.resolve())
    layers.append(textures)

def unique(query):
    for textures in layers:
        files = {file for name, candidates in textures.items() if query(name) for file in candidates}
        if files:
            return next(iter(files)) if len(files) == 1 else None
    return None

def color_key(name):
    return re.sub(r'(basecolou?r|diffuse|albedo|colou?r)$', '', name)

roles = {}
for material in bpy.data.materials:
    if material.node_tree:
        for link in material.node_tree.links:
            if (link.to_node.type == 'BSDF_PRINCIPLED' and link.to_socket.name == 'Base Color'
                    and link.from_node.type == 'TEX_IMAGE' and link.from_node.image):
                roles.setdefault(link.from_node.image, set()).add(material.name)

for image in bpy.data.images:
    if image.source != 'FILE' or image.packed_file or not image.filepath:
        continue
    original = Path(bpy.path.abspath(image.filepath, library=image.library))
    if original.is_file():
        continue
    stem = key(original.stem)
    found = unique(lambda name: name == stem)
    if not found and len(stem) >= 5:
        found = unique(lambda name: name.endswith(stem))
    materials = roles.get(image, set())
    if not found and len(stem) >= 4 and materials:
        found = unique(lambda name: color_key(name) == stem)
    if not found and len(materials) == 1:
        hint = key(next(iter(materials)))
        if len(hint) >= 4:
            found = unique(lambda name: color_key(name) != name and color_key(name).endswith(hint))
    if found:
        image.filepath = str(found)
        image.reload()

output = sys.argv[-1]
if bpy.ops.export_scene.gltf(filepath=output, export_format='GLB', export_apply=True,
        export_animations=False, export_cameras=False, export_lights=False) != {'FINISHED'}:
    raise RuntimeError('glTF export failed')
with open(output + '.scale', 'w', encoding='ascii') as metadata:
    units = bpy.context.scene.unit_settings
    metadata.write(str(units.scale_length if units.system != 'NONE' else 1.0))
bindings = {}
for image, materials in roles.items():
    if image.source != 'FILE' or image.packed_file or not image.filepath:
        continue
    path = Path(bpy.path.abspath(image.filepath, library=image.library))
    for material in materials:
        bindings[material] = {'name': path.name, 'resolved': str(path) if path.is_file() else ''}
with open(output + '.textures.json', 'w', encoding='utf-8') as metadata:
    json.dump(bindings, metadata, ensure_ascii=False)
)PY";
    python.close();
    if (!python) throw std::runtime_error("Não foi possível preparar a conversão do Blender.");
    std::wstring command = L"\"" + blender.wstring() + L"\" --background --factory-startup --disable-autoexec \"" +
        fs::absolute(path).wstring() + L"\" --python-exit-code 1 --python \"" + script.wstring() +
        L"\" -- \"" + output.wstring() + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(blender.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, temp.c_str(), &startup, &process))
        throw std::runtime_error("Não foi possível iniciar o Blender.");
    CloseHandle(process.hThread);
    struct CloseProcess { HANDLE handle; ~CloseProcess() { CloseHandle(handle); } } close{process.hProcess};
    if (WaitForSingleObject(process.hProcess, 300'000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 5000);
        throw std::runtime_error("O Blender excedeu o tempo de importação.");
    }
    DWORD result = 0;
    if (!GetExitCodeProcess(process.hProcess, &result) || result != 0 || !fs::is_regular_file(output))
        throw std::runtime_error("O Blender não conseguiu converter a cena. Verifique se a versão instalada abre este arquivo.");
    auto model = ImportModel(output);
    std::ifstream metadata(temp / L"model.glb.scale");
    double scale = 1.;
    if (metadata >> scale && std::isfinite(scale) && scale > 0. && scale != 1.)
        for (auto& piece : model.pieces)
            for (auto& point : piece.vertices)
                point = point * scale;
    std::ifstream bindings(temp / L"model.glb.textures.json", std::ios::binary);
    const std::string json{std::istreambuf_iterator<char>(bindings),{}};
    rapidjson::Document textures;
    textures.Parse(json.data(),json.size());
    if (textures.IsObject()) {
        for (auto& [id,surface] : model.colors) {
            if (!surface.png.empty() || surface.name.empty()) continue;
            const auto key = Utf8Path(fs::path(surface.name));
            const auto bound = textures.FindMember(key.c_str());
            if (bound==textures.MemberEnd() || !bound->value.IsObject()) continue;
            const auto& entry=bound->value;
            if (!entry.HasMember("name") || !entry["name"].IsString() || !entry.HasMember("resolved") ||
                    !entry["resolved"].IsString()) continue;
            if (const auto* filename=entry["resolved"].GetString(); *filename) {
                auto recovered=ReadTexture(fs::u8path(filename));
                surface.png=std::move(recovered.png);
                surface.preview=std::move(recovered.preview);
                surface.mipmaps=std::move(recovered.mipmaps);
                surface.previewWidth=recovered.previewWidth;
                surface.previewHeight=recovered.previewHeight;
                surface.textureMask=(surface.textureMask&~1)|(recovered.textureMask&1);
            }
            surface.textured=true;
            surface.externalTexture=entry["name"].GetString();
        }
    }
    model.sourceFormat = L"Blender";
    model.sourceExtension = path.extension().wstring();
    return model;
}

fs::path RunningRevitBridge()
{
    const auto* data = _wgetenv(L"LOCALAPPDATA");
    if (!data || !*data) return {};
    const auto base = fs::path(data) / L"MagicObejct" / L"Revit2026";
    std::error_code error;
    for (fs::directory_iterator item(base,error), end; !error && item!=end; item.increment(error)) {
        const auto name = item->path().filename().wstring();
        wchar_t* suffix = nullptr;
        const auto pid = wcstoul(name.c_str(), &suffix, 10);
        if (!pid || *suffix) continue;
        const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!process) continue;
        wchar_t executable[MAX_PATH]{};
        DWORD length = MAX_PATH;
        const bool revit = QueryFullProcessImageNameW(process,0,executable,&length) &&
            _wcsicmp(fs::path(executable).filename().c_str(),L"Revit.exe")==0;
        CloseHandle(process);
        std::error_code check;
        if (revit && fs::is_regular_file(item->path()/L"ready",check)) return item->path();
    }
    return {};
}

Model ImportRevitFamily(const fs::path& path)
{
    const auto bridge = RunningRevitBridge();
    if (bridge.empty())
        throw std::runtime_error("Para abrir RFA, instale o conector incluído na pasta Revit-2026 e deixe o Revit 2026 aberto. Se já estiver aberto, confira se o conector foi carregado.");
    GUID id{};
    wchar_t suffix[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,suffix,40))
        throw std::runtime_error("Não foi possível preparar a importação RFA.");
    const auto job = bridge / suffix;
    if (!fs::create_directory(job))
        throw std::runtime_error("Não foi possível preparar a pasta de importação RFA.");
    struct Cleanup {
        fs::path folder,request;
        ~Cleanup() {
            std::error_code ignored;
            fs::remove(request,ignored);
            fs::remove_all(folder,ignored);
        }
    } cleanup{job,bridge/(std::wstring(suffix)+L".request")};
    const auto pending = job / L"source.txt";
    std::ofstream input(pending,std::ios::binary);
    input << Utf8Path(fs::absolute(path));
    input.close();
    if (!input) throw std::runtime_error("Não foi possível enviar o caminho da família ao Revit.");
    fs::rename(pending,cleanup.request);
    const auto finished = job/L"finished";
    const auto deadline = GetTickCount64() + 180'000;
    while (!fs::exists(finished) && GetTickCount64() < deadline)
        Sleep(150);
    if (!fs::exists(finished))
        throw std::runtime_error("O Revit não respondeu a tempo. Feche eventuais caixas de diálogo e tente novamente.");
    std::ifstream status(finished,std::ios::binary);
    std::string failure;
    if (std::getline(status,failure) && !failure.empty())
        throw std::runtime_error("Revit: "+failure);
    auto model = ImportModel(job/L"model.obj");
    model.sourceFormat = L"RFA (Revit 2026)";
    model.sourceExtension = path.extension().wstring();
    model.sourceMetersPerUnit = 1.;
    model.sourceUnit = L"metros";
    return model;
}

Model ImportSketchUp(const fs::path& path)
{
    HMODULE module=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ImportSketchUp),&module);
    std::wstring modulePath(32768,L'\0');
    const auto length=GetModuleFileNameW(module,modulePath.data(),static_cast<DWORD>(modulePath.size()));
    if (!length || length>=modulePath.size())
        throw std::runtime_error("Não foi possível localizar a pasta do add-on.");
    modulePath.resize(length);
    const auto directory=fs::path(modulePath).parent_path()/L"SKP-Trimble";
    const auto reader=directory/L"SketchUpReader.exe";
    if (!fs::is_regular_file(reader) || !fs::is_regular_file(directory/L"SketchUpAPI.dll") ||
            !fs::is_regular_file(directory/L"SketchUpCommonPreferences.dll"))
        throw std::runtime_error("Mantenha a pasta SKP-Trimble do pacote junto ao APX para importar arquivos SKP.");

    GUID id{};
    wchar_t suffix[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,suffix,40))
        throw std::runtime_error("Não foi possível criar a pasta temporária do importador SKP.");
    const auto temp=fs::temp_directory_path()/(std::wstring(L"Otimizador-SKP-")+suffix);
    if (!fs::create_directory(temp))
        throw std::runtime_error("Não foi possível preparar a pasta temporária do importador SKP.");
    struct Cleanup {
        fs::path folder;
        ~Cleanup() { std::error_code ignored; fs::remove_all(folder,ignored); }
    } cleanup{temp};
    const auto output=temp/L"model.dae";
    std::wstring command=L"\""+reader.wstring()+L"\" \""+fs::absolute(path).wstring()+L"\" \""+output.wstring()+L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(reader.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
            nullptr,directory.c_str(),&startup,&process))
        throw std::runtime_error("Não foi possível iniciar o leitor SKP da Trimble.");
    CloseHandle(process.hThread);
    struct CloseProcess { HANDLE handle; ~CloseProcess() { CloseHandle(handle); } } close{process.hProcess};
    if (WaitForSingleObject(process.hProcess,300'000)!=WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess,1);
        WaitForSingleObject(process.hProcess,5000);
        throw std::runtime_error("O leitor SKP excedeu o tempo de importação.");
    }
    DWORD result=0;
    if (!GetExitCodeProcess(process.hProcess,&result) || (result!=0 && result!=2)) {
        if (result==11)
            throw std::runtime_error("O SDK do SketchUp 2027 não conseguiu abrir este arquivo SKP.");
        if (result==13)
            throw std::runtime_error("O arquivo SKP não contém faces 3D visíveis.");
        throw std::runtime_error("O leitor do SketchUp não concluiu a conversão (código "+std::to_string(result)+").");
    }
    auto model=ImportModel(output);
    // The bridge normalizes SketchUp's API inches before reading this display setting.
    constexpr const wchar_t* names[]{L"polegadas",L"pés",L"milímetros",L"centímetros",L"metros",L"jardas"};
    constexpr double meters[]{.0254,.3048,.001,.01,1.,.9144};
    std::ifstream metadata(output.parent_path()/L"model-unit.txt");
    int units=-1;
    if (metadata>>units && units>=0 && units<static_cast<int>(std::size(names))) {
        model.sourceUnit=names[units];
        model.sourceMetersPerUnit=meters[units];
    } else {
        model.sourceUnit=L"não informada";
        model.sourceMetersPerUnit.reset();
    }
    model.sourceFormat=result==2 ? L"SKP (versão mais recente)" : L"SKP";
    model.sourceExtension=path.extension().wstring();
    return model;
}

std::vector<char> ReadDisk(const fs::path& path)
{
    std::error_code error;
    const auto count = fs::file_size(path, error);
    if (error || count > MaxBytes)
        return {};
    std::ifstream input(path, std::ios::binary);
    std::vector<char> data(static_cast<std::size_t>(count));
    if (!input.read(data.data(), static_cast<std::streamsize>(data.size())))
        return {};
    return data;
}

std::vector<char> ReadArchive(Assimp::ZipArchiveIOSystem& archive, const std::string& name)
{
    auto close = [&](Assimp::IOStream* stream) { if (stream) archive.Close(stream); };
    std::unique_ptr<Assimp::IOStream, decltype(close)> input(archive.Open(name.c_str()), close);
    if (!input || input->FileSize() > MaxBytes)
        return {};
    std::vector<char> data(input->FileSize());
    if (!data.empty() && input->Read(data.data(), 1, data.size()) != data.size())
        return {};
    return data;
}

std::string AssetPath(std::string name)
{
    std::replace(name.begin(), name.end(), '\\', '/');
    if (name.compare(0, 7, "file://") == 0)
        name.erase(0, 7);
    std::string decoded;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '%' && i + 2 < name.size() &&
            std::isxdigit(static_cast<unsigned char>(name[i+1])) &&
            std::isxdigit(static_cast<unsigned char>(name[i+2]))) {
            decoded.push_back(static_cast<char>(std::stoi(name.substr(i+1,2), nullptr, 16)));
            i += 2;
        } else {
            decoded.push_back(name[i]);
        }
    }
    return decoded.find('\0') == std::string::npos ? decoded : std::string{};
}

std::vector<char> EncodePixels(const std::vector<std::uint32_t>& pixels,UINT width,UINT height,bool alpha=false)
{
    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    struct Apartment { HRESULT status; ~Apartment() { if (SUCCEEDED(status)) CoUninitialize(); } } apartment{com};
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    auto format=alpha ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat32bppBGR;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
            FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) ||
            FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder)) ||
            FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)) ||
            FAILED(encoder->CreateNewFrame(&frame,nullptr)) ||
            FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(width,height)))
        return {};
    ComPtr<IWICBitmap> bitmap;
    const auto bytes=static_cast<UINT>(pixels.size()*sizeof(std::uint32_t));
    const auto data=reinterpret_cast<BYTE*>(const_cast<std::uint32_t*>(pixels.data()));
    if (FAILED(factory->CreateBitmapFromMemory(width,height,format,width*4,bytes,data,&bitmap)) ||
            FAILED(frame->WriteSource(bitmap.Get(),nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()))
        return {};
    STATSTG stat{};
    HGLOBAL storage=nullptr;
    if (FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || FAILED(GetHGlobalFromStream(stream.Get(),&storage)))
        return {};
    const auto ptr=static_cast<const char*>(GlobalLock(storage));
    if (!ptr)
        return {};
    std::vector<char> result(ptr,ptr+stat.cbSize.QuadPart);
    GlobalUnlock(storage);
    return result;
}

void DecodeImage(const std::vector<char>& bytes, Surface& surface, UINT maximumEdge = 0, UINT maximumHeight = 0)
{
    if (bytes.empty())
        return;
    const auto com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    struct Uninit { HRESULT status; ~Uninit() { if (SUCCEEDED(status)) CoUninitialize(); } } uninit{com};
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
        return;
    ComPtr<IWICStream> input;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converted;
    if (FAILED(factory->CreateStream(&input)) ||
        FAILED(input->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data())),
            static_cast<DWORD>(bytes.size()))) ||
        FAILED(factory->CreateDecoderFromStream(input.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converted)) ||
        FAILED(converted->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
            nullptr, 0, WICBitmapPaletteTypeCustom)))
        return;

    UINT width = 0, height = 0;
    if (FAILED(converted->GetSize(&width, &height)) || !width || !height ||
        std::uint64_t(width) * height > 64'000'000)
        return;
    ComPtr<IWICBitmapSource> image = converted;
    const double scaleToFit = maximumEdge ?
        std::min(double(maximumEdge)/width,double(maximumHeight ? maximumHeight : maximumEdge)/height) : 1.;
    if (scaleToFit < 1.) {
        const double scale = scaleToFit;
        width = std::max(1U, static_cast<UINT>(width * scale));
        height = std::max(1U, static_cast<UINT>(height * scale));
        ComPtr<IWICBitmapScaler> resized;
        if (FAILED(factory->CreateBitmapScaler(&resized)) ||
            FAILED(resized->Initialize(converted.Get(), width, height, WICBitmapInterpolationModeFant)))
            return;
        image = resized;
    }
    ComPtr<IStream> output;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> encodedFrame;
    auto format = GUID_WICPixelFormat32bppBGRA;
    if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &output)) &&
        SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(output.Get(), WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&encodedFrame, nullptr)) &&
        SUCCEEDED(encodedFrame->Initialize(nullptr)) &&
        SUCCEEDED(encodedFrame->SetSize(width, height)) &&
        SUCCEEDED(encodedFrame->SetPixelFormat(&format)) &&
        SUCCEEDED(encodedFrame->WriteSource(image.Get(), nullptr)) &&
        SUCCEEDED(encodedFrame->Commit()) && SUCCEEDED(encoder->Commit())) {
        STATSTG stat{};
        HGLOBAL buffer = nullptr;
        if (SUCCEEDED(output->Stat(&stat, STATFLAG_NONAME)) && SUCCEEDED(GetHGlobalFromStream(output.Get(), &buffer))) {
            if (const auto* contents = static_cast<const char*>(GlobalLock(buffer))) {
                surface.png.assign(contents, contents + stat.cbSize.QuadPart);
                GlobalUnlock(buffer);
            }
        }
    }
    constexpr double previewEdge=1536.;
    const double scale = std::min(1., previewEdge / std::max(width, height));
    const auto tw = std::max(1U, static_cast<UINT>(width * scale));
    const auto th = std::max(1U, static_cast<UINT>(height * scale));
    ComPtr<IWICBitmapScaler> scaler;
    if (SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
        SUCCEEDED(scaler->Initialize(image.Get(), tw, th, WICBitmapInterpolationModeFant))) {
        surface.preview.resize(std::size_t(tw) * th);
        if (SUCCEEDED(scaler->CopyPixels(nullptr, tw * 4, tw * th * 4,
                reinterpret_cast<BYTE*>(surface.preview.data())))) {
            surface.previewWidth = tw;
            surface.previewHeight = th;
            const bool alpha = std::any_of(surface.preview.begin(), surface.preview.end(),
                [](auto color) { return (color >> 24) < 128; });
            surface.textureMask |= alpha ? 1 : 0;
            MakeMipmaps(surface);
        } else {
            surface.preview.clear();
        }
    }
}

using AssetReader = std::function<std::vector<char>(std::string)>;

void RemoveCoincidentDefaultFaces(Model& model)
{
    std::set<int> defaults;
    for (const auto& [id, surface] : model.colors) {
        const bool sketchUpDefaultName = surface.name == L"material" ||
            (surface.name.compare(0, 9, L"material_") == 0 && surface.name.size() > 9 &&
                surface.name.find_first_not_of(L"0123456789", 9) == std::wstring::npos);
        const bool defaultBack = std::abs(surface.r - 164./255) < .002 &&
            std::abs(surface.g - 178./255) < .002 && std::abs(surface.b - 187./255) < .002;
        const bool defaultFront = surface.r > .999 && surface.g > .999 && surface.b > .999;
        if (!surface.textured && sketchUpDefaultName && (defaultFront || defaultBack))
            defaults.insert(id);
    }
    if (defaults.empty())
        return;
    using Position = std::array<double, 3>;
    using FaceKey = std::array<Position, 3>;
    auto key = [](const Piece& piece, const Triangle& face) {
        FaceKey result{};
        for (int i = 0; i < 3; ++i) {
            const auto p = piece.vertices[face.v[i]];
            result[i] = {p.x, p.y, p.z};
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    std::set<FaceKey> authored;
    for (const auto& piece : model.pieces)
        for (const auto& face : piece.faces)
            if (!defaults.count(face.material))
                authored.insert(key(piece, face));
    std::vector<Piece> cleaned;
    for (auto& piece : model.pieces) {
        const auto before = piece.faces.size();
        piece.faces.erase(std::remove_if(piece.faces.begin(), piece.faces.end(), [&](const Triangle& face) {
            return defaults.count(face.material) && authored.count(key(piece, face));
        }), piece.faces.end());
        if (piece.faces.size() == before) {
            cleaned.push_back(std::move(piece));
        } else if (!piece.faces.empty()) {
            auto shells = SplitShells(std::move(piece));
            cleaned.insert(cleaned.end(), std::make_move_iterator(shells.begin()), std::make_move_iterator(shells.end()));
        }
    }
    model.pieces = std::move(cleaned);
}

Model BuildModel(const aiScene& scene, const AssetReader& asset, double scale, bool zUp)
{
    Model model;
    unsigned groups=0;
    auto visit = [&](auto&& recurse, const aiNode& node, aiMatrix4x4 transform) -> void {
        transform *= node.mTransformation;
        const unsigned group=node.mNumMeshes ? ++groups : 0;
        for (unsigned k = 0; k < node.mNumMeshes; ++k) {
            const auto& mesh = *scene.mMeshes[node.mMeshes[k]];
            const int material = static_cast<int>(mesh.mMaterialIndex) + 1;
            if ((mesh.mPrimitiveTypes & aiPrimitiveType_TRIANGLE) == 0)
                continue;
            if (!model.colors.count(material)) {
                const auto& input = *scene.mMaterials[mesh.mMaterialIndex];
                Surface surface;
                aiColor3D diffuse(.65f, .69f, .72f);
                input.Get(AI_MATKEY_COLOR_DIFFUSE, diffuse);
                surface.r = std::clamp<double>(diffuse.r, 0, 1);
                surface.g = std::clamp<double>(diffuse.g, 0, 1);
                surface.b = std::clamp<double>(diffuse.b, 0, 1);
                surface.name = fs::u8path(input.GetName().C_Str()).wstring();
                aiString texture;
                if (input.GetTexture(aiTextureType_DIFFUSE, 0, &texture) == AI_SUCCESS ||
                    input.GetTexture(aiTextureType_BASE_COLOR, 0, &texture) == AI_SUCCESS) {
                    surface.textured = true;
                    const auto* embedded = scene.GetEmbeddedTexture(texture.C_Str());
                    if (embedded && embedded->mHeight == 0) {
                        const auto* start = reinterpret_cast<const char*>(embedded->pcData);
                        DecodeImage(std::vector<char>(start, start + embedded->mWidth), surface);
                        if (surface.png.empty() && embedded->mFilename.length)
                            surface.externalTexture=AssetPath(embedded->mFilename.C_Str());
                    } else {
                        surface.externalTexture = AssetPath(texture.C_Str());
                        DecodeImage(asset(surface.externalTexture), surface);
                    }
                }
                model.colors.emplace(material, std::move(surface));
            }
            Piece piece;
            piece.sourceObject=group;
            piece.vertices.reserve(mesh.mNumVertices);
            piece.faces.reserve(mesh.mNumFaces);
            for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
                const auto v = transform * mesh.mVertices[i];
                const auto point = zUp ? Vec3{v.x,v.y,v.z} * scale : Vec3{v.x,-v.z,v.y} * scale;
                if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                    throw std::runtime_error("O DAE contém coordenadas inválidas.");
                piece.vertices.push_back(point);
            }
            const auto determinant=transform.Determinant();
            const bool reflected=determinant<0;
            auto normalTransform=aiMatrix3x3(transform);
            const bool sourceNormals=mesh.HasNormals() && std::abs(determinant)>1e-12;
            if (sourceNormals) normalTransform.Inverse().Transpose();
            const auto& materialInfo = *scene.mMaterials[mesh.mMaterialIndex];
            unsigned uvChannel = 0;
            aiString texturePath;
            if (materialInfo.GetTexture(aiTextureType_DIFFUSE, 0, &texturePath, nullptr, &uvChannel) != AI_SUCCESS)
                materialInfo.GetTexture(aiTextureType_BASE_COLOR, 0, &texturePath, nullptr, &uvChannel);
            for (unsigned i = 0; i < mesh.mNumFaces; ++i) {
                const auto& face = mesh.mFaces[i];
                if (face.mNumIndices != 3)
                    continue;
                Triangle result{{face.mIndices[0], face.mIndices[reflected ? 2 : 1], face.mIndices[reflected ? 1 : 2]}, material};
                result.mapped = uvChannel < AI_MAX_NUMBER_OF_TEXTURECOORDS && mesh.HasTextureCoords(uvChannel);
                if (result.mapped) {
                    for (int j = 0; j < 3; ++j) {
                        const auto uv = mesh.mTextureCoords[uvChannel][result.v[j]];
                        if (!std::isfinite(uv.x) || !std::isfinite(uv.y) || std::abs(uv.x) > 1e6 || std::abs(uv.y) > 1e6) {
                            result.mapped = false;
                            result.uv = {};
                            break;
                        }
                        result.uv[j] = {uv.x, uv.y};
                    }
                }
                if (sourceNormals) {
                    for (int j=0;j<3;++j) {
                        const auto n=normalTransform*mesh.mNormals[result.v[j]];
                        result.normals[j]=claro::PackNormal(zUp ? Vec3{n.x,n.y,n.z} : Vec3{n.x,-n.z,n.y});
                    }
                }
                piece.faces.push_back(result);
            }
            if (!piece.faces.empty()) {
                auto shells = SplitShells(std::move(piece));
                model.pieces.insert(model.pieces.end(), std::make_move_iterator(shells.begin()),
                    std::make_move_iterator(shells.end()));
            }
        }
        for (unsigned i = 0; i < node.mNumChildren; ++i)
            recurse(recurse, *node.mChildren[i], transform);
    };
    visit(visit, *scene.mRootNode, aiMatrix4x4());
    RemoveCoincidentDefaultFaces(model);
    if (model.pieces.empty())
        throw std::runtime_error("O arquivo não contém uma malha triangulável.");
    return model;
}

void ReadSourceUnit(Model& model, const std::vector<char>& contents)
{
    ComPtr<IStream> input;
    input.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(contents.data()),
        static_cast<UINT>(contents.size())));
    ComPtr<IXmlReader> reader;
    if (!input || FAILED(CreateXmlReader(__uuidof(IXmlReader),
            reinterpret_cast<void**>(reader.GetAddressOf()), nullptr)) ||
        FAILED(reader->SetInput(input.Get())))
        return;
    bool inAsset = false;
    XmlNodeType type{};
    while (reader->Read(&type) == S_OK) {
        UINT depth = 0;
        const wchar_t* name = nullptr;
        if (type != XmlNodeType_Element || FAILED(reader->GetDepth(&depth)) ||
            FAILED(reader->GetLocalName(&name, nullptr)))
            continue;
        if (depth == 1) {
            inAsset = std::wstring_view(name) == L"asset";
            if (!inAsset)
                return;
        }
        if (inAsset && depth == 2 && std::wstring_view(name) == L"unit") {
            const wchar_t* value = nullptr;
            auto meters = 1.;
            if (reader->MoveToAttributeByName(L"meter", nullptr) == S_OK &&
                reader->GetValue(&value, nullptr) == S_OK) {
                std::wistringstream text(value);
                text.imbue(std::locale::classic());
                if (!(text >> meters) || !std::isfinite(meters) || meters <= 0)
                    return;
            }
            reader->MoveToElement();
            if (reader->MoveToAttributeByName(L"name", nullptr) == S_OK &&
                reader->GetValue(&value, nullptr) == S_OK)
                model.sourceUnit = value;
            model.sourceMetersPerUnit = meters;
            return;
        }
    }
}

}

static std::optional<fs::path> AskOpenPath(HWND owner, const wchar_t* filter)
{
    std::wstring name(32768, L'\0');
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = name.data();
    dialog.nMaxFile = static_cast<DWORD>(name.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&dialog) ? std::optional<fs::path>(name.c_str()) : std::nullopt;
}

std::optional<fs::path> AskImportPath(HWND owner)
{
    return AskOpenPath(owner,L"Modelos 3D e objetos Archicad\0*.skp;*.dae;*.zip;*.fbx;*.glb;*.gltf;*.obj;*.stl;*.blend;*.rfa;*.gsm;*.lcf\0Objetos Archicad (*.gsm; *.lcf)\0*.gsm;*.lcf\0");
}

std::vector<fs::path> AskBatchPaths(HWND owner)
{
    std::vector<wchar_t> paths(65536, L'\0');
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrTitle = desktop::Tr(L"Importar em lote");
    dialog.lpstrFilter = ModelFilter;
    dialog.lpstrFile = paths.data();
    dialog.nMaxFile = static_cast<DWORD>(paths.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_ALLOWMULTISELECT;
    if (!GetOpenFileNameW(&dialog))
        return {};
    fs::path first(paths.data());
    auto next = paths.data() + std::wcslen(paths.data()) + 1;
    if (!*next)
        return {std::move(first)};
    std::vector<fs::path> result;
    for (; *next; next += std::wcslen(next) + 1)
        result.push_back(first / next);
    return result;
}

std::optional<fs::path> AskReferencePath(HWND owner)
{
    return AskOpenPath(owner, L"Imagens\0*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.gif\0Todos os arquivos\0*.*\0");
}

Surface ReadReference(const fs::path& path)
{
    Surface result;
    DecodeImage(ReadDisk(path), result, 640);
    return result;
}

bool SavePreviewPng(const Canvas& image,const fs::path& path)
{
    const auto png=EncodePixels(image.pixels,image.width,image.height);
    if (png.empty())
        return false;
    std::ofstream output(path,std::ios::binary);
    output.write(png.data(),static_cast<std::streamsize>(png.size()));
    return bool(output.flush());
}

std::vector<char> EncodeReferenceCanvas(const Canvas& image,bool alpha)
{
    return EncodePixels(image.pixels,image.width,image.height,alpha);
}

std::vector<char> PreviewForAnalysis(const Canvas& image, bool compare)
{
    const int left=compare ? image.width/2 : 0;
    const int sourceWidth=image.width-left;
    if (sourceWidth<1 || image.height<1)
        return {};
    const double scale=std::min(1.,420./std::max(sourceWidth,image.height));
    const int width=std::max(1,int(sourceWidth*scale)), height=std::max(1,int(image.height*scale));
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width)*height);
    for (int y=0;y<height;++y)
        for (int x=0;x<width;++x)
            pixels[y*width+x]=image.pixels[(y*image.height/height)*image.width+left+x*sourceWidth/width];
    return EncodePixels(pixels,width,height);
}

Surface ReadClipboardReference(HWND owner)
{
    Surface result;
    if (!OpenClipboard(owner))
        return result;
    std::vector<char> bytes;
    {
        struct Close { ~Close() { CloseClipboard(); } } close;
        const auto png=RegisterClipboardFormatW(L"PNG");
        if (png) {
            if (const auto storage=GetClipboardData(png)) {
                const auto size=GlobalSize(storage);
                if (size && size<=MaxBytes) {
                    if (const auto ptr=static_cast<const char*>(GlobalLock(storage))) {
                        bytes.assign(ptr,ptr+size);
                        GlobalUnlock(storage);
                    }
                }
            }
        }
        if (bytes.empty()) {
            const auto bitmap=static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
            BITMAP data{};
            if (bitmap && GetObjectW(bitmap,sizeof(data),&data) && data.bmWidth>0 && data.bmHeight>0 &&
                    std::uint64_t(data.bmWidth)*data.bmHeight<=16'000'000) {
                std::vector<std::uint32_t> pixels(static_cast<std::size_t>(data.bmWidth)*data.bmHeight);
                BITMAPINFO info{};
                info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth=data.bmWidth;
                info.bmiHeader.biHeight=-data.bmHeight;
                info.bmiHeader.biPlanes=1;
                info.bmiHeader.biBitCount=32;
                const auto dc=GetDC(nullptr);
                const auto rows=GetDIBits(dc,bitmap,0,data.bmHeight,pixels.data(),&info,DIB_RGB_COLORS);
                ReleaseDC(nullptr,dc);
                if (rows==data.bmHeight)
                    bytes=EncodePixels(pixels,data.bmWidth,data.bmHeight);
            }
        }
    }
    DecodeImage(bytes,result,640);
    return result;
}

Surface DecodeProjectImage(const std::vector<char>& bytes)
{
    Surface result;
    DecodeImage(bytes,result);
    return result;
}

Surface FitReferenceImage(const std::vector<char>& bytes,unsigned width,unsigned height)
{
    Surface result;
    DecodeImage(bytes,result,width,height);
    return result;
}

Surface ReadTexture(const fs::path& path)
{
    Surface result;
    DecodeImage(ReadDisk(path), result);
    result.externalTexture=Utf8Path(fs::absolute(path));
    result.textured = !result.png.empty();
    return result;
}

Model ImportModel(const fs::path& path)
{
    const auto ext = Lower(Utf8Path(path.extension()));
    if (ext==".skp")
        return ImportSketchUp(path);
    if (ext==".blend")
        return ImportBlend(path);
    if (ext==".rfa")
        return ImportRevitFamily(path);
    const bool externalAssets = ext==".gltf" || ext==".obj" || ext==".stl";
    if (!externalAssets && ext!=".dae" && ext!=".zip" && ext!=".fbx" && ext!=".glb")
        throw std::runtime_error("Escolha um modelo em um dos formatos da caixa de importação.");
    Assimp::DefaultIOSystem io;
    std::unique_ptr<Assimp::ZipArchiveIOSystem> archive;
    std::vector<std::string> entries;
    std::vector<char> contents;
    fs::path modelPath = fs::absolute(path);
    if (ext == ".zip") {
        archive = std::make_unique<Assimp::ZipArchiveIOSystem>(&io, Utf8Path(path));
        if (!archive->isOpen())
            throw std::runtime_error("Não foi possível abrir o arquivo ZIP.");
        archive->getFileList(entries);
        std::vector<std::string> models;
        for (const auto& entry : entries) {
            if (entry.find("__MACOSX/") == std::string::npos && Lower(Utf8Path(fs::u8path(entry).extension())) == ".dae")
                models.push_back(entry);
        }
        if (models.size() != 1)
            throw std::runtime_error("O ZIP deve conter um único arquivo DAE.");
        modelPath = fs::u8path(models.front());
        contents = ReadArchive(*archive, models.front());
    } else if (!externalAssets) {
        contents = ReadDisk(path);
    }
    if (!externalAssets && contents.empty())
        throw std::runtime_error("O arquivo está vazio, inacessível ou excede o limite de leitura de 256 MB.");
    Assimp::Importer importer;
    constexpr auto flags = aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_JoinIdenticalVertices |
        aiProcess_ValidateDataStructure;
    const bool fbx = ext == ".fbx";
    if (externalAssets)
        importer.SetIOHandler(new ModelDirectoryIO(modelPath.parent_path(),ext==".obj"));
    const auto* scene = externalAssets ? importer.ReadFile(Utf8Path(modelPath), flags) :
        importer.ReadFileFromMemory(contents.data(), contents.size(), flags, fbx ? "fbx" : ext==".glb" ? "glb" : "dae");
    if (!scene || !scene->mRootNode)
        throw std::runtime_error(importer.GetErrorString());
    const auto base = modelPath.parent_path();
    double sourceScale = 1.;
    double worldScale = 1.;
    if (fbx) {
        double centimeters = 1.;
        if (scene->mMetaData && scene->mMetaData->Get("UnitScaleFactor", centimeters)) {
            // The pinned FBX converter applies double-valued scale metadata to its root.
            worldScale = .01;
        } else {
            float value = 1.f;
            if (scene->mMetaData && scene->mMetaData->Get("UnitScaleFactor", value))
                centimeters = value;
            worldScale = centimeters * .01;
        }
        sourceScale = centimeters * .01;
        if (!std::isfinite(sourceScale) || sourceScale <= 0.)
            throw std::runtime_error("O FBX declara uma escala inválida.");
    }
    std::error_code baseError;
    const auto canonicalBase=archive ? fs::path{} : fs::weakly_canonical(base,baseError);
    auto model = BuildModel(*scene, [&](const std::string& reference) -> std::vector<char> {
        if (reference.empty())
            return {};
        const auto child = fs::u8path(reference);
        const auto name = child.filename();
        if (archive) {
            const auto normalized = Lower(Utf8Path((base / (child.is_absolute() ? name : child)).lexically_normal()));
            for (const auto& entry : entries) {
                if (Lower(entry) == normalized)
                    return ReadArchive(*archive, entry);
            }
            const auto basename = Lower(Utf8Path(name));
            const std::string* match = nullptr;
            for (const auto& entry : entries) {
                if (Lower(Utf8Path(fs::u8path(entry).filename())) == basename) {
                    if (match)
                        return {};
                    match = &entry;
                }
            }
            return match ? ReadArchive(*archive, *match) : std::vector<char>{};
        }
        std::error_code error;
        const auto& root=canonicalBase;
        if (baseError) return {};
        const auto candidate = fs::weakly_canonical(root / (child.is_absolute() ? name : child), error);
        const auto relative = candidate.lexically_relative(root);
        if (!error && !relative.empty() && *relative.begin() != L"..") {
            auto bytes = ReadDisk(candidate);
            if (!bytes.empty())
                return bytes;
        }
        auto bytes=ReadDisk(root/name);
        if (!bytes.empty() || ext!=".obj") return bytes;
        for (const auto& folder : {root/L"maps",root.parent_path()/L"maps"}) {
            const auto allowed=fs::weakly_canonical(folder,error);
            if (error || allowed!=folder) continue;
            const auto map=fs::weakly_canonical(allowed/name,error);
            if (!error && map.parent_path()==allowed) {
                auto image=ReadDisk(map);
                if (!image.empty()) return image;
            }
        }
        return {};
    }, worldScale, ext==".stl");
    model.sourceFormat = fbx ? L"FBX" : ext==".glb" ? L"GLB" : ext==".gltf" ? L"glTF" :
        ext==".obj" ? L"OBJ" : ext==".stl" ? L"STL" : L"DAE";
    model.sourceExtension=path.extension().wstring();
    if (fbx) {
        model.sourceMetersPerUnit = sourceScale;
        auto directory = path;
        directory.replace_extension(L".fbm");
        SupplyTextures(model, directory);
    } else if (ext==".glb" || ext==".gltf") {
        model.sourceMetersPerUnit = 1.;
        model.sourceUnit = L"metros";
    } else if (ext==".obj" || ext==".stl") {
        model.sourceUnit = L"não informada";
        model.sourceMetersPerUnit.reset();
        if (ext==".obj") {
            constexpr double Black=.012;
            std::set<int> unmappedColors;
            for (const auto& [id,surface]:model.colors) {
                if (surface.textured) continue;
                if (surface.name.rfind(L"wire_",0)==0 &&
                    surface.r<=Black && surface.g<=Black && surface.b<=Black)
                    unmappedColors.insert(id);
            }
            for (const auto& piece:model.pieces)
                for (const auto& face:piece.faces)
                    if (face.mapped && unmappedColors.erase(face.material))
                        model.colors.at(face.material).textured=true;
        }
    } else {
        ReadSourceUnit(model, contents);
    }
    return model;
}

TextureSearch SupplyTextures(Model& model, const fs::path& folder)
{
    TextureSearch report;
    std::set<std::string> missing;
    for (const auto& [id, surface] : model.colors)
        if (!surface.externalTexture.empty() && surface.png.empty())
            missing.insert(Lower(Utf8Path(fs::u8path(surface.externalTexture).filename())));
    for (const auto& [id,surface]:model.colors)
        if (surface.textured && surface.png.empty() && surface.externalTexture.empty())
            report.missing.push_back(surface.name.empty() ? L"Material "+std::to_wstring(id) : surface.name);
    if (missing.empty())
        return report;
    std::map<std::string, fs::path> matches;
    std::error_code error;
    for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, error), end;
            !error && it != end; it.increment(error)) {
        std::error_code entryError;
        if (it->is_symlink(entryError) || !it->is_regular_file(entryError))
            continue;
        const auto key = Lower(Utf8Path(it->path().filename()));
        if (missing.count(key) && !matches.try_emplace(key, it->path()).second)
            matches[key].clear();
    }
    report.incomplete = !!error;
    for (auto& [id, surface] : model.colors) {
        if (surface.externalTexture.empty() || !surface.png.empty())
            continue;
        const auto name = fs::u8path(surface.externalTexture).filename();
        const auto it = matches.find(Lower(Utf8Path(name)));
        auto bytes = ReadDisk(folder / name);
        if (bytes.empty() && it != matches.end() && !it->second.empty())
            bytes = ReadDisk(it->second);
        DecodeImage(bytes, surface);
        (surface.png.empty() ? report.missing : report.found).push_back(name.wstring());
    }
    return report;
}

}
