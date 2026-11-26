#pragma once

#include <windows.h>
#include <filesystem>
#include <stdexcept>

inline void RequireSketchUpReader(const std::filesystem::path& path)
{
    if (_wcsicmp(path.extension().c_str(), L".skp") != 0)
        return;
    std::wstring module(32768,L'\0');
    const auto length=GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()));
    if (!length || length >= module.size())
        throw std::runtime_error("Não foi possível localizar o executável do MagicObejct Desktop.");
    module.resize(length);
    const auto folder = std::filesystem::path(module).parent_path() / L"SKP-Trimble";
    for (const auto* name : {L"SketchUpReader.exe", L"SketchUpAPI.dll", L"SketchUpCommonPreferences.dll"}) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(folder / name, error))
            throw std::runtime_error("Para abrir SKP, configure o leitor opcional da Trimble. Consulte os pré-requisitos do MagicObject ou exporte o modelo como DAE, FBX ou OBJ.");
    }
}

