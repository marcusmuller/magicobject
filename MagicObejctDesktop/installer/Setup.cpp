#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <thread>
#include "../src/DesktopVisuals.hpp"
#include "../src/Version.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <cwctype>
#include <algorithm>
#include <cstdint>

namespace {
namespace fs=std::filesystem;
constexpr auto& Title=desktop::Title;
constexpr wchar_t RegistryRoot[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\";
constexpr wchar_t AppFile[]=L"MagicObejctDesktop.exe";
constexpr wchar_t Manifest[]=L".magicobject-files";
constexpr wchar_t Uninstaller[]=L"Desinstalar MagicObject.exe";
constexpr const wchar_t* Tags[]{L"pt",L"en",L"es"};
constexpr const wchar_t* Target[]{L"Pasta de instalação",L"Installation folder",L"Carpeta de instalación"};
constexpr const wchar_t* Browse[]{L"Procurar…",L"Browse…",L"Buscar…"};
constexpr const wchar_t* Install[]{L"Instalar",L"Install",L"Instalar"};
constexpr const wchar_t* Cancel[]{L"Cancelar",L"Cancel",L"Cancelar"};
constexpr const wchar_t* Done[]{L"Instalação concluída.",L"Installation complete.",L"Instalación completada."};
constexpr const wchar_t* Failed[]{L"Não foi possível instalar. Confira o acesso à pasta e feche o MagicObject.",L"Installation failed. Check folder access and close MagicObject.",L"No se pudo instalar. Comprueba el acceso a la carpeta y cierra MagicObject."};
constexpr const wchar_t* Run[]{L"Abrir",L"Open",L"Abrir"};
constexpr const wchar_t* DesktopLink[]{L"Criar atalho na área de trabalho",L"Create a desktop shortcut",L"Crear acceso directo en el escritorio"};
constexpr const wchar_t* ConfigureSkp[]{L"Configurar importação de SKP após instalar",L"Set up SKP import after installation",L"Configurar la importación SKP después de instalar"};
constexpr const wchar_t* SkpSetupError[]{
    L"MagicObject instalado. Abra Ferramentas\\SKP\\Configurar-SKP.cmd.",
    L"MagicObject installed. Open Ferramentas\\SKP\\Configurar-SKP.cmd.",
    L"MagicObject instalado. Abre Ferramentas\\SKP\\Configurar-SKP.cmd."};
constexpr const wchar_t* Remove[]{L"Desinstalar",L"Uninstall",L"Desinstalar"};
constexpr const wchar_t* Removed[]{L"MagicObject desinstalado.",L"MagicObject was uninstalled.",L"MagicObject se ha desinstalado."};
constexpr const wchar_t* RemovalError[]{L"Feche o MagicObject e tente novamente.",L"Close MagicObject and try again.",L"Cierra MagicObject e inténtalo de nuevo."};
constexpr const wchar_t* RemovalPrompt[]{L"Remover o MagicObject deste computador?",L"Remove MagicObject from this computer?",L"¿Desinstalar MagicObject de este equipo?"};
HWND combo{},pathBox{},pathLabel{},browseButton{},installButton{},cancelButton{},languageLabel{},status{},progress{},desktopLink{},skpSetup{};
HFONT uiFont{},titleFont{},smallFont{};
bool busy=false,installed=false,uninstalling=false;
fs::path destination;
constexpr UINT InstallFinished=WM_APP+1;
constexpr COLORREF Background=RGB(245,248,252), Card=RGB(255,255,255), Ink=RGB(26,42,63), Muted=RGB(75,96,121);
HBRUSH fieldBackground{},windowBackground{};
constexpr const wchar_t* LanguageTitle[]{L"Idioma do aplicativo",L"App language",L"Idioma de la aplicación"};
constexpr const wchar_t* Description[]{L"Instalação para Windows x64",L"Windows x64 installation",L"Instalación para Windows x64"};
constexpr const wchar_t* Working[]{L"Instalando o MagicObject Desktop…",L"Installing MagicObject Desktop…",L"Instalando MagicObject Desktop…"};
constexpr const wchar_t* Close[]{L"Concluir",L"Done",L"Finalizar"};
HINSTANCE instance{};
int language=0;

fs::path KnownFolder(REFKNOWNFOLDERID id)
{
    PWSTR value=nullptr;
    if (FAILED(SHGetKnownFolderPath(id,0,nullptr,&value))) return {};
    fs::path result(value);
    CoTaskMemFree(value);
    return result;
}

std::wstring RegistrationKey(const fs::path& dir)
{
    uint64_t hash=14695981039346656037ull;
    const auto path=dir.filename().empty() ? dir.parent_path() : dir;
    for (auto c : path.wstring()) {
        hash^=static_cast<unsigned int>(std::towlower(c));
        hash*=1099511628211ull;
    }
    return std::wstring(RegistryRoot)+L"MagicObject Desktop-"+std::to_wstring(hash);
}

fs::path ShortcutPath(REFKNOWNFOLDERID id)
{
    auto folder=KnownFolder(id);
    return folder.empty() ? fs::path{} : folder/L"MagicObject Desktop.lnk";
}

bool AddShortcut(const fs::path& installed,REFKNOWNFOLDERID folder)
{
    const auto path=ShortcutPath(folder);
    if (path.empty()) return false;
    IShellLinkW* link=nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))) return false;
    link->SetPath((installed/L"MagicObejctDesktop.exe").c_str());
    link->SetWorkingDirectory(installed.c_str());
    link->SetDescription(Title);
    IPersistFile* file=nullptr;
    bool saved=false;
    if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
        saved=SUCCEEDED(file->Save(path.c_str(),TRUE));
        file->Release();
    }
    link->Release();
    return saved;
}

