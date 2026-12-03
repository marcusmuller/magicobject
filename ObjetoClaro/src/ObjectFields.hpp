#pragma once

#include <initializer_list>

namespace claro {

struct ObjectField {
    const char* key;
    const char* label;
    int type;
    bool supplementary = false;
    const char* options = nullptr;
};

// Type 0 is common; -1 is commercial identification (all types except vegetation).
inline constexpr const char* ObjectTypes[]{"Genérico", "Vegetação", "Mobiliário", "Iluminação",
    "Mobiliário urbano", "Eletros", "Ponto elétrico", "Ponto hidráulico"};

inline constexpr ObjectField ObjectFields[]{
    {"mo_spec","Código de especificação",0},
    {"mo_desc","Descrição curta",0},
    {"mo_link","Link da ficha técnica",0},
    {"mo_notes","Observações",0},
    {"mo_brand","Marca",-1},
    {"mo_product","Modelo",-1},
    {"mo_ref","Cód. de referência",-1},
    {"mo_supplier","Fabricante ou fornecedor",-1},
    {"mo_use","Uso ou função",1},
    {"mo_material","Material principal",1},
    {"mo_finish","Acabamento",1},
    {"mo_care","Instalação ou manutenção",1,true},
    {"mo_popular","Nome popular",2},
    {"mo_species","Nome científico",2},
    {"mo_origin","Origem na região do projeto",2,false,"Nativa da região|Exótica à região|A confirmar"},
    {"mo_climate","Clima indicado",2,false,"Tropical|Subtropical|Temperado|Árido ou semiárido|Outro"},
    {"mo_size","Porte",2,false,"Forração|Arbusto|Pequeno porte|Médio porte|Grande porte"},
    {"mo_sun","Luminosidade",2,false,"Sol pleno|Meia-sombra|Sombra"},
    {"mo_plant_height","Altura adulta (m)",2,true},
    {"mo_canopy","Diâmetro da copa adulta (m)",2,true},
    {"mo_spacing","Espaçamento (m)",2,true},
    {"mo_water","Necessidade de irrigação",2,true,"Baixa|Moderada|Alta"},
    {"mo_stock","Tamanho da muda",2,true},
    {"mo_planting","Tipo de plantio",2,true,"Vaso|Solo"},
    {"mo_furniture","Tipo de móvel",3},
    {"mo_fm_material","Material do móvel",3},
    {"mo_fm_finish","Acabamento do móvel",3},
    {"mo_fm_mount","Instalação do móvel",3,false,"Livre|Fixa|Embutida"},
    {"mo_seats","Capacidade de assentos",3,true},
    {"mo_seat_height","Altura do assento (cm)",3,true},
    {"mo_access","Requisitos de acessibilidade",3,true},
    {"mo_clearance","Folgas de uso",3,true},
    {"mo_fixture","Tipo de luminária",4},
    {"mo_light_mount","Montagem da luminária",4,false,"Embutida|Sobreposta|Pendente|Trilho|Parede|Piso ou poste"},
    {"mo_watts","Potência total da luminária (W)",4},
    {"mo_lumens","Fluxo da luminária (lm)",4},
    {"mo_cct","Temperatura de cor (K)",4},
    {"mo_cri","IRC (Ra)",4},
    {"mo_beam","Ângulo do facho (°)",4,true},
    {"mo_lv","Tensão da luminária (V)",4,true},
    {"mo_ip","Grau IP",4,true},
    {"mo_dimming","Dimerização",4,true,"Sim|Não"},
    {"mo_protocol","Protocolo de controle",4,true},
    {"mo_ies","Link fotométrico IES ou LDT",4,true},
    {"mo_urban","Tipo de peça urbana",5},
    {"mo_urban_mat","Material da peça urbana",5},
    {"mo_urban_finish","Acabamento da peça urbana",5},
    {"mo_fastener","Fixação",5},
    {"mo_base","Tipo de base",5},
    {"mo_urban_capacity","Capacidade da peça",5,true},
    {"mo_urban_access","Área livre ou transferência",5,true},
    {"mo_exposure","Resistência à exposição",5,true},
    {"mo_urban_care","Manutenção",5,true},
    {"mo_appliance","Tipo de equipamento",6},
    {"mo_ap_mount","Instalação do eletro",6,false,"Livre|Embutida"},
    {"mo_ap_voltage","Tensão do eletro (V)",6},
    {"mo_ap_power","Potência nominal do eletro (W)",6},
    {"mo_ap_capacity","Capacidade e unidade",6},
    {"mo_niche","Nicho L × P × A (cm)",6,true},
    {"mo_vent","Folgas de ventilação",6,true},
    {"mo_ap_supply","Alimentação elétrica",6,true},
    {"mo_ap_water","Entrada de água",6,true},
    {"mo_ap_drain","Drenagem do eletro",6,true},
    {"mo_outlet","Tipo de ponto elétrico",7,false,"Tomada|Saída de força|Interruptor|Ponto de luz|Dados ou telecom|Outro"},
    {"mo_ep_height","Altura do eixo elétrico (cm)",7},
    {"mo_panel","Quadro de distribuição",7},
    {"mo_circuit","Circuito",7},
    {"mo_ep_voltage","Tensão do ponto (V)",7,true},
    {"mo_current","Corrente nominal (A)",7,true},
    {"mo_modules","Quantidade de módulos",7,true},
    {"mo_load","Equipamento atendido",7,true},
    {"mo_switching","Tipo de comando",7,true},
    {"mo_lights","Iluminação comandada",7,true},
    {"mo_system","Rede hidráulica",8,false,"Água fria|Água quente|Esgoto|Águas pluviais|Irrigação|Outra"},
    {"mo_hp_use","Equipamento ou uso hidráulico",8},
    {"mo_hp_height","Altura do eixo hidráulico (cm)",8},
    {"mo_dn","Diâmetro nominal (DN)",8},
    {"mo_joint","Tipo de conexão",8,false,"Roscável|Soldável|Encaixe|Compressão|Flange|Outra"},
    {"mo_hp_mount","Montagem do ponto hidráulico",8,true,"Piso|Parede|Teto"},
    {"mo_thread","Bitola da rosca",8,true},
    {"mo_pressure","Pressão de projeto (kPa)",8,true},
    {"mo_flow","Vazão de projeto (L/min)",8,true},
};

} // namespace claro
