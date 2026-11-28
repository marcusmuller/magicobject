#include "Language.hpp"
#include "Version.hpp"
#include "Dialog.hpp"
#include "LibraryExport.hpp"
#include "Project.hpp"
#include "Package.hpp"
#include "SketchUpSetup.hpp"
#include "Import.hpp"
#include "Glb.hpp"
#include "MeshCleanup.hpp"
#include "Assistant.hpp"

#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <array>
#include <exception>
#include <memory>
#include <vector>

namespace {

constexpr auto& Title=desktop::Title;

std::wstring ErrorText(const std::exception& error)
{
    const auto count = MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, nullptr, 0);
    std::wstring reason;
    if (count > 0) {
        reason.resize(count);
        MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, reason.data(), count);
        reason.pop_back();
    }
    return reason;
}

void Explain(HWND owner, const wchar_t* action, const std::exception& error)
{
    MessageBoxW(owner,(std::wstring(action)+L"\n"+ErrorText(error)).c_str(),Title,MB_OK|MB_ICONERROR);
}

constexpr const wchar_t* Extensions[]{L"gsm",L"lcf",L"glb",L"fbx"};
constexpr COMDLG_FILTERSPEC Filters[]{
    {L"Objeto Archicad (*.gsm)",L"*.gsm"},{L"Biblioteca Archicad (*.lcf)",L"*.lcf"},
    {L"Modelo glTF binário (*.glb)",L"*.glb"},{L"Modelo FBX (*.fbx)",L"*.fbx"}
};
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

bool Library(claro::Destination format)
{
    return format==claro::Destination::Gsm || format==claro::Destination::Lcf;
}

struct OutputTarget {
    fs::path path;
    claro::Destination format;
    bool batch;
    bool separate;
};

