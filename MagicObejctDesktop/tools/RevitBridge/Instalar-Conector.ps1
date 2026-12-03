$ErrorActionPreference = 'Stop'
if (Get-Process Revit -ErrorAction SilentlyContinue) {
    throw 'Feche o Revit antes de instalar o conector.'
}
$revit = Join-Path ${env:ProgramW6432} 'Autodesk\Revit 2026\Revit.exe'
if (!(Test-Path -LiteralPath $revit)) {
    throw 'O conector requer o Autodesk Revit 2026.'
}
$source = Join-Path $PSScriptRoot 'MagicObejct.RevitBridge.dll'
if (!(Test-Path -LiteralPath $source)) {
    throw 'Extraia a pasta inteira do conector antes de instalar.'
}
$target = Join-Path $env:LOCALAPPDATA 'MagicObejct\ConectorRevit2026'
$manifestFolder = Join-Path $env:APPDATA 'Autodesk\Revit\Addins\2026'
New-Item -ItemType Directory -Force $target,$manifestFolder | Out-Null
$assembly = Join-Path $target 'MagicObejct.RevitBridge.dll'
Copy-Item -LiteralPath $source -Destination $assembly -Force
$escaped = [Security.SecurityElement]::Escape($assembly)
@"
<?xml version="1.0" encoding="utf-8"?>
<RevitAddIns>
  <AddIn Type="Application">
    <Name>MagicObejct Desktop</Name>
    <Assembly>$escaped</Assembly>
    <AddInId>9b2a8310-6fd5-4c42-958b-1854edfbfaca</AddInId>
    <FullClassName>MagicObejct.RevitBridge.Bridge</FullClassName>
    <VendorId>MOBJ</VendorId>
  </AddIn>
</RevitAddIns>
"@ | Set-Content -LiteralPath (Join-Path $manifestFolder 'MagicObejctDesktop.addin') -Encoding UTF8
Write-Host 'Conector instalado. Abra o Revit 2026 e aceite carregar MagicObejct Desktop se o Revit solicitar.'
