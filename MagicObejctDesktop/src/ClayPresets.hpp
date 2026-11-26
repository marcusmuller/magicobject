#pragma once

#include "Mesh.hpp"
#include <algorithm>
#include <cmath>

namespace desktop {

struct ClayPreset {
    const wchar_t* label;
    std::uint32_t color;
    double gloss;
    double metal;
    bool iridescent=false;
};

inline constexpr std::array ClayPresets{
    ClayPreset{L"Argila natural",0xd6c9ba,.15,0},
    ClayPreset{L"Porcelana",0xe6e5f1,.58,0},
    ClayPreset{L"Lavanda",0xb0abdb,.18,0},
    ClayPreset{L"Sálvia",0x8bb6a7,.24,0},
    ClayPreset{L"Terracota",0xc6846e,.28,0},
    ClayPreset{L"Grafite",0x444958,.34,0},
    ClayPreset{L"Cobre",0xb06b41,.68,.85},
    ClayPreset{L"Ouro",0xe8bf5c,.70,.85},
    ClayPreset{L"Cromo",0xd5dce9,.95,1},
    ClayPreset{L"Prata acetinada",0xb9c3ce,.50,.9},
    ClayPreset{L"Bronze",0x898052,.43,.76},
    ClayPreset{L"Ônix",0x232637,.78,.30},
    ClayPreset{L"Laca vermelha",0xbd1528,.82,0},
    ClayPreset{L"Verde esmeralda",0x31894a,.67,0},
    ClayPreset{L"Azul perolado",0x4e78c5,.69,.41},
    ClayPreset{L"Rosa acetinado",0xbb8090,.44,0},
    ClayPreset{L"Violeta escuro",0x3c395d,.50,.12},
    ClayPreset{L"Iridescente",0x70b9d6,.78,.5,true}
};

inline std::uint32_t ClayShade(const ClayPreset& preset,claro::Vec3 normal,claro::Vec3 toward,
    claro::Vec3 light,claro::Vec3 half)
{
    using claro::Dot;
    if (Dot(normal,toward)<0) normal=normal*-1;
    const double facing=std::clamp(Dot(normal,toward),0.,1.);
    const double diffuse=.37+.63*std::clamp(Dot(normal,light),0.,1.);
    const double spot=std::pow(std::clamp(Dot(normal,half),0.,1.),4+72*preset.gloss);
    const double rim=(1-facing)*(1-facing);
    const double environment=std::clamp(.45+.65*Dot(normal,light)+.55*rim,.08,1.);
    const auto channel=[&](int shift,double tint,double hue) {
        const double base=double((preset.color>>shift)&255)/255.;
        const double lit=base*(diffuse*(1-preset.metal)+environment*preset.metal);
        const double reflected=spot*preset.gloss*(.78*(1-preset.metal)+(.42+.46*base)*preset.metal);
        const double pearl=preset.iridescent ? .48*(hue-.4)*(.35+.65*rim) : 0.;
        return static_cast<std::uint32_t>(255*std::clamp(lit+reflected+rim*tint+pearl,0.,1.));
    };
    return (channel(16,.04,1-facing)<<16)|(channel(8,.06,facing)<<8)|
        channel(0,.10,1-std::abs(2*facing-1));
}

}
