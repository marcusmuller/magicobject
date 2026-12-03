# Histórico de versões

[English](CHANGELOG.md)

## v0.1.8.2-beta

- Estúdio PBR com iluminação HDRI, fundo panorâmico opcional e captura da viewport.
- Editor de materiais com esfera de prévia, ajustes PBR e conta-gotas no Mapeamento.
- A aba Twinmotion é experimental e pode falhar em alguns casos. A importação de mapas depende da versão do Twinmotion.

## v0.1.8.1-beta

- Aba Twinmotion com escolha da malha original ou otimizada, materiais PBR por canal, dupla face e saída GLB com mapas opcionais.
- Viewports com ícones, órbita pelo gizmo, Clay por vista e menus gráficos alinhados ao tema.
- Destaque temporário de materiais no mapeamento UV e em PBR. Painel de edição mais enxuto.

## v0.1.8-beta

- Órbita mais fluida em Clay, nos dois modos de Raio X e na edição UV de modelos pesados.
- Galeria Clay flutuante com 18 estilos, prévias renderizadas em estúdio e troca ao vivo na viewport.
- Contornos 2D mais contínuos, com preservação dos vãos. O editor ganhou círculo, elipse, retângulo, mão livre e Bézier. Espaço volta à seleção e Esc encerra o comando ativo.
- Menu Opções compacto no topo, com atalhos para abrir modelos e projetos, importar em lote, salvar projetos, exportar modelos e DXF, acessar a ajuda, buscar atualizações e sair. O botão Doar fica no cabeçalho.

## Downloads para Windows x64

A pré-release inclui instalador, versão portátil, código-fonte e hashes SHA-256. Consulte os requisitos de SKP, RFA e Archicad no [guia](https://github.com/marcusmuller/magicobject/blob/main/docs/GUIA.md).

## v0.1.7-beta

Primeira beta pública para Windows x64, preparada a partir da Correção 07.

- Comparação 3D, otimização, seleção por peças, UV Checker, galeria Clay e exportação de mapas.
- Edição CAD de símbolos 2D, DXF com faces 3D opcionais e exportação GLB, FBX, GSM e LCF nos fluxos disponíveis.
- Projetos .magicob, exportação por grupos, processamento em lote e revisão opcional com IA local.
- Interface em português, inglês e espanhol.

Primeira beta pública do MagicObject, um app gratuito e de código aberto para Windows x64. Compare duas malhas, corrija escala, pivô e mapas UV, edite símbolos 2D e exporte objetos para bibliotecas de arquitetura.

## Downloads para Windows x64

- **Setup-Windows-x64.exe** para instalação.
- **Portatil-Windows-x64.zip** para executar após extrair.
- **Codigo-Fonte.zip** com fontes correspondentes, entradas do Assimp e instruções de compilação.
- **SHA256SUMS.txt** para verificar integridade dos arquivos.

Consulte os pré-requisitos de cada extensão e o exemplo do banco incluído no repositório. Ao baixar manualmente uma versão mais nova, o instalador reconhece a instalação existente e oferece Atualizar ou Cancelar. A mesma versão oferece reparo ou remoção. O app avisa no rodapé quando há uma versão mais nova publicada no GitHub. Ele inclui uma opção para configurar a importação experimental de SKP após instalar o MagicObject. Ela usa o ZIP oficial da Trimble, verifica as ferramentas C++ da Microsoft e compila o leitor localmente. A integração RFA é configurada separadamente. O conector do Revit 2026 abre as famílias de 2026 e as famílias antigas que o Revit consegue atualizar. O instalador desta beta está sem assinatura Authenticode.
