#pragma once

#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <stdexcept>
#include "Language.hpp"
#include "SketchUpPaths.hpp"

inline std::filesystem::path SketchUpProgramFolder()
{
    std::wstring module(32768,L'\0');
    const auto length=GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()));
    if (!length || length >= module.size())
        return {};
    module.resize(length);
    return std::filesystem::path(module).parent_path();
}

inline bool SketchUpReaderMissing(const std::filesystem::path& path)
{
    if (_wcsicmp(path.extension().c_str(), L".skp") != 0)
        return false;
    const auto app=SketchUpProgramFolder();
    if (app.empty()) return true;
    const auto folder=app/L"SKP-Trimble";
    for (const auto* name : {L"SketchUpReader.exe", L"SketchUpAPI.dll", L"SketchUpCommonPreferences.dll"}) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(folder / name, error)) return true;
    }
    return false;
}

inline void RequireSketchUpReader(const std::filesystem::path& path)
{
    if (SketchUpReaderMissing(path))
        throw std::runtime_error("Os componentes do SketchUp estão ausentes. Use Tools\\SKP\\Configure-SKP.cmd com o ZIP oficial da Trimble ou importe o modelo em DAE.");
}

inline bool OfferSketchUpSetup(HWND owner,const std::filesystem::path& path)
{
    if (!SketchUpReaderMissing(path)) return true;
    if (MessageBoxW(owner,desktop::Tr(L"Os componentes do SketchUp estão ausentes. Para abrir este SKP, configure o leitor com o ZIP oficial da Trimble. Você também pode importar um DAE.\n\nConfigurar agora a importação experimental de SKP?"),
            desktop::Tr(L"Importação de SKP"),MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)!=IDYES)
        return false;
    const auto app=SketchUpProgramFolder();
    const auto script=FindSketchUpSetupScript(app);
    std::error_code error;
    wchar_t system[MAX_PATH]{};
    if (!app.empty() && std::filesystem::is_regular_file(script,error) && GetSystemDirectoryW(system,ARRAYSIZE(system))) {
        const auto powershell=std::filesystem::path(system)/L"WindowsPowerShell"/L"v1.0"/L"powershell.exe";
        const auto args=L"-NoProfile -Sta -ExecutionPolicy Bypass -File \""+script.wstring()+L"\" -Graphical -InstallTools -Language "+desktop::LanguageTag();
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",powershell.c_str(),args.c_str(),app.c_str(),SW_HIDE))>32) return false;
    }
    MessageBoxW(owner,desktop::Tr(L"O configurador não está disponível nesta instalação. Repare o MagicObject pelo instalador da beta ou extraia o ZIP portátil completo."),
        desktop::Tr(L"Importação de SKP"),MB_OK|MB_ICONINFORMATION);
    return false;
}
