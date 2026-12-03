# MagicObject Desktop

**Otimize e prepare modelos 3D para bibliotecas de arquitetura e visualização. Grátis para Windows x64.** Versão **v0.1.8.2-beta**.

Português (Brasil) · [English](README.en.md) · [Downloads](https://github.com/marcusmuller/magicobject/releases) · [Apoie o projeto](SUPPORT.md)

Abra um modelo, compare a malha original com a otimizada e refine materiais, medidas e símbolos 2D antes de exportar. Gere **GSM/LCF** para bibliotecas do **Archicad**, **GLB** para o **Twinmotion** e outros programas compatíveis com GLB, ou **FBX** para o editor de ativos personalizados do **Enscape**, Twinmotion, Blender e outros aplicativos que aceitam FBX. [Formatos aceitos pelo Enscape](https://documentation.chaos.com/space/ENSCAPE/840597529/Custom%2BAsset%2BLibrary)

![Editor do MagicObject com a aba Twinmotion](docs/media/twinmotion.png)

Configure canais PBR por material e exporte GLB com texturas incorporadas ou mapas separados. [Fluxo Twinmotion](docs/GUIDE.pt-BR.md#twinmotion-e-glb)

> **Twinmotion experimental.** Alguns modelos ou mapas podem não funcionar como esperado. A versão do Twinmotion pode afetar a importação. Use **GLB + mapas** para levar os PNGs separados, se necessário.

## O que você pode fazer

- Comparar as malhas lado a lado, navegar com órbita e inspecionar materiais em Clay, aramado ou Raio X.
- Ajustar dimensões, unidades, origem, pivô e posição. Trabalhar no objeto inteiro, por peça, por grupo ou com seleção por caixa.
- Localizar texturas, revisar projeções com UV Checker e exportar as imagens usadas na cena.
- Criar e editar símbolos em planta, frontal, lateral e isometria ou axonometria. Exportar DXF com símbolos e, opcionalmente, uma malha 3D de faces coloridas.
- Usar um modelo local no Ollama para sugerir melhorias de simbologia, nomes e mapeamento, com revisão antes de aplicar.
- Trabalhar em lote, salvar projetos .magicob com texturas incorporadas ou vinculadas e preparar GSM/LCF com autoria e imagem do produto.

## Comece pelo exemplo

1. Baixe o instalador ou o ZIP portátil em [Releases](https://github.com/marcusmuller/magicobject/releases). Extraia todo o ZIP para usar a versão portátil.
2. Abra [banco.obj](examples/banco/banco.obj) mantendo o MTL e os dois mapas na mesma pasta. O exemplo foi criado para este projeto e pode ser reutilizado sob CC0.
3. Explore as vistas original e otimizada. Abra **Transformar** para conferir as medidas e **Mapeamento** para inspecionar os UVs.
4. Edite uma vista em **Editar desenho** e use **Salvar DXF**. Para retomar o trabalho depois, use **Salvar projeto**.

![Órbita automática em torno do modelo na viewport](docs/media/auto-orbita.gif)

[Galeria e tutoriais](docs/GUIDE.pt-BR.md) · [Manual ilustrado detalhado](docs/manual/README.md) · [Formatos, instalação e licenças externas](docs/REQUIREMENTS.pt-BR.md) · [Compilar](docs/BUILD.md)

## Atualizações

Ao iniciar, o MagicObject consulta os lançamentos públicos do GitHub. Quando encontra uma versão mais nova com instalador compatível, o rodapé mostra **Atualização disponível**. Abra o aviso para ler as novidades e escolha **Atualizar**, **Pular essa versão** ou **Lembre-me mais tarde**.

Se você baixar um instalador mais novo manualmente, ele reconhece a instalação registrada no Windows e oferece **Atualizar** ou **Cancelar**. Ao executar o instalador da mesma versão, você pode reparar ou remover a instalação.

## Pré-requisitos

O núcleo roda em Windows x64 e importa FBX, GLB/glTF, OBJ, STL e DAE sem instalar outros editores 3D. GSM/LCF usam o conversor local da Graphisoft. BLEND usa Blender. RFA pede uma sessão utilizável do Revit 2026 com o conector. SKP direto pede um leitor opcional criado a partir do SDK oficial da Trimble. Consulte a [matriz de pré-requisitos](docs/REQUIREMENTS.pt-BR.md) antes de escolher o formato.

## SketchUp (SKP experimental)

Após instalar o MagicObject, use `Tools\SKP\Configure-SKP.cmd` ou aceite a oferta do app ao abrir um SKP sem os componentes. A configuração pede o ZIP oficial da Trimble, requer internet e compila o leitor localmente. Se faltarem ferramentas C++, reserve cerca de 2 GB ou mais. Para abrir a geometria sem essa configuração, exporte como DAE no SketchUp. [Passo a passo](docs/GUIDE.pt-BR.md#abrir-skp-direto)

## Ajude a manter o MagicObject

O MagicObject é grátis e de código aberto. As doações ajudam a pagar o tempo de manutenção, os testes com versões diferentes dos programas de arquitetura e a melhoria da documentação. Se ele economizou algumas horas no seu trabalho e cabe no seu orçamento, considere contribuir com o valor que fizer sentido para você. Compartilhar um exemplo que possa ser reproduzido, traduzir a interface ou enviar uma correção também ajuda.

[Doações no Brasil e no exterior](SUPPORT.md) · [Como contribuir](CONTRIBUTING.md) · [Relatar um problema](https://github.com/marcusmuller/magicobject/issues/new/choose)

A interface está em português, inglês e espanhol. O código próprio é licenciado sob [GPL-3.0-only](LICENSE). Dependências, amostras e marca têm [avisos próprios](NOTICE.md).


