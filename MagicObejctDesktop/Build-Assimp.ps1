param(
    [string]$Source = "$PSScriptRoot/../assimp-5.4.3",
    [string]$Build = "$PSScriptRoot/build/assimp",
    [string]$CMake = 'cmake.exe',
    [string]$Ninja = 'ninja.exe'
)
$ErrorActionPreference = 'Stop'
$sourceRoot = (Resolve-Path $Source).Path
$ninjaPath = (Get-Command $Ninja -ErrorAction Stop).Source
$options = @("-DCMAKE_MAKE_PROGRAM=$ninjaPath", '-DCMAKE_BUILD_TYPE=Release',
    '-DCMAKE_TRY_COMPILE_CONFIGURATION=Release', '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=',
    '-DBUILD_SHARED_LIBS=OFF', '-DASSIMP_BUILD_ZLIB=ON', '-DASSIMP_INSTALL_PDB=OFF',
    '-DASSIMP_NO_EXPORT=OFF', '-DASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT=OFF',
    '-DASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT=OFF', '-DASSIMP_BUILD_COLLADA_IMPORTER=ON',
    '-DASSIMP_BUILD_FBX_IMPORTER=ON', '-DASSIMP_BUILD_FBX_EXPORTER=ON', '-DASSIMP_BUILD_GLTF_IMPORTER=ON', '-DASSIMP_BUILD_GLTF_EXPORTER=ON',
    '-DASSIMP_BUILD_OBJ_IMPORTER=ON', '-DASSIMP_BUILD_STL_IMPORTER=ON',
    '-DASSIMP_BUILD_TESTS=OFF', '-DASSIMP_BUILD_ASSIMP_TOOLS=OFF', '-DASSIMP_INSTALL=OFF',
    '-DASSIMP_BUILD_SAMPLES=OFF', '-DASSIMP_WARNINGS_AS_ERRORS=OFF')
& $CMake -S $sourceRoot -B $Build -G Ninja @options
if ($LASTEXITCODE) { throw 'Falha ao configurar Assimp.' }
& $CMake --build $Build --parallel 8
if ($LASTEXITCODE) { throw 'Falha ao compilar Assimp.' }

