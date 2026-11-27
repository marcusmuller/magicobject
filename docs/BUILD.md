# Compilar / Build

> Código e downloads disponíveis no lançamento de 03/12/2026. Source code and downloads will be available on 3 December 2026.

Use o **Developer PowerShell for VS 2022** para x64, com MSVC, Windows SDK, CMake e Ninja. Instale apenas o toolchain para compilar o núcleo. Os adaptadores externos são opcionais.

Use **x64 Developer PowerShell for VS 2022** with MSVC, Windows SDK, CMake and Ninja. The core build requires no CAD SDK.

1. Extraia o arquivo assimp-5.4.3-fontes.zip do pacote de código correspondente à versão na raiz da árvore de fontes. Alternativa para desenvolvimento: use a tag [Assimp v5.4.3](https://github.com/assimp/assimp/tree/v5.4.3) em assimp-5.4.3. / Extract the release's Assimp archive into the root. For development, the upstream v5.4.3 tag is an alternative.
2. Execute / Run from the root:

    ~~~powershell
    .\MagicObejctDesktop\Build-Assimp.ps1
    .\MagicObejctDesktop\Build.ps1
    ~~~

3. O executável fica em MagicObejctDesktop/build/desktop. Para o instalador, use installer/Build-Installer.ps1 com -Payload e -Output. A descrição da composição do payload acompanha a versão. / The executable is emitted to MagicObejctDesktop/build/desktop. The installer build takes a prepared payload and output path.

**Projeto / Layout**. MagicObejctDesktop/src contém a interface, importação, exportação, projetos e IA. ObjetoClaro/src contém a geometria compartilhada, o DXF e a infraestrutura de empacotamento. A grafia histórica dos diretórios e do executável preserva a compatibilidade com o build.

**Adaptadores opcionais / Optional bridges**. SketchUpReader.cpp contém o leitor para o SDK C++ da Trimble. Use as bibliotecas e dependências do mesmo SDK em x64. Para Revit, instale .NET SDK 8 e Revit 2026 localmente, execute dotnet build MagicObejctDesktop/tools/RevitBridge/RevitBridge.csproj -c Release e coloque a DLL compilada ao lado de Instalar-Conector.ps1 antes de executá-lo. A configuração depende do caminho do Revit na máquina. Nenhum SDK proprietário é necessário para compilar o executável principal.

Antes de enviar uma correção, compile e abra o OBJ de exemplo, exporte DXF, salve/reabra um .magicob e verifique as strings da interface em PT/EN/ES. / Before submitting a change, build and run the example, export DXF, save and reopen a project, and check relevant translations.
 
Para gerar os dois binários públicos a partir de um desktop já compilado, execute no Developer PowerShell:
 
~~~powershell
.\MagicObejctDesktop\installer\Build-Release.ps1 -DesktopExe .\MagicObejctDesktop\build\desktop\MagicObejctDesktop.exe -OutputDirectory .\release
~~~
 
The helper above creates the portable ZIP and the installer. It bundles the project and dependency notices. Install the official Visual C++ runtime separately. The release pipeline attaches this source tree, the Assimp input archive and SHA-256 hashes alongside the binaries.

### Leitor SKP local / Local SKP reader

Em um Developer PowerShell x64, use os diretórios do SDK Trimble baixado por você. TRIMBLE_HEADERS deve apontar para o diretório pai de SketchUpAPI/sketchup.h, e TRIMBLE_LIB para o diretório x64 com SketchUpAPI.lib e os runtimes compatíveis. O fluxo abaixo é local e depende dos termos aplicáveis ao SDK. / Build locally against the matching SDK and its terms.

~~~powershell
$reader = New-Item -ItemType Directory -Force .\MagicObejctDesktop\build\desktop\SKP-Trimble
cl.exe /nologo /utf-8 /std:c++17 /EHsc /MD /O2 /DNOMINMAX "/I$env:TRIMBLE_HEADERS" "/Fo$($reader.FullName)\SketchUpReader.obj" "/Fe$($reader.FullName)\SketchUpReader.exe" .\ObjetoClaro\src\SketchUpReader.cpp "$env:TRIMBLE_LIB\SketchUpAPI.lib"
Copy-Item "$env:TRIMBLE_LIB\SketchUpAPI.dll","$env:TRIMBLE_LIB\SketchUpCommonPreferences.dll" -Destination $reader.FullName
~~~

Se os arquivos da sua distribuição do SDK estiverem em diretórios separados, use os caminhos correspondentes. Após compilar, coloque SKP-Trimble ao lado do executável. / Adjust SDK paths as needed and keep SKP-Trimble beside the executable.

