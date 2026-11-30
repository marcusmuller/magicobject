# SketchUp e Revit / SketchUp and Revit

O instalador público inclui o núcleo do MagicObject. Importação direta de **SKP** e **RFA** usa integrações opcionais. FBX, OBJ, GLB/glTF, STL e DAE continuam disponíveis no instalador.

## SketchUp

O MagicObject fornece o código do leitor. Para montar e distribuir um leitor binário junto com `SketchUpAPI.dll` ou `SketchUpCommonPreferences.dll`, é preciso confirmar a permissão de redistribuição para a edição do SDK usada e cumprir seus termos. A GPL do MagicObject se aplica ao código do projeto. As DLLs da Trimble têm licença própria. Os termos públicos da Trimble, seções 2.7.1 e 2.7.2, exigem aprovação escrita ou acordo separado para distribuir a integração do SketchUp em um aplicativo de terceiros. A exceção para extensões que rodam dentro do SketchUp não se aplica ao MagicObject Desktop. As DLLs do SDK 27.0.264 ficam fora do pacote público. Obtenha o SDK sob os termos aplicáveis e siga o [guia de compilação](BUILD.md), ou converta o modelo para DAE, FBX ou OBJ na ferramenta de origem. [Termos de desenvolvimento da Trimble](https://www.trimble.com/en/legal/developer-terms)

## Revit

`MagicObejct.RevitBridge.dll` é o conector escrito para o projeto. As DLLs `RevitAPI.dll` e `RevitAPIUI.dll` vêm da instalação do Revit e são referenciadas sem copiar para a saída do conector. O plano da beta é compilar o conector localmente com o Revit 2026 instalado e utilizável. O conector próprio pode ser avaliado para distribuição à parte, sem as DLLs Autodesk, após validar sua versão, licença e instalação. [Requisitos oficiais da API do Revit 2026](https://help.autodesk.com/cloudhelp/2026/ENU/Revit-API/files/Revit_API_Developers_Guide/Introduction/Getting_Started/Welcome_to_the_Revit_Platform_API/Revit_API_Revit_API_Developers_Guide_Introduction_Getting_Started_Welcome_to_the_Revit_Platform_API_Development_Requirements_html.html) · [Guia de compilação](BUILD.md)

## Versões de arquivos RFA

O conector desta beta precisa de uma sessão do **Revit 2026**. Ele abre o arquivo pela API do Revit. Famílias salvas em **2026** e famílias de **versões anteriores que o Revit 2026 consegue atualizar** podem ser importadas. O MagicObject extrai a geometria e fecha a família sem salvar. Famílias gravadas em uma versão mais nova do Revit precisam de um conector para uma versão capaz de abri-las, ou de conversão para um formato intermediário no Revit de origem. [Compatibilidade de arquivos do Revit](https://www.autodesk.com/support/technical/article/caas/sfdcarticles/sfdcarticles/Backwards-compatibility-of-Revit-with-earlier-releases-of-the-software.html)

## English

The public installer includes the MagicObject core. Direct SKP and RFA import uses optional integrations. The SketchUp reader source is available. Trimble Developer Terms sections 2.7.1 and 2.7.2 require written approval or a separate agreement for distribution of a third-party application that integrates SketchUp files. The public package excludes the SDK 27.0.264 DLLs. [Trimble Developer Terms](https://www.trimble.com/en/legal/developer-terms). Build locally or export a common format. The Revit bridge is project code. It references Autodesk DLLs from a usable Revit 2026 installation without copying them to its build output. A separately distributed project bridge can be evaluated independently of Autodesk's DLLs. See [Build](BUILD.md).

## RFA file versions

This beta's bridge runs inside **Revit 2026** and opens families through the Revit API. It can import files saved in **2026** and older families that **Revit 2026 can upgrade**. MagicObject extracts the geometry and closes the original family without saving it. Families saved in a newer Revit version need a compatible bridge or conversion to an interchange format from a version of Revit that can open them. [Revit file compatibility](https://www.autodesk.com/support/technical/article/caas/sfdcarticles/sfdcarticles/Backwards-compatibility-of-Revit-with-earlier-releases-of-the-software.html)