void RemoveShortcut(const fs::path& installed,REFKNOWNFOLDERID folder)
{
    const auto path=ShortcutPath(folder);
    if (path.empty()) return;
    IShellLinkW* link=nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))) return;
    IPersistFile* file=nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
        wchar_t target[32768]{};
        if (SUCCEEDED(file->Load(path.c_str(),STGM_READ)) &&
                SUCCEEDED(link->GetPath(target,ARRAYSIZE(target),nullptr,SLGP_RAWPATH)) &&
                _wcsicmp(target,(installed/AppFile).c_str())==0)
            DeleteFileW(path.c_str());
        file->Release();
    }
    link->Release();
}

bool Register(const fs::path& dir)
{
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER,RegistrationKey(dir).c_str(),0,nullptr,0,KEY_SET_VALUE,
            nullptr,&key,nullptr)!=ERROR_SUCCESS)
        return false;
    const auto value=[&](const wchar_t* name,const std::wstring& data) {
        return RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(data.c_str()),
            static_cast<DWORD>((data.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
    };
    const auto command=L"\""+(dir/Uninstaller).wstring()+L"\"";
    const bool ok=value(L"DisplayName",L"MagicObject Desktop") && value(L"DisplayVersion",desktop::Version)
        && value(L"Publisher",L"MagicObject") && value(L"InstallLocation",dir.wstring())
        && value(L"UninstallString",command) && value(L"QuietUninstallString",command+L" --quiet")
        && value(L"DisplayIcon",(dir/AppFile).wstring()) && value(L"URLInfoAbout",desktop::Repository);
    DWORD yes=1;
    for (auto name:{L"NoModify",L"NoRepair"})
        RegSetValueExW(key,name,0,REG_DWORD,reinterpret_cast<const BYTE*>(&yes),sizeof(yes));
    RegCloseKey(key);
    return ok;
}

bool WriteResource(int id,const fs::path& path)
{
    const auto data=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);
    const auto bytes=data ? static_cast<const char*>(LockResource(LoadResource(instance,data))) : nullptr;
    if (!bytes) return false;
    std::ofstream output(path,std::ios::binary);
    return bool(output.write(bytes,SizeofResource(instance,data)).flush());
}

