param([Parameter(Mandatory=$true)][string]$Payload, [Parameter(Mandatory=$true)][string]$Output)
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot 'Setup.cpp'
$visual = Join-Path $PSScriptRoot '../src/DesktopVisuals.cpp'
$icon = (Resolve-Path (Join-Path $PSScriptRoot '../assets/MagicObejct.ico')).Path
$payloadDir = (Resolve-Path -LiteralPath $Payload).Path
$outputFile = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$stage = Join-Path ([IO.Path]::GetDirectoryName($outputFile)) ('setup-build-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
Push-Location $stage
try {
    & tar.exe -a -cf Payload.zip -C $payloadDir .
    if ($LASTEXITCODE) { throw 'ZIP creation failed' }
    Copy-Item -LiteralPath $icon -Destination 'App.ico'
    @('101 ICON "App.ico"') | Set-Content -Encoding ASCII Uninstall.rc
    & rc.exe /nologo /fo Uninstall.res Uninstall.rc
    if ($LASTEXITCODE) { throw 'Uninstaller resource compilation failed' }
    & cl.exe /nologo /std:c++17 /EHsc /MT /O2 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /utf-8 $source $visual Uninstall.res User32.lib Gdi32.lib Gdiplus.lib Shell32.lib Ole32.lib Uuid.lib Dwmapi.lib Comctl32.lib Uxtheme.lib Advapi32.lib /Fe:Uninstall.exe /link /SUBSYSTEM:WINDOWS
    if ($LASTEXITCODE) { throw 'Uninstaller compilation failed' }
    @('1 RCDATA "Payload.zip"','2 RCDATA "Uninstall.exe"','101 ICON "App.ico"') | Set-Content -Encoding ASCII Setup.rc
    & rc.exe /nologo /fo Setup.res Setup.rc
    if ($LASTEXITCODE) { throw 'Resource compilation failed' }
    & cl.exe /nologo /std:c++17 /EHsc /MT /O2 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /utf-8 $source $visual Setup.res User32.lib Gdi32.lib Gdiplus.lib Shell32.lib Ole32.lib Uuid.lib Dwmapi.lib Comctl32.lib Uxtheme.lib Advapi32.lib "/Fe:$outputFile" /link /SUBSYSTEM:WINDOWS
    if ($LASTEXITCODE) { throw 'Installer compilation failed' }
} finally {
    Pop-Location
    $resolved = (Resolve-Path -LiteralPath $stage).Path
    if ($resolved -eq $stage -and (Split-Path -Leaf $resolved) -like 'setup-build-*') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}

