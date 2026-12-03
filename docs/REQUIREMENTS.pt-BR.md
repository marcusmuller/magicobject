# Formatos e pré-requisitos

[English](REQUIREMENTS.en.md)

## Windows

Use Windows x64 e o [Microsoft Visual C++ Redistributable x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). A versão pública foi preparada para Windows 10/11. A prévia pode usar Direct3D 11 quando disponível, com alternativa por software. O custo de edição aumenta com a quantidade de faces, peças e mapas.

## Importação

| Formato | Instalação e licença |
| --- | --- |
| FBX, OBJ/MTL, GLB/glTF, STL, DAE | O núcleo lê esses formatos. Não precisa de AutoCAD, Archicad, SketchUp, Blender ou Revit. OBJ e glTF podem carregar arquivos auxiliares. |
| ZIP | Extração e detecção de modelos suportados. Preserve as referências a materiais e texturas. Se houver mais de um modelo, abra a versão extraída que deseja editar. |
| BLEND | Blender 4 ou posterior compatível com o arquivo, instalado ou portátil. É gratuito sob GPL e roda sem assinatura. Instalações portáteis podem indicar o executável na variável MAGICOBEJCT_BLENDER. [Baixe o Blender](https://www.blender.org/download/). |
| SKP | O leitor opcional usa o SDK oficial da Trimble. Com o leitor e os runtimes compatíveis configurados, a importação direta dispensa abrir o aplicativo SketchUp. O leitor e as DLLs da Trimble ficam fora do download público. Use o [configurador do instalador](GUIDE.pt-BR.md#abrir-skp-direto) com o SDK oficial ou converta o modelo para DAE, FBX ou OBJ na ferramenta de origem, conforme a sua licença. [SDK da Trimble](https://extensions.sketchup.com/developers/sketchup_c_api/sketchup/index.html) |
| RFA | Revit 2026 com uma sessão utilizável e o conector instalado. Abre famílias de 2026 e famílias anteriores que essa versão consegue atualizar. O aplicativo MagicObject não licencia o Revit. Use assinatura, avaliação ou acesso educacional elegível, conforme os termos aplicáveis. Construa o conector a partir da fonte e use **Add-Ins → MagicObject** no Revit. [Avaliação do Revit](https://www.autodesk.com/products/revit/free-trial) |
| GSM/LCF | LP_XMLConverter.exe compatível da Graphisoft, normalmente localizado na instalação do Archicad. O MagicObject chama o conversor sem abrir o Archicad e não valida uma licença para ele. O uso do conversor deve respeitar os termos da Graphisoft. A edição depende de como o objeto foi construído. Scripts arbitrários, macros e objetos protegidos podem exigir o ambiente de origem e a senha do titular. [Archicad](https://www.graphisoft.com/en-us/trial/archicad/) |
| .magicob | Projetos do próprio MagicObject. Projetos vinculados buscam recursos nos caminhos salvos. Mantenha os originais e mapas acessíveis. |

## Exportação

- **DXF** para símbolos e faces 3D opcionais. AutoCAD é opcional para abrir e conferir o resultado em uma ferramenta CAD.
- **GLB** e **FBX** por exportação direta.
- **GSM/LCF** usam LP_XMLConverter.exe. Para carregar, editar e conferir uma biblioteca dentro do Archicad, use uma sessão válida e compatível do Archicad. Configure no próprio desenho os atributos como canetas e tramas quando necessário.
- **PNG** para texturas e imagens de referência, conforme a ferramenta.
- Para a **IA local**, instale [Ollama](https://ollama.com/download/windows) e baixe um modelo compatível. Use um modelo com visão quando a ferramenta enviar uma prévia. Verifique os requisitos e a licença de cada modelo. O aplicativo consulta a API do GitHub para procurar atualizações. O funcionamento das ferramentas geométricas não depende do Ollama.

## Limitações da beta

Faça uma cópia de trabalho antes de editar bibliotecas. Compare as duas malhas e reveja dimensões, tramas e detalhes. Modelos GSM/LCF complexos, arquivos com mapas ausentes, unidades ambíguas e a interpretação de DXF variam conforme o programa e a versão. A avaliação visual e a aplicação de sugestões de IA ficam a cargo do usuário.

[Detalhes de licenciamento das integrações SKP e RFA](INTEGRATIONS.md)
