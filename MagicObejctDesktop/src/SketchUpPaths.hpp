#pragma once

#include <filesystem>

inline std::filesystem::path FindSketchUpSetupScript(const std::filesystem::path& app)
{
    if (app.empty()) return {};
    const auto current=app/L"Tools"/L"SKP"/L"Configure-SKP.ps1";
    const auto legacy=app/L"Ferramentas"/L"SKP"/L"Configurar-SKP.ps1";
    for (const auto& candidate:{current,legacy}) {
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate,error)) return candidate;
    }
    return {};
}
