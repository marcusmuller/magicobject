param(
    [string]$AssimpSource = "$PSScriptRoot/../assimp-5.4.3",
    [string]$AssimpBuild = "$PSScriptRoot/build/assimp"
)
$ErrorActionPreference = 'Stop'
$desktop = (Resolve-Path $PSScriptRoot).Path
$core = (Resolve-Path "$desktop/../ObjetoClaro").Path
$assimp = (Resolve-Path $AssimpSource).Path
$assimpBin = (Resolve-Path $AssimpBuild).Path
$meshopt = "$core/vendor/meshoptimizer"
$clipper = "$core/vendor/clipper2"
$output = (New-Item -ItemType Directory -Force "$desktop/build/desktop").FullName
$lib = Get-ChildItem "$assimpBin/lib" -Filter 'assimp*.lib' | Select-Object -First 1
if (!$lib -or !(Test-Path "$assimpBin/contrib/zlib/zlibstatic.lib")) {
    throw 'Compile o Assimp com o exportador glTF primeiro.'
}
$flags = @('/nologo','/utf-8','/std:c++17','/MD','/EHsc','/O2','/DNDEBUG','/DUNICODE','/D_UNICODE',
    '/DNOMINMAX','/DWIN32_LEAN_AND_MEAN',"/I$core/src","/I$meshopt","/I$clipper/include",
    "/I$assimp/include","/I$assimpBin/include","/I$assimp/contrib/zlib","/I$assimpBin/contrib/zlib",
    "/I$assimp/contrib/rapidjson/include")
$sources = @("$desktop/src/Main.cpp","$desktop/src/Language.cpp","$desktop/src/Dialog.cpp","$desktop/src/DesktopVisuals.cpp","$desktop/src/Glb.cpp","$desktop/src/MeshCleanup.cpp","$desktop/src/LibraryExport.cpp","$desktop/src/Assistant.cpp","$desktop/src/DrawingReview.cpp","$desktop/src/Project.cpp","$core/src/Mesh.cpp",
    "$desktop/src/Import.cpp","$desktop/src/Update.cpp","$core/src/HardwarePreview.cpp","$core/src/StudioEnvironment.cpp","$core/src/Package.cpp","$meshopt/simplifier.cpp",
    "$clipper/src/clipper.engine.cpp","$clipper/src/clipper.offset.cpp")
$libraries = @($lib.FullName,"$assimpBin/contrib/zlib/zlibstatic.lib",'User32.lib','Gdi32.lib','Gdiplus.lib',
    'Comdlg32.lib','Comctl32.lib','Shell32.lib','Shlwapi.lib','XmlLite.lib','Ole32.lib','WindowsCodecs.lib',
    'D3D11.lib','D3DCompiler.lib','Uuid.lib','Advapi32.lib','Dwmapi.lib','Winhttp.lib','Crypt32.lib','Bcrypt.lib')
Push-Location $output
try {
    & rc.exe /nologo /fo Desktop.res "/I$desktop/src" "$desktop/src/Desktop.rc"
    if ($LASTEXITCODE) { throw 'Falha ao incorporar os recursos visuais.' }
    & cl.exe @flags @sources Desktop.res @libraries /Fe:MagicObejctDesktop.exe /link /SUBSYSTEM:WINDOWS
    if ($LASTEXITCODE) { throw 'Falha ao compilar MagicObejctDesktop.exe.' }
    Get-Item MagicObejctDesktop.exe
} finally {
    Pop-Location
}



