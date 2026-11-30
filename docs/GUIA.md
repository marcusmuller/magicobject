# Galeria e primeiros passos

## Twinmotion e GLB

1. Abra o OBJ de exemplo e selecione **Twinmotion**. Compare a malha original com a otimizada e escolha qual exportar.
2. Abra **Materiais**. Use o conta-gotas na viewport ou selecione na lista. Ajuste cor base, normal, rugosidade e metalicidade com a prévia em esfera.
3. Defina **GLB** para um arquivo com texturas incorporadas, ou **GLB + mapas** para gravar também as imagens separadas. **Dupla face** é uma propriedade do material e conserva a contagem de triângulos.
4. Clique em **Exportar**, selecione GLB e importe o resultado no Twinmotion. Confira os canais no destino e use as imagens separadas se precisar atribuí-los manualmente.

A aba Twinmotion é experimental. Em versões afetadas, o importador GLB pode ignorar os mapas de rugosidade e metalicidade. A correção TM-22337 consta nas notas do Twinmotion 2026.2 Preview. [Epic Games](https://dev.epicgames.com/documentation/twinmotion/twinmotion-2026-2-preview-release-notes)

![Aba Twinmotion com malha e materiais PBR](media/twinmotion.png)

A engrenagem reúne ambiente, suavização, direção da órbita, renderizador e qualidade. O fundo segue o tema por padrão. Clique no gizmo para orientar a vista, ou arraste-o para orbitar. Na aba **Mapeamento**, passar sobre um material destaca onde ele é usado.

![Mapeamento UV na interface atual](media/mapping-current.png)


[English](GUIDE.en.md)

## Abrir e inspecionar

![Tela inicial em tema claro](media/inicio.webp)

Abra o exemplo [banco.obj](../examples/banco/banco.obj). Mantenha o arquivo MTL e os PNGs ao lado. Use **Perspectiva** e **Auto-orbitar** para conferir o contorno da malha e o aspecto do material nos dois painéis. Em **Qualidade**, compare o material original com um estilo Clay.

![Órbita automática na comparação 3D](media/auto-orbita.gif)

![Órbita em material Clay](media/orbita-clay.gif)

## Dimensões e origem

Na aba **Transformar**, ajuste a escala uniforme ou as dimensões individuais. Mover e girar atuam no objeto ou nas peças marcadas. Na aba **Alinhamento**, escolha o pivô e confira a origem de exportação antes de posicionar a peça na biblioteca.

![Aba Transformar em tema escuro](media/transformar.webp)

## Mapas UV

Em **Mapeamento**, selecione o tecido ou a madeira e experimente uma grade UV Checker. Compare a escala e a orientação da estampa. Selecione **Buscar texturas** quando os mapas estiverem ausentes e indique a pasta que contém os arquivos. Use o botão com seta para exportar as imagens carregadas.

![Aba de mapeamento UV](media/mapeamento.webp)

## Símbolos e biblioteca

Abra **Editar desenho** em uma das vistas. Use seleção, polilinha e trama para completar a representação. Salve o projeto antes de experimentar grandes mudanças. Se usar IA, instale Ollama e compare a proposta com a projeção 3D.

![Editor de símbolos em vista frontal](media/editor-2d.webp)

Exporte DXF para conferir os símbolos em CAD. Para uma biblioteca de Archicad, preencha **Metadata**, adicione a foto e o link do produto em **Modelo/Metadata**, escolha GSM ou LCF e carregue o resultado no Gestor de Bibliotecas. Veja os [pré-requisitos](REQUISITOS.md).

Para trabalhar com vários objetos, use **Importar em lote** para arquivos separados ou as opções por grupo para uma cena com vários objetos. Confira unidades e texturas antes de rodar o lote completo.


## Abrir SKP direto

O instalador configura o leitor. Você fornece o ZIP oficial da Trimble, sujeito aos termos do SDK. Instalar apenas o SketchUp não configura a leitura direta.

1. Na [página do SketchUp Desktop SDK](https://extensions.sketchup.com/sketchup-sdk), baixe o **ZIP para Windows x64**. Entre na sua conta Trimble e aceite os termos, se o site pedir. Guarde o ZIP como veio.
2. Instale o MagicObject. Se marcar **Configurar importação de SKP após instalar**, a tela seguinte oferece **Abrir página da Trimble**, **Selecionar ZIP…** e **Pular SKP**. O script só roda depois da instalação do app e da seleção do ZIP. Ao pular, o instalador informa o estado do leitor.
3. O leitor é experimental. Reserve internet e aproximadamente 30 segundos a 2 minutos para a compilação local. Se o compilador C++ x64 e o Windows SDK já existirem, eles serão reutilizados. Caso contrário, o script solicita apenas esses componentes ao instalador oficial da Microsoft. Reserve cerca de 2 GB ou mais e tempo adicional para baixar e instalar. Aprove a instalação se o Windows pedir. Se houver pedido de reinicialização, reinicie e execute o configurador novamente.
4. Quando aparecer **SKP configurado**, abra o MagicObject, clique **Abrir modelo** e escolha o arquivo SKP.

Se já instalou o MagicObject, ou usa o ZIP portátil, dê dois cliques em **Ferramentas → SKP → Configurar-SKP.cmd** na pasta do programa. Você também pode tentar abrir o SKP no app e aceitar a opção de configurar o recurso experimental. Depois da configuração, abra o arquivo novamente. No Prompt de Comando aberto na pasta do MagicObject, também dá para indicar o ZIP direto:

~~~cmd
"Ferramentas\SKP\Configurar-SKP.cmd" -SdkZip "C:\Downloads\SketchUp-SDK-Windows.zip"
~~~

[Integrações e termos do SDK](INTEGRACOES.md) · [Ferramentas C++ da Microsoft](https://learn.microsoft.com/en-us/visualstudio/install/use-command-line-parameters-to-install-visual-studio)

## Levar um modelo do SketchUp via DAE

No SketchUp, abra o modelo e use **Arquivo → Exportar → Modelo 3D**. Escolha **Arquivo COLLADA (.dae)**, quando disponível. Abra o DAE no MagicObject e mantenha a pasta das texturas exportadas ao lado do arquivo. [Passos oficiais de exportação COLLADA](https://help.sketchup.com/en/sketchup/importing-and-exporting-collada-files)

