# MagicObject Desktop

**Prepare modelos 3D para bibliotecas de arquitetura. Grátis para Windows x64.**

Português (Brasil) · [English](README.en.md) · [Apoie o projeto](SUPPORT.md)

Abra um modelo, compare a malha original com a otimizada e refine materiais, medidas e símbolos 2D antes de exportar. Use o MagicObject para preparar objetos para o Archicad, criar um DXF de documentação ou reaproveitar a geometria em outras ferramentas.

![Editor do MagicObject com um banco nos painéis de comparação 3D](docs/media/editor.webp)

> **Lançamento das versões v0.1.7-beta e v0.1.8-beta em 3 de dezembro de 2026, às 10h em São Paulo (13h UTC).** A documentação e o banco de exemplo já estão disponíveis. Se o projeto interessar, clique em **Star** no topo do repositório. O código do app e os instaladores chegam na data de lançamento.

## O que você pode fazer

- Comparar as malhas lado a lado, navegar com órbita e inspecionar materiais em Clay, aramado ou Raio X.
- Ajustar dimensões, unidades, origem, pivô e posição. Trabalhar no objeto inteiro, por peça, por grupo ou com seleção por caixa.
- Localizar texturas, revisar projeções com UV Checker e exportar as imagens usadas na cena.
- Criar e editar símbolos em planta, frontal, lateral e isometria ou axonometria. Exportar DXF com símbolos e, opcionalmente, uma malha 3D de faces coloridas.
- Usar um modelo local no Ollama para sugerir melhorias de simbologia, nomes e mapeamento, com revisão antes de aplicar.
- Trabalhar em lote, salvar projetos .magicob com texturas incorporadas ou vinculadas e preparar GSM/LCF com autoria e imagem do produto.

## Comece pelo exemplo

1. Explore desde já o [guia ilustrado](docs/GUIA.md). A partir do lançamento, baixe o app em [Releases](https://github.com/marcusmuller/magicobject/releases).
2. Abra [banco.obj](examples/banco/banco.obj) mantendo o MTL e os dois mapas na mesma pasta. O exemplo foi criado para este projeto e pode ser reutilizado sob CC0.
3. Explore as vistas original e otimizada. Abra **Transformar** para conferir as medidas e **Mapeamento** para inspecionar os UVs.
4. Edite uma vista em **Editar desenho** e use **Salvar DXF**. Para retomar o trabalho depois, use **Salvar projeto**.

![Órbita automática em torno do modelo na viewport](docs/media/auto-orbita.gif)

[Galeria e tutoriais](docs/GUIA.md) · [Manual ilustrado detalhado](docs/manual/README.md) · [Formatos, instalação e licenças externas](docs/REQUISITOS.md) · [Compilar](docs/BUILD.md)

## Atualizações

Ao iniciar, o MagicObject consulta os lançamentos públicos do GitHub. Quando encontra uma versão mais nova com instalador compatível, o rodapé mostra **Atualização disponível**. Abra o aviso para ler as novidades e escolha **Atualizar**, **Pular essa versão** ou **Lembre-me mais tarde**.

Se você baixar um instalador mais novo manualmente, ele reconhece a instalação registrada no Windows e oferece **Atualizar** ou **Cancelar**. Ao executar o instalador da mesma versão, você pode reparar ou remover a instalação.


## Atualizações

Ao iniciar, o MagicObject consulta os lançamentos públicos do GitHub. Quando encontra uma versão mais nova com instalador compatível, o rodapé mostra **Atualização disponível**. Abra o aviso para ler as novidades e escolha **Atualizar**, **Pular essa versão** ou **Lembre-me mais tarde**.

Se você baixar um instalador mais novo manualmente, ele reconhece a instalação registrada no Windows e oferece **Atualizar** ou **Cancelar**. Ao executar o instalador da mesma versão, você pode reparar ou remover a instalação.

## Pré-requisitos

O núcleo roda em Windows x64 e importa FBX, GLB/glTF, OBJ, STL e DAE sem instalar outros editores 3D. GSM/LCF usam o conversor local da Graphisoft. BLEND usa Blender. RFA pede uma sessão utilizável do Revit 2026 com o conector. SKP direto pede um leitor opcional criado a partir do SDK oficial da Trimble. Consulte a [matriz de pré-requisitos](docs/REQUISITOS.md) antes de escolher o formato.

## SketchUp (SKP experimental)

Após instalar o MagicObject, use Ferramentas → SKP → Configurar-SKP.cmd ou aceite a oferta do app ao abrir um SKP sem os componentes. A configuração pede o ZIP oficial da Trimble, requer internet e compila o leitor localmente. Se faltarem ferramentas C++, reserve cerca de 2 GB ou mais. Para abrir a geometria sem essa configuração, exporte como DAE no SketchUp. [Passo a passo](docs/GUIA.md#abrir-skp-direto)

## Ajude a manter o MagicObject

O MagicObject é grátis e de código aberto. As doações ajudam a pagar o tempo de manutenção, os testes com versões diferentes dos programas de arquitetura e a melhoria da documentação. Se ele economizou algumas horas no seu trabalho e cabe no seu orçamento, considere contribuir com o valor que fizer sentido para você. Compartilhar um exemplo que possa ser reproduzido, traduzir a interface ou enviar uma correção também ajuda.

[Doações no Brasil e no exterior](SUPPORT.md) · [Como contribuir](CONTRIBUTING.md) · [Relatar um problema](https://github.com/marcusmuller/magicobject/issues/new/choose)

A interface está em português, inglês e espanhol. O código próprio é licenciado sob [GPL-3.0-only](LICENSE). Dependências, amostras e marca têm [avisos próprios](NOTICE.md).