std::optional<OutputTarget> AskOutput(HWND owner,const claro::Choices& current)
{
    ComPtr<IFileSaveDialog> dialog;
    const auto index=static_cast<UINT>(current.destination);
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))) ||
        FAILED(dialog->SetTitle(desktop::Tr(L"Salvar modelo otimizado"))) ||
        FAILED(dialog->SetFileTypes(static_cast<UINT>(std::size(Filters)),Filters)) ||
        FAILED(dialog->SetFileTypeIndex(index+1)) || FAILED(dialog->SetDefaultExtension(Extensions[index])) ||
        FAILED(dialog->SetFileName(current.name.c_str())))
        throw std::runtime_error("Não foi possível configurar a janela de salvamento.");
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(dialog->GetOptions(&options)) ||
        FAILED(dialog->SetOptions(options|FOS_FORCEFILESYSTEM|FOS_OVERWRITEPROMPT|FOS_PATHMUSTEXIST)))
        throw std::runtime_error("Não foi possível configurar o caminho de destino.");
    ComPtr<IFileDialogCustomize> controls;
    constexpr DWORD batchControl=1000, sceneControl=1001;
    const bool sceneAvailable=!current.fileBatch && current.sceneObjects>=2;
    if ((current.fileBatch || sceneAvailable) && FAILED(dialog.As(&controls)))
        throw std::runtime_error("Não foi possível incluir a opção de exportar o lote.");
    if (controls && FAILED(controls->AddCheckButton(sceneAvailable ? sceneControl : batchControl,
        sceneAvailable ? desktop::Tr(L"Exportar cada grupo da cena como arquivo separado") :
            desktop::Tr(L"Exportar todos os modelos do lote nesta pasta"),FALSE)))
        throw std::runtime_error("Não foi possível configurar a exportação de vários objetos.");
    const auto shown=dialog->Show(owner);
    if (shown==HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return std::nullopt;
    ComPtr<IShellItem> result;
    PWSTR path=nullptr;
    UINT selectedType=0;
    if (FAILED(shown) || FAILED(dialog->GetFileTypeIndex(&selectedType)) ||
        selectedType<1 || selectedType>std::size(Extensions) || FAILED(dialog->GetResult(&result)) ||
        FAILED(result->GetDisplayName(SIGDN_FILESYSPATH,&path)))
        throw std::runtime_error("Não foi possível obter o caminho de destino.");
    const std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> owned(path,CoTaskMemFree);
    fs::path file(owned.get());
    BOOL multi=FALSE;
    if (controls && FAILED(controls->GetCheckButtonState(sceneAvailable ? sceneControl : batchControl,&multi)))
        throw std::runtime_error("Não foi possível ler a opção de exportação em lote.");
    const auto chosen=selectedType-1;
    const auto extension=std::wstring(L".")+Extensions[chosen];
    if (_wcsicmp(file.extension().c_str(),extension.c_str())!=0) {
        file.replace_extension(extension);
        if (fs::exists(file) && MessageBoxW(owner,
            (L"Já existe um arquivo chamado "+file.filename().wstring()+L". Deseja substituí-lo?").c_str(),
            Title,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)
            return std::nullopt;
    }
    return OutputTarget{std::move(file),static_cast<claro::Destination>(chosen),multi && !sceneAvailable,
        multi && sceneAvailable};
}

struct QueueItem {
    fs::path file;
    std::array<bool,4> saved{};
};

claro::ImportedSource OpenModel(const fs::path& file)
{
    if (_wcsicmp(file.extension().c_str(),L".magicob")==0) return claro::ReadProject(file);
    RequireSketchUpReader(file);
    return {file,claro::ImportModel(file)};
}

std::wstring ObjectName(const fs::path& path)
{
    auto name=path.stem().wstring().substr(0,37);
    if (!name.empty() && name.back()>=0xd800 && name.back()<=0xdbff)
        name.pop_back();
    return name+L" - otimizado";
}

fs::path AvailableName(const fs::path& folder,const std::wstring& name,const wchar_t* extension,
    const fs::path& reserved={})
{
    auto output=folder/(name+extension);
    for (unsigned sequence=2; _wcsicmp(output.c_str(),reserved.c_str())==0 || fs::exists(output); ++sequence)
        output=folder/(name+L" ("+std::to_wstring(sequence)+L")"+extension);
    return output;
}

claro::Choices BatchOptions(const QueueItem& item,const claro::Model& model,const claro::Choices& active,
    bool sameScene=false)
{
    claro::Choices options;
    options.name=ObjectName(item.file);
    options.silhouette=active.silhouette;
    options.refinedSymbols=active.refinedSymbols;
    options.alignment=active.alignment;
    options.alignment.vertex.reset();
    options.detail=active.detail;
    options.cleanMesh=active.cleanMesh;
    options.destination=active.destination;
    options.proportional=active.proportional;
    options.author=active.author;
    if (options.destination==claro::Destination::Glb) {
        options.glbTwoSided=active.glbTwoSided;
        options.glbSeparateMaps=active.glbSeparateMaps;
        options.glbOriginal=active.glbOriginal;
        if (sameScene || item.file==active.sourceFile) {
            options.glbMaps=active.glbMaps;
            options.glbGroups=active.glbGroups;
        }
    }
    const auto bounds=claro::Measure(model.pieces);
    const auto origin=claro::AlignedOrigin(bounds,bounds.low,options.alignment);
    options.pieces.reserve(model.pieces.size());
    const bool originalGlb=options.destination==claro::Destination::Glb && options.glbOriginal;
    for (const auto& part : model.pieces) {
        auto reduced=originalGlb ? part : claro::Simplify(part,options.detail,model.sourceFormat);
        if (options.cleanMesh && !originalGlb)
            reduced=magic::CleanMesh(reduced);
        for (auto& point : reduced.vertices) {
            point=point-origin;
            if (sameScene)
                point=claro::ScaleAxes(point,active.scaleFactors);
        }
        options.pieces.push_back(std::move(reduced));
    }
    for (int i=0;Library(options.destination) && i<3;++i)
        options.symbols[i]=claro::MakeSymbol(options.pieces,options.silhouette,static_cast<claro::Symbol>(i),
            &options.symbolFills[i],options.refinedSymbols);
    return options;
}

void PublishModel(const fs::path& converter,const fs::path& destination,const claro::Choices& options,
    const claro::Model& model,std::wstring_view password={})
{
    switch (options.destination) {
        case claro::Destination::Gsm:
        case claro::Destination::Lcf:
            magic::SaveLibraryObject(converter,destination,options,model,options.destination==claro::Destination::Lcf,password);
            break;
        case claro::Destination::Glb:
            magic::ExportTwinmotionGlb(destination,options.pieces,model.colors,options.glbTwoSided,
                options.glbMaps,options.glbGroups,options.glbSeparateMaps);
            break;
        case claro::Destination::Fbx:
            magic::SaveFbx(destination,options.pieces,model.colors);
            break;
    }
}

std::vector<char> BatchReference(const claro::Choices& options,const claro::Model& model)
{
    using namespace claro;
    if (options.pieces.empty()) return {};
    constexpr int side=420;
    Canvas image(side,side);
    std::fill(image.pixels.begin(),image.pixels.end(),0xffffffffu);
    const auto bounds=Measure(options.pieces);
    const auto span=bounds.high-bounds.low;
    const auto center=(bounds.high+bounds.low)*.5;
    const auto diagonal=std::max(std::sqrt(Dot(span,span)),1.e-8);
    const auto forward=Unit(Vec3{1,-1,.75});
    const auto right=Unit(Cross(Vec3{0,0,1},forward));
    const auto up=Cross(forward,right);
    const auto project=[&](Vec3 point) -> Projected {
        const auto v=(point-center)*(1./diagonal);
        const auto depth=Dot(v,forward);
        const double w=1.0/(1.8-depth);
        return {side*.5+Dot(v,right)*w*side*1.53,side*.5-Dot(v,up)*w*side*1.53,depth,w};
    };
    const auto light=Unit(forward+up*.8-right*.35);
    const Surface neutral;
    for (const auto& piece : options.pieces) {
        std::vector<Projected> vertices;
        vertices.reserve(piece.vertices.size());
        for (auto p : piece.vertices) vertices.push_back(project(p));
        for (const auto& face : piece.faces) {
            const auto a=face.v[0],b=face.v[1],c=face.v[2];
            const auto found=model.colors.find(face.material);
            const auto& m=found==model.colors.end() ? neutral : found->second;
            const auto normal=Unit(Cross(piece.vertices[b]-piece.vertices[a],piece.vertices[c]-piece.vertices[a]));
            const auto shade=.57+.42*std::abs(Dot(normal,light));
            const auto channel=[&](double value) { return std::uint32_t(std::clamp(value*shade,0.,1.)*255); };
            const auto rgb=(channel(m.r)<<16)|(channel(m.g)<<8)|channel(m.b);
            image.Draw(vertices[a],vertices[b],vertices[c],0,rgb,
                face.mapped && !m.preview.empty() ? &m : nullptr,face.uv,shade);
        }
    }
    return PreviewForAnalysis(image,false);
}

bool ExportBatch(HWND owner,const fs::path& converter,const fs::path& folder,
    std::vector<QueueItem>& queue,std::size_t current,const claro::Model& currentModel,const claro::Choices& active,
    const fs::path& currentOutput,std::wstring_view password)
{
    const auto format=static_cast<unsigned>(active.destination);
    const auto extension=std::wstring(L".")+Extensions[format];
    const auto alreadySaved=[format](QueueItem& item)->bool& {return item.saved[format];};
    ComPtr<IProgressDialog> progress;
    const auto created=CoCreateInstance(CLSID_ProgressDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&progress));
    if (FAILED(created))
        throw std::runtime_error("Não foi possível abrir o acompanhamento do lote.");
    progress->SetTitle(desktop::Tr(L"Exportar lote"));
    progress->SetCancelMsg(desktop::Tr(L"Concluindo o arquivo em andamento…"),nullptr);
    progress->StartProgressDialog(owner,nullptr,PROGDLG_MODAL|PROGDLG_AUTOTIME,nullptr);
    unsigned saved=0, failed=0, skipped=0;
    bool cancelled=false, savedCurrent=false;
    std::wstring errors;
    for (std::size_t i=0;i<queue.size();++i) {
        if (progress->HasUserCancelled()) {
            cancelled=true;
            break;
        }
        auto& entry=queue[i];
        progress->SetProgress64(i,queue.size());
        progress->SetLine(1,entry.file.filename().c_str(),TRUE,nullptr);
        progress->SetLine(2,desktop::Tr(L"Otimizando geometria e preparando a biblioteca"),FALSE,nullptr);
        if (alreadySaved(entry) && i!=current) {
            ++skipped;
            continue;
        }
        try {
            const auto publish=[&](const claro::Model& model,claro::Choices options) {
                if (Library(options.destination)) options.referencePng=BatchReference(options,model);
                const auto path=i==current && !currentOutput.empty() ? currentOutput :
                    AvailableName(folder,options.name,extension.c_str(),currentOutput);
                PublishModel(converter,path,options,model,password);
            };
            if (i==current) {
                publish(currentModel,active);
            } else {
                const auto input=OpenModel(entry.file);
                publish(input.model,BatchOptions(entry,input.model,active));
            }
            alreadySaved(entry)=true;
            savedCurrent |= i==current;
            ++saved;
        } catch (const std::exception&) {
            ++failed;
            if (failed<=8)
                errors+=L"\n• "+entry.file.filename().wstring();
        }
    }
    progress->StopProgressDialog();
    const auto result=(cancelled ? std::wstring(desktop::Tr(L"Lote interrompido.")) : std::wstring(desktop::Tr(L"Lote concluído."))) +
        L"\nSalvos: "+std::to_wstring(saved)+L"  ·  Já exportados: "+std::to_wstring(skipped)+
        L"  ·  Falhas: "+std::to_wstring(failed)+errors;
    MessageBoxW(owner,result.c_str(),L"Exportação em lote",MB_OK|(failed ? MB_ICONWARNING : MB_ICONINFORMATION));
    return savedCurrent;
}

