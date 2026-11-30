[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$DesktopExe,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$ArtifactPrefix = 'MagicObject-Desktop-v0.1.8.2-beta'
)
$ErrorActionPreference = 'Stop'
if ($ArtifactPrefix -notmatch '^MagicObject-Desktop-[A-Za-z0-9.-]+$') {
    throw 'Prefixo de arquivo inválido.'
}
$desktop = (Resolve-Path -LiteralPath $DesktopExe).Path
$dest = (New-Item -ItemType Directory -Path $OutputDirectory -Force).FullName
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$stage = New-Item -ItemType Directory -Path (Join-Path $dest ("payload-" + [Guid]::NewGuid().ToString("N")))
try {
    Copy-Item -LiteralPath $desktop -Destination (Join-Path $stage.FullName 'MagicObejctDesktop.exe')
    Copy-Item -LiteralPath "$root/LICENSE","$root/NOTICE.md" -Destination $stage.FullName
    Copy-Item -LiteralPath "$root/docs/third-party" -Destination (Join-Path $stage.FullName 'Licenses') -Recurse
    Copy-Item -LiteralPath "$root/docs/REQUIREMENTS.pt-BR.md","$root/docs/REQUIREMENTS.en.md","$root/docs/INTEGRATIONS.md" -Destination $stage.FullName
    $skpTools = (New-Item -ItemType Directory -Path (Join-Path $stage.FullName 'Tools/SKP') -Force).FullName
    Copy-Item -LiteralPath "$root/MagicObejctDesktop/tools/SketchUp/Configure-SKP.cmd","$root/MagicObejctDesktop/tools/SketchUp/Configure-SKP.ps1","$root/ObjetoClaro/src/SketchUpReader.cpp" -Destination $skpTools
    Copy-Item -LiteralPath "$root/MagicObejctDesktop/assets/HDRI" -Destination $stage.FullName -Recurse
    Set-Content -LiteralPath (Join-Path $stage.FullName 'language.cfg') -Value 'pt' -Encoding Ascii
    & tar.exe -a -cf (Join-Path $dest "$ArtifactPrefix-Portable-Windows-x64.zip") -C $stage.FullName .
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compactar o app portátil.' }
    & "$PSScriptRoot/Build-Installer.ps1" -Payload $stage.FullName -Output (Join-Path $dest "$ArtifactPrefix-Setup-Windows-x64.exe")
} finally {
    $resolved = (Resolve-Path -LiteralPath $stage.FullName).Path
    if ((Split-Path $resolved -Parent) -eq $dest -and (Split-Path $resolved -Leaf) -like 'payload-*') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}