bool SafeFile(const fs::path& base,const fs::path& rel)
{
    if (rel.empty() || rel.has_root_path()) return false;
    fs::path probe=base;
    for (const auto& part : rel) {
        if (part==L".." || part==L"." || part==L"" || part.wstring().find(L':')!=std::wstring::npos) return false;
        probe/=part;
        const auto flags=GetFileAttributesW(probe.c_str());
        if (flags!=INVALID_FILE_ATTRIBUTES && (flags&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    }
    return true;
}

bool Extract(const fs::path& dir, const fs::path& archive)
{
    wchar_t system[MAX_PATH]{};
    if (!GetSystemDirectoryW(system,MAX_PATH)) return false;
    const auto tar=fs::path(system)/L"tar.exe";
    auto command=L"\""+tar.wstring()+L"\" -xf \""+archive.wstring()+L"\" -C \""+dir.wstring()+L"\"";
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(tar.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process)) return false;
    WaitForSingleObject(process.hProcess,INFINITE);
    DWORD code=1;
    GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code==0;
}

fs::path Executable()
{
    std::wstring path(32768,L'\0');
    const auto size=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    return size && size<path.size() ? fs::path(path.substr(0,size)) : fs::path{};
}

bool Launch(const fs::path& program,std::wstring arguments={},int show=SW_SHOWNORMAL)
{
    const auto folder=program.parent_path();
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",program.c_str(),arguments.c_str(),folder.c_str(),show))>32;
}

bool Deploy(const fs::path& dir,bool shortcuts,bool desktop,bool portable)
{
    if (!dir.is_absolute() || dir==dir.root_path()) return false;
    try {
        if (fs::exists(dir) && (!fs::is_directory(dir) ||
                (GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT))) return false;
        if (fs::exists(dir) && !fs::is_empty(dir) &&
            !(SafeFile(dir,AppFile) && fs::is_regular_file(dir/AppFile) && fs::is_regular_file(dir/L"LEIA-ME.txt")))
            return false;
        fs::create_directories(dir.parent_path());
        const auto stage=dir.parent_path()/(L".MagicObject-setup-"+std::to_wstring(GetCurrentProcessId()));
        if (!fs::create_directory(stage)) return false;
        struct Clean {
            fs::path dir;
            bool keep=false;
            ~Clean() { if (!keep) { std::error_code ignored; fs::remove_all(dir,ignored); } }
        } clean{stage};
        const auto payload=stage/L"files";
        fs::create_directory(payload);
        const auto archive=stage/L"payload.zip";
        if (!WriteResource(1,archive) || !Extract(payload,archive) || !fs::is_regular_file(payload/AppFile))
            return false;
        {
            std::wofstream config(payload/L"language.cfg");
            if (!(config<<Tags[language]<<L'\n').flush()) return false;
        }
        if (!portable && !WriteResource(2,payload/Uninstaller)) return false;
        std::vector<fs::path> files;
        for (const auto& item : fs::recursive_directory_iterator(payload))
            if (item.is_regular_file())
                files.push_back(item.path().lexically_relative(payload));
        if (!portable) {
            std::ofstream manifest(payload/Manifest,std::ios::binary);
            for (const auto& rel : files) manifest<<rel.generic_u8string()<<'\n';
            if (!manifest.flush()) return false;
            files.push_back(Manifest);
        }
        for (const auto& rel : files)
            if (!SafeFile(dir,rel) || (fs::exists(dir/rel) && !fs::is_regular_file(dir/rel)))
                return false;
        const auto backup=stage/L"backup";
        struct Entry { fs::path file; bool saved=false, copied=false; };
        std::vector<Entry> changed;
        try {
            for (const auto& rel : files) {
                auto& item=changed.emplace_back(Entry{rel});
                fs::create_directories((dir/rel).parent_path());
                if (fs::exists(dir/rel)) {
                    fs::create_directories((backup/rel).parent_path());
                    fs::rename(dir/rel,backup/rel);
                    item.saved=true;
                }
                fs::rename(payload/rel,dir/rel);
                item.copied=true;
            }
            if (!portable && !Register(dir)) throw std::runtime_error("registration");
        } catch (...) {
            std::error_code ignored;
            for (auto it=changed.rbegin();it!=changed.rend();++it) {
                if (it->copied) fs::remove(dir/it->file,ignored);
                if (it->saved) {
                    fs::rename(backup/it->file,dir/it->file,ignored);
                    if (ignored) clean.keep=true;
                }
            }
            return false;
        }
        if (!portable && shortcuts) AddShortcut(dir,FOLDERID_Programs);
        if (!portable && desktop) AddShortcut(dir,FOLDERID_Desktop);
        return true;
    } catch (const fs::filesystem_error&) { return false; }
}

bool Uninstall(const fs::path& dir)
{
    if (!dir.is_absolute() || dir==dir.root_path() || !fs::is_directory(dir) ||
        (GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT) || !SafeFile(dir,Manifest)) return false;
    // Only paths recorded by Setup are eligible. Projects or other files survive.
    try {
        std::ifstream input(dir/Manifest,std::ios::binary);
        if (!input) return false;
        std::vector<fs::path> files;
        for (std::string line;std::getline(input,line);) {
            const auto rel=fs::u8path(line);
            if (!SafeFile(dir,rel) || (fs::exists(dir/rel) && !fs::is_regular_file(dir/rel))) return false;
            files.push_back(rel);
        }
        input.close();
        if (std::find(files.begin(),files.end(),fs::path(AppFile))==files.end() ||
            std::find(files.begin(),files.end(),fs::path(Uninstaller))==files.end()) return false;
        if (fs::exists(dir/AppFile)) fs::remove(dir/AppFile); // Detect a running app before removing anything else.
        for (const auto& rel : files) {
            if (rel!=AppFile) fs::remove(dir/rel);
            for (auto folder=(dir/rel).parent_path();folder!=dir;folder=folder.parent_path()) {
                if (!fs::is_directory(folder) || !fs::is_empty(folder)) break;
                fs::remove(folder);
            }
        }
        fs::remove(dir/Manifest);
        if (fs::is_empty(dir)) fs::remove(dir);
        RegDeleteKeyW(HKEY_CURRENT_USER,RegistrationKey(dir).c_str());
        RemoveShortcut(dir,FOLDERID_Programs);
        RemoveShortcut(dir,FOLDERID_Desktop);
        return true;
    } catch (const fs::filesystem_error&) { return false; }
}

void ApplyLanguage()
{
    SetWindowTextW(languageLabel,LanguageTitle[language]);
    SetWindowTextW(pathLabel,Target[language]);
    SetWindowTextW(browseButton,Browse[language]);
    SetWindowTextW(installButton,uninstalling ? Remove[language] : Install[language]);
    SetWindowTextW(cancelButton,Cancel[language]);
    SetWindowTextW(desktopLink,DesktopLink[language]);
    SetWindowTextW(skpSetup,ConfigureSkp[language]);
}

HWND Field(HWND window,const wchar_t* cls,const wchar_t* caption,DWORD style,int id,int x,int y,int w,int h)
{
    auto control=CreateWindowW(cls,caption,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);
    SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(uiFont),TRUE);
    return control;
}

