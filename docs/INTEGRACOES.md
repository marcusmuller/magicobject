# SketchUp e Revit / SketchUp and Revit

O instalador público inclui o núcleo do MagicObject. Importação direta de **SKP** e **RFA** usa integrações opcionais. FBX, OBJ, GLB/glTF, STL e DAE continuam disponíveis no instalador.

## SketchUp

O MagicObject fornece o código do leitor. Para montar e distribuir um leitor binário junto com `SketchUpAPI.dll` ou `SketchUpCommonPreferences.dll`, é preciso confirmar a permissão de redistribuição para a edição do SDK usada e cumprir seus termos. A GPL do MagicObject se aplica ao código do projeto. As DLLs da Trimble têm licença própria. Até confirmar esses termos para o pacote público, obtenha e configure o SDK localmente pelo [guia de compilação](BUILD.md) ou converta seu modelo para DAE, FBX ou OBJ na ferramenta de origem. [Portal oficial de desenvolvimento SketchUp](https://developer.sketchup.com/)

## Revit

`MagicObejct.RevitBridge.dll` é o conector escrito para o projeto. As DLLs `RevitAPI.dll` e `RevitAPIUI.dll` vêm da instalação do Revit e são referenciadas sem copiar para a saída do conector. O plano da beta é compilar o conector localmente com o Revit 2026 instalado e utilizável. O conector próprio pode ser avaliado para distribuição à parte, sem as DLLs Autodesk, após validar sua versão, licença e instalação. [Requisitos oficiais da API do Revit 2026](https://help.autodesk.com/cloudhelp/2026/ENU/Revit-API/files/Revit_API_Developers_Guide/Introduction/Getting_Started/Welcome_to_the_Revit_Platform_API/Revit_API_Revit_API_Developers_Guide_Introduction_Getting_Started_Welcome_to_the_Revit_Platform_API_Development_Requirements_html.html) · [Guia de compilação](BUILD.md)

## English

The public installer includes the MagicObject core. Direct SKP and RFA import uses optional integrations. The SketchUp reader source is available, while the corresponding Trimble runtime may only be redistributed under its applicable SDK terms. Build locally or export a common format. The Revit bridge is project code. It references Autodesk DLLs from a usable Revit 2026 installation without copying them to its build output. A separately distributed project bridge can be evaluated independently of Autodesk's DLLs. See [Build](BUILD.md).