bool ExportScene(HWND owner,const fs::path& converter,const fs::path& target,const claro::Model& model,
    const claro::Choices& active,std::wstring_view password)
{
    const auto groups=magic::SceneObjects(model.pieces);
    if (groups.size()<2)
        throw std::runtime_error("A cena atual não contém dois ou mais grupos exportáveis.");
    ComPtr<IProgressDialog> progress;
    if (FAILED(CoCreateInstance(CLSID_ProgressDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&progress))))
        throw std::runtime_error("Não foi possível abrir o acompanhamento da exportação.");
    progress->SetTitle(desktop::Tr(L"Exportar grupos da cena"));
    progress->StartProgressDialog(owner,nullptr,PROGDLG_MODAL|PROGDLG_AUTOTIME,nullptr);
    unsigned index=0, saved=0, failed=0;
    std::wstring errors;
    for (const auto& [group,count] : groups) {
        if (progress->HasUserCancelled())
            break;
        ++index;
        progress->SetProgress64(index-1,groups.size());
        const auto name=target.stem().wstring()+L" - Objeto "+std::to_wstring(index);
        progress->SetLine(1,name.c_str(),TRUE,nullptr);
        try {
            claro::Model selected;
            selected.sourceFormat=model.sourceFormat;
            for (const auto& piece : model.pieces)
                if (piece.sourceObject==group)
                    selected.pieces.push_back(piece);
            auto options=BatchOptions(QueueItem{target},selected,active,true);
            options.name=name;
            const auto path=AvailableName(target.parent_path(),name,target.extension().c_str());
            PublishModel(converter,path,options,model,password);
            ++saved;
        } catch (const std::exception& error) {
            if (++failed<=6)
                errors+=L"\n"+name+L": "+ErrorText(error);
        }
    }
    progress->StopProgressDialog();
    const auto status=L"Arquivos salvos: "+std::to_wstring(saved)+L" de "+std::to_wstring(groups.size())+
        (failed ? L"\nFalhas: "+std::to_wstring(failed)+errors : L"");
    MessageBoxW(owner,status.c_str(),desktop::Tr(L"Exportar grupos da cena"),MB_OK|(failed ? MB_ICONWARNING : MB_ICONINFORMATION));
    return saved!=0;
}