LRESULT CALLBACK WindowProc(HWND window,UINT message,WPARAM w,LPARAM l)
{
    switch (message) {
    case WM_CREATE: {
        desktop::SetDialogTheme(window,false);
        uiFont=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        titleFont=CreateFontW(-27,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        smallFont=CreateFontW(-14,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        fieldBackground=CreateSolidBrush(Card);
        windowBackground=CreateSolidBrush(Background);
        languageLabel=Field(window,L"STATIC",L"",0,0,48,153,190,23);
        combo=Field(window,L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST,101,48,180,238,135);
        SetWindowTheme(combo,L"Explorer",nullptr);
        for (auto label:{L"Português (Brasil)",L"English",L"Español"})
            SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
        SendMessageW(combo,CB_SETCURSEL,language,0);
        pathLabel=Field(window,L"STATIC",L"",0,0,48,230,450,22);
        const auto defaultPath=KnownFolder(FOLDERID_LocalAppData)/L"Programs"/L"MagicObject Desktop";
        pathBox=Field(window,L"EDIT",defaultPath.c_str(),WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,104,48,258,434,30);
        SendMessageW(pathBox,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(10,10));
        browseButton=Field(window,L"BUTTON",L"",WS_TABSTOP|BS_OWNERDRAW,102,495,255,123,34);
        desktopLink=Field(window,L"BUTTON",L"",WS_TABSTOP|BS_AUTOCHECKBOX,105,48,302,555,24);
        skpSetup=Field(window,L"BUTTON",L"",WS_TABSTOP|BS_AUTOCHECKBOX,106,48,327,555,24);
        status=Field(window,L"STATIC",L"",SS_LEFT,0,32,364,620,25);
        SendMessageW(status,WM_SETFONT,reinterpret_cast<WPARAM>(smallFont),TRUE);
        progress=Field(window,PROGRESS_CLASSW,L"",PBS_MARQUEE,0,32,403,322,10);
        ShowWindow(progress,SW_HIDE);
        cancelButton=Field(window,L"BUTTON",L"",WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,372,390,117,38);
        installButton=Field(window,L"BUTTON",L"",WS_TABSTOP|BS_OWNERDRAW,IDOK,501,390,125,38);
        if (uninstalling)
            for (auto control : {combo,pathBox,pathLabel,languageLabel,browseButton,desktopLink,skpSetup}) ShowWindow(control,SW_HIDE);
        ApplyLanguage();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        const auto dc=BeginPaint(window,&paint);
        RECT r{};
        GetClientRect(window,&r);
        FillRect(dc,&r,windowBackground);
        desktop::Glass(dc,{24,20,642,118},RGB(226,238,252),RGB(172,194,225),18.f);
        const auto border=CreatePen(PS_SOLID,1,RGB(199,213,231));
        const auto priorPen=SelectObject(dc,border);
        const auto priorBrush=SelectObject(dc,fieldBackground);
        RoundRect(dc,24,132,642,uninstalling ? 232 : 357,22,22);
        SelectObject(dc,priorBrush);
        SelectObject(dc,priorPen);
        DeleteObject(border);
        desktop::DrawMark(dc,43,44,46);
        SetBkMode(dc,TRANSPARENT);
        const auto prior=SelectObject(dc,titleFont);
        SetTextColor(dc,Ink);
        constexpr wchar_t product[]=L"MagicObject Desktop";
        TextOutW(dc,106,44,product,ARRAYSIZE(product)-1);
        SelectObject(dc,smallFont);
        SetTextColor(dc,Muted);
        auto subtitle=std::wstring(uninstalling ? Remove[language] : Description[language])+L"  ·  "+desktop::Version;
        TextOutW(dc,107,79,subtitle.c_str(),static_cast<int>(subtitle.size()));
        if (uninstalling) {
            SetTextColor(dc,Ink);
            TextOutW(dc,46,170,RemovalPrompt[language],static_cast<int>(wcslen(RemovalPrompt[language])));
        }
        SelectObject(dc,prior);
        EndPaint(window,&paint);
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        const auto dc=reinterpret_cast<HDC>(w);
        const auto child=reinterpret_cast<HWND>(l);
        const bool plain=child==status;
        SetTextColor(dc,Ink);
        SetBkColor(dc,plain ? Background : Card);
        return reinterpret_cast<LRESULT>(plain ? windowBackground : fieldBackground);
    }
    case WM_DRAWITEM:
        desktop::DialogButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l),false,
            w==102 || (installed && !uninstalling && w==IDOK) ? desktop::Icon::Open :
            w==IDOK ? desktop::Icon::Check : desktop::Icon::None,w==IDOK);
        return TRUE;
    case WM_CLOSE:
        if(!busy) DestroyWindow(window);
        return 0;
    case InstallFinished:
        busy=false;
        installed=w!=0;
        SendMessageW(progress,PBM_SETMARQUEE,FALSE,0);
        ShowWindow(progress,SW_HIDE);
        SetWindowTextW(status,uninstalling ? (installed ? Removed[language] : RemovalError[language]) :
            (installed ? Done[language] : Failed[language]));
        EnableWindow(installButton,TRUE);
        if(installed) {
            SetWindowTextW(installButton,uninstalling ? Close[language] : Run[language]);
            SetWindowTextW(cancelButton,Close[language]);
            ShowWindow(cancelButton,uninstalling ? SW_HIDE : SW_SHOW);
            EnableWindow(cancelButton,TRUE);
            if (!uninstalling && l && !Launch(destination/L"Ferramentas"/L"SKP"/L"Configurar-SKP.cmd"))
                SetWindowTextW(status,SkpSetupError[language]);
        } else {
            for(auto control : {combo,pathBox,browseButton,cancelButton,desktopLink,skpSetup}) EnableWindow(control,TRUE);
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(w)==101 && HIWORD(w)==CBN_SELCHANGE) {
            language=static_cast<int>(SendMessageW(combo,CB_GETCURSEL,0,0));
            ApplyLanguage();
            InvalidateRect(window,nullptr,FALSE);
        } else if (LOWORD(w)==102) {
            IFileOpenDialog* picker=nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker)))) {
                picker->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM);
                picker->SetTitle(Target[language]);
                IShellItem* item=nullptr;
                if (SUCCEEDED(picker->Show(window)) && SUCCEEDED(picker->GetResult(&item))) {
                    PWSTR value=nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&value))) {
                        auto selected=fs::path(value);
                        if (selected.filename()!=L"MagicObject Desktop") selected/=L"MagicObject Desktop";
                        SetWindowTextW(pathBox,selected.c_str());
                        CoTaskMemFree(value);
                    }
                    item->Release();
                }
                picker->Release();
            }
        } else if (LOWORD(w)==IDCANCEL) { if(!busy) DestroyWindow(window); }
        else if (LOWORD(w)==IDOK) {
            if(busy) return 0;
            if(installed) {
                if (uninstalling || Launch(destination/AppFile)) DestroyWindow(window);
                return 0;
            }
            if (!uninstalling) {
                std::wstring text(GetWindowTextLengthW(pathBox)+1,L'\0');
                text.resize(GetWindowTextW(pathBox,text.data(),static_cast<int>(text.size())));
                destination=fs::path(text).lexically_normal();
            }
            const bool desktop=SendMessageW(desktopLink,BM_GETCHECK,0,0)==BST_CHECKED;
            const bool configureSkp=!uninstalling && SendMessageW(skpSetup,BM_GETCHECK,0,0)==BST_CHECKED;
            busy=true;
            for(auto control : {combo,pathBox,browseButton,cancelButton,installButton,desktopLink,skpSetup}) EnableWindow(control,FALSE);
            SetWindowTextW(status,uninstalling ? Remove[language] : Working[language]);
            ShowWindow(progress,SW_SHOW);
            SendMessageW(progress,PBM_SETMARQUEE,TRUE,30);
            try {
                std::thread([window,dir=destination,desktop,configureSkp] {
                    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
                    bool ok=false;
                    try { ok=uninstalling ? Uninstall(dir) : Deploy(dir,true,desktop,false); } catch (...) {}
                    if(SUCCEEDED(com)) CoUninitialize();
                    PostMessageW(window,InstallFinished,ok,configureSkp);
                }).detach();
            } catch (...) {
                PostMessageW(window,InstallFinished,FALSE,0);
            }
        }
        return 0;
    case WM_DESTROY:
        for(auto font : {uiFont,titleFont,smallFont}) DeleteObject(font);
        DeleteObject(windowBackground);
        DeleteObject(fieldBackground);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window,message,w,l);
}
}