void Run()
{
    desktop::ReadLanguage();
    int count=0;
    const auto freeArguments=[](wchar_t** value){LocalFree(value);};
    const std::unique_ptr<wchar_t*,decltype(freeArguments)> args(CommandLineToArgvW(GetCommandLineW(),&count),freeArguments);
    std::vector<QueueItem> queue;
    std::size_t index=0;
    std::optional<claro::ImportedSource> current;
    claro::AuthorProfile author;
    const auto loadNext=[&] {
        current.reset();
        while (index<queue.size() && !current) {
            try {
                const auto& file=queue[index].file;
                const auto extension=file.extension();
                if (_wcsicmp(extension.c_str(),L".gsm")==0 || _wcsicmp(extension.c_str(),L".lcf")==0) {
                    current=magic::EditLibraryMetadata(nullptr,fs::absolute(file));
                    if (!current) ++index;
                    continue;
                }
                if (!OfferSketchUpSetup(nullptr,file)) { ++index; continue; }
                current=OpenModel(file);
            } catch (const std::exception& error) {
                const auto action=L"Não foi possível abrir "+queue[index].file.filename().wstring()+L".";
                Explain(nullptr,action.c_str(),error);
                ++index;
            }
        }
    };
    if (args && count>1) {
        for (int i=1;i<count;++i) {
            const std::wstring_view arg=args.get()[i];
            if (arg.rfind(L"--lang=",0)==0) desktop::SetLanguage(arg.substr(7));
            else queue.push_back({args.get()[i]});
        }
        loadNext();
    }

    for (;;) {
        claro::Choices choices;
        choices.author=author;
        if (!current) {
            claro::Model empty;
            claro::Configure(nullptr,empty,L"",choices);
        } else {
            auto& model=current->model;
            const auto title=current->file.stem().wstring();
            choices.sourceFile=current->file;
            choices.project=current->project;
            choices.name=ObjectName(current->file);
            choices.silhouette=false;
            if (const auto& project=current->project) {
                choices.name=project->name;
                choices.author=project->author;
                choices.silhouette=project->silhouette;
                choices.cleanMesh=project->clean;
                choices.detail=static_cast<claro::Detail>(project->detail);
                choices.refinedSymbols=project->refined;
                choices.originalDimensions=project->dimensions;
                choices.alignment=project->alignment;
                choices.region=project->region;
                choices.inputUnit=project->unit;
                choices.displayUnit=project->displayUnit;
                choices.proportional=project->proportional;
            }
            choices.fileBatch=queue.size()>1;
            choices.batchIndex=index+1;
            choices.batchTotal=queue.size();
            claro::Configure(nullptr,model,title,choices,1,index+1<queue.size(),true,
                [&](HWND owner,const claro::PrepareSave& prepare)->claro::SaveOutcome {
                try {
                    const auto target=AskOutput(owner,choices);
                    if (!target)
                        return {};
                    const auto converter=Library(target->format) ? magic::FindLibraryConverter(owner) :
                        std::optional<fs::path>(fs::path{});
                    if (!converter)
                        return {};
                    prepare(target->format);
                    const auto password=Library(target->format) && choices.protection
                        ? std::wstring_view(choices.protection->password) : std::wstring_view{};
                    if (target->separate)
                        return {ExportScene(owner,*converter,target->path,model,choices,password),false,true};
                    if (target->batch)
                        return {ExportBatch(owner,*converter,target->path.parent_path(),queue,index,model,
                            choices,target->path,password),true,true};
                    PublishModel(*converter,target->path,choices,model,password);
                    if (index<queue.size())
                        queue[index].saved[static_cast<unsigned>(choices.destination)]=true;
                    return {true,true};
                } catch (const std::exception& error) {
                    Explain(owner,L"Não foi possível salvar o modelo.",error);
                    return {};
                }
            });
            author=std::move(choices.author);
        }
        if (!choices.batchFiles.empty()) {
            queue.clear();
            queue.reserve(choices.batchFiles.size());
            for (auto& path : choices.batchFiles)
                queue.push_back({std::move(path)});
            index=0;
            loadNext();
        } else if (choices.input) {
            queue.clear();
            index=0;
            current=std::move(choices.input);
        } else if (choices.nextGroup && index+1<queue.size()) {
            ++index;
            loadNext();
        } else {
            return;
        }
    }
}

}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized)) {
        MessageBoxW(nullptr, L"Não foi possível inicializar os serviços do Windows.", Title, MB_OK | MB_ICONERROR);
        return 1;
    }
    int status = 0;
    try {
        Run();
    } catch (const std::exception& error) {
        Explain(nullptr, L"Não foi possível continuar.", error);
        status = 1;
    }
    CoUninitialize();
    return status;
}