int WINAPI wWinMain(HINSTANCE module,HINSTANCE,PWSTR,int show)
{
    instance=module;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int count=0;
    auto arguments=CommandLineToArgvW(GetCommandLineW(),&count);
    fs::path dir;
    fs::path removal;
    bool quiet=false,portable=false,startApp=false,cleanupInstaller=false;
    DWORD waitPid=0;
    for (int i=1;arguments && i<count;++i) {
        std::wstring arg=arguments[i];
        if (arg==L"--quiet") quiet=true;
        if (arg==L"--portable") portable=true;
        if (arg==L"--launch") startApp=true;
        if (arg==L"--cleanup-installer") cleanupInstaller=true;
        if (arg.rfind(L"--dir=",0)==0) dir=arg.substr(6);
        if (arg.rfind(L"--remove-from=",0)==0) removal=arg.substr(14);
        if (arg.rfind(L"--wait-pid=",0)==0) waitPid=wcstoul(arg.c_str()+11,nullptr,10);
        for (int j=0;j<3;++j) if (arg==std::wstring(L"--lang=")+Tags[j]) language=j;
    }
    if (arguments) LocalFree(arguments);
    const auto modulePath=Executable();
    if (waitPid) {
        if (const auto parent=OpenProcess(SYNCHRONIZE,FALSE,waitPid)) {
            const auto result=WaitForSingleObject(parent,120000);
            CloseHandle(parent);
            if (result!=WAIT_OBJECT_0) return 1;
        }
    }
    if (_wcsicmp(modulePath.filename().c_str(),Uninstaller)==0 && removal.empty()) {
        const auto own=modulePath.parent_path();
        std::ifstream config(own/L"language.cfg");
        std::string tag;
        config>>tag;
        const auto temp=fs::temp_directory_path()/(L"MagicObject-uninstall-"+std::to_wstring(GetCurrentProcessId())+L".exe");
        if (!CopyFileW(modulePath.c_str(),temp.c_str(),TRUE)) return 1;
        const auto flags=std::wstring(L"--remove-from=\"")+own.wstring()+L"\" --wait-pid="+std::to_wstring(GetCurrentProcessId())
            +L" --lang="+(tag=="es" ? L"es" : tag=="en" ? L"en" : L"pt")+(quiet ? L" --quiet" : L"");
        return Launch(temp,flags,quiet ? SW_HIDE : SW_SHOWNORMAL) ? 0 : 1;
    }
    uninstalling=!removal.empty() && modulePath.filename().wstring().rfind(L"MagicObject-uninstall-",0)==0;
    if (uninstalling) destination=removal.lexically_normal();
    if (quiet) {
        const bool result=uninstalling ? Uninstall(destination) : Deploy(dir.lexically_normal(),false,false,portable);
        if (result && startApp && !uninstalling) Launch(dir/AppFile);
        if (!result && cleanupInstaller) MessageBoxW(nullptr,Failed[language],Title,MB_OK|MB_ICONWARNING);
        if (uninstalling || (cleanupInstaller && modulePath.filename().wstring().rfind(L"MagicObject-update-",0)==0))
            MoveFileExW(modulePath.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
        CoUninitialize();
        return result ? 0 : 1;
    }
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    WNDCLASSW cls{};
    cls.lpfnWndProc=WindowProc;
    cls.hInstance=instance;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hbrBackground=nullptr;
    cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
    cls.lpszClassName=L"MagicObjectSetup";
    RegisterClassW(&cls);
    HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,Title,
        WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,680,478,nullptr,nullptr,instance,nullptr);
    if (!window) { CoUninitialize(); return 1; }
    ShowWindow(window,show);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (!IsDialogMessageW(window,&msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    CoUninitialize();
    if (uninstalling) MoveFileExW(modulePath.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
    return 0;
}
