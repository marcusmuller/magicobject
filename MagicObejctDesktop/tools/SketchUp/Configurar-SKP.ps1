[CmdletBinding()]
param([string]$SdkZip, [string]$SdkFolder, [string]$AppFolder, [switch]$InstallTools,
    [switch]$Graphical, [string]$Language)
$ErrorActionPreference = 'Stop'

function Skp-Message([string]$Text) {
    Add-Type -AssemblyName System.Windows.Forms
    [void][Windows.Forms.MessageBox]::Show($Text, 'MagicObject Desktop · SKP')
}

trap {
    if ($Graphical) { Skp-Message $_.Exception.Message }
    else { [Console]::Error.WriteLine($_.Exception.Message) }
    exit 1
}

function Find-AppFolder {
    if ($AppFolder) { return (Resolve-Path -LiteralPath $AppFolder).Path }
    foreach ($candidate in @("$PSScriptRoot/../..", "$PSScriptRoot/../../build/desktop")) {
        if (Test-Path -LiteralPath "$candidate/MagicObejctDesktop.exe" -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    throw 'Informe -AppFolder com a pasta do MagicObject. / Pass -AppFolder with the MagicObject program folder.'
}

function Select-SdkZip {
    Add-Type -AssemblyName System.Windows.Forms
    $picker = New-Object Windows.Forms.OpenFileDialog
    try {
        $picker.Title = 'SketchUp Desktop SDK (Windows x64)'
        $picker.Filter = 'SDK ZIP (*.zip)|*.zip'
        if ($picker.ShowDialog() -eq [Windows.Forms.DialogResult]::OK) { return $picker.FileName }
    } finally { $picker.Dispose() }
}

function Select-SdkAction {
    Add-Type -AssemblyName System.Windows.Forms
    $index = if ($Language -eq 'en') { 1 } elseif ($Language -eq 'es') { 2 } else { 0 }
    $notes = @(
        "Abra a página da Trimble, aceite os termos e baixe o ZIP do SDK para Windows x64. Depois, selecione o ZIP baixado.$([Environment]::NewLine)$([Environment]::NewLine)Recurso experimental. Requer internet e compilação local (30 s a 2 min). Se faltarem ferramentas C++, reserve cerca de 2 GB ou mais e tempo adicional.",
        "Open Trimble’s page, accept the terms and download the Windows x64 SDK ZIP. Then select the downloaded ZIP.$([Environment]::NewLine)$([Environment]::NewLine)Experimental. Requires internet and a local build (30 sec to 2 min). If C++ tools are missing, allow about 2 GB or more and extra time.",
        "Abre la página de Trimble, acepta los términos y descarga el ZIP del SDK para Windows x64. Luego selecciona el ZIP descargado.$([Environment]::NewLine)$([Environment]::NewLine)Experimental. Requiere internet y compilación local (30 s a 2 min). Si faltan herramientas C++, reserva unos 2 GB o más y tiempo adicional.")
    $form = New-Object Windows.Forms.Form
    try {
        $form.Text = 'MagicObject Desktop · SKP'
        $form.StartPosition = 'CenterScreen'
        $form.ClientSize = New-Object Drawing.Size(535, 192)
        $form.FormBorderStyle = 'FixedDialog'
        $form.MaximizeBox = $false
        $form.MinimizeBox = $false
        $form.Font = New-Object Drawing.Font('Segoe UI', 10)
        $label = New-Object Windows.Forms.Label
        $label.Text = $notes[$index]
        $label.SetBounds(18, 18, 500, 112)
        $form.Controls.Add($label)
        $names = @(
            @('Abrir página da Trimble','Open Trimble website','Abrir la página de Trimble'),
            @('Selecionar ZIP…','Select ZIP…','Seleccionar ZIP…'),
            @('Pular SKP','Skip SKP','Omitir SKP'))
        $buttons = for ($i=0; $i -lt 3; ++$i) {
            $button = New-Object Windows.Forms.Button
            $button.Text = $names[$i][$index]
            $button.SetBounds((18 + 170*$i), 141, 160, 31)
            $form.Controls.Add($button)
            $button
        }
        $buttons[0].Add_Click({ Start-Process 'https://extensions.sketchup.com/sketchup-sdk' })
        $buttons[1].DialogResult = 'OK'
        $buttons[2].DialogResult = 'Cancel'
        $form.CancelButton = $buttons[2]
        return $form.ShowDialog() -eq 'OK'
    } finally { $form.Dispose() }
}

function Test-Compiler {
    if (!(Get-Command cl.exe -ErrorAction SilentlyContinue) -or !$env:INCLUDE -or !$env:LIB) { return $false }
    if ($env:VSCMD_ARG_TGT_ARCH -and $env:VSCMD_ARG_TGT_ARCH -ne 'x64') { return $false }
    foreach ($include in ($env:INCLUDE -split ';')) {
        if ($include -and (Test-Path -LiteralPath (Join-Path $include.Trim('"') 'Windows.h') -PathType Leaf)) { return $true }
    }
    return $false
}

function Enable-Compiler {
    if (Test-Compiler) { return $true }
    $vswhere = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (!(Test-Path -LiteralPath $vswhere)) { return $false }
    $installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or !$installation) { return $false }
    $environment = Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
    if (!(Test-Path -LiteralPath $environment)) { return $false }
    $variables = & $env:ComSpec /d /c ('call "{0}" -no_logo -arch=x64 -host_arch=x64 >nul && set' -f $environment)
    if ($LASTEXITCODE -ne 0) { return $false }
    foreach ($line in $variables) {
        if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') }
    }
    return (Test-Compiler)
}

function Install-Compiler([string]$Scratch) {
    $installer = Join-Path $Scratch 'vs_BuildTools.exe'
    Write-Host 'Baixando ferramentas Microsoft C++ / Downloading Microsoft C++ Build Tools...'
    Invoke-WebRequest -UseBasicParsing -Uri 'https://aka.ms/vs/17/release/vs_BuildTools.exe' -OutFile $installer
    $signature = Get-AuthenticodeSignature -LiteralPath $installer
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|,)\s*CN=Microsoft Corporation(,|$)') {
        throw 'Não foi possível verificar a assinatura da Microsoft. / Microsoft signature verification failed.'
    }
    $flags = @('--wait','--passive','--norestart','--add','Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
        '--add','Microsoft.VisualStudio.Component.Windows11SDK.26100')
    $result = Start-Process -FilePath $installer -ArgumentList $flags -PassThru -Wait
    if ($result.ExitCode -eq 3010) {
        $message = 'Reinicie e execute Configurar-SKP.cmd de novo. / Restart and run Configurar-SKP.cmd again.'
        if ($Graphical) { Skp-Message $message }
        else { Write-Host $message }
        exit 2
    }
    if ($result.ExitCode -ne 0) { throw "Falha no instalador da Microsoft / Microsoft installer failed ($($result.ExitCode))." }
}

if ($SdkZip -and $SdkFolder) { throw 'Escolha -SdkZip ou -SdkFolder. / Choose either -SdkZip or -SdkFolder.' }
$app = Find-AppFolder
if (!(Test-Path -LiteralPath "$app/MagicObejctDesktop.exe" -PathType Leaf)) { throw 'MagicObject não encontrado. / MagicObject was not found.' }
if (!$SdkFolder -and !$SdkZip) {
    if ($Graphical -and !$Language -and (Test-Path -LiteralPath "$app/language.cfg")) {
        $Language = (Get-Content -LiteralPath "$app/language.cfg" -Raw).Trim()
    }
    if ($Graphical -and !(Select-SdkAction)) { return }
    Write-Host 'Selecione o ZIP oficial do SketchUp Desktop SDK para Windows x64. / Select the official Windows x64 SketchUp Desktop SDK ZIP.'
    Write-Host 'https://extensions.sketchup.com/sketchup-sdk'
    $SdkZip = Select-SdkZip
    if (!$SdkZip) {
        if ($Graphical) { Skp-Message 'Seleção cancelada. A configuração de SKP não foi alterada. / SKP setup was unchanged.' }
        return
    }
}
$source = Join-Path $PSScriptRoot 'SketchUpReader.cpp'
if (!(Test-Path -LiteralPath $source)) { $source = (Resolve-Path -LiteralPath "$PSScriptRoot/../../../ObjetoClaro/src/SketchUpReader.cpp").Path }

$tmpRoot = (Resolve-Path -LiteralPath ([IO.Path]::GetTempPath())).Path
$work = (New-Item -ItemType Directory -Path (Join-Path $tmpRoot ('magicobject-skp-'+[guid]::NewGuid().ToString('N')))).FullName
$pending = $null
try {
    if ($SdkZip) {
        $SdkFolder = Join-Path $work 'sdk'
        Expand-Archive -LiteralPath $SdkZip -DestinationPath $SdkFolder
    }
    $SdkFolder = (Resolve-Path -LiteralPath $SdkFolder).Path
    $header = Get-ChildItem -LiteralPath $SdkFolder -Recurse -File -Filter 'sketchup.h' |
        Where-Object { $_.Directory.Name -eq 'SketchUpAPI' } | Select-Object -First 1
    $library = Get-ChildItem -LiteralPath $SdkFolder -Recurse -File -Filter 'SketchUpAPI.lib' |
        Where-Object {
            $_.DirectoryName -match '(^|[\\/])x64([\\/]|$)' -and
            (Test-Path -LiteralPath (Join-Path $_.DirectoryName 'SketchUpAPI.dll') -PathType Leaf) -and
            (Test-Path -LiteralPath (Join-Path $_.DirectoryName 'SketchUpCommonPreferences.dll') -PathType Leaf)
        } | Select-Object -First 1
    if (!$header -or !$library) {
        throw 'Selecione o ZIP completo do SketchUp Desktop SDK para Windows x64. / Select the complete Windows x64 Desktop SDK ZIP.'
    }
    if (!(Enable-Compiler)) {
        if ($InstallTools) { Install-Compiler $work }
        if (!(Enable-Compiler)) { throw 'Ferramentas Microsoft C++ x64 e Windows SDK ausentes. / Microsoft C++ x64 and Windows SDK are missing.' }
    }
    $reader = Join-Path $work 'SketchUpReader.exe'
    $compile = @('/nologo','/utf-8','/std:c++17','/EHsc','/MD','/O2','/DNOMINMAX',
        "/I$($header.Directory.Parent.FullName)","/Fo$work/SketchUpReader.obj","/Fe$reader",$source,
        $library.FullName,'/link','/MACHINE:X64')
    Write-Host 'Compilando o leitor SKP / Building the SKP reader...'
    & cl.exe @compile
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $reader)) { throw 'Falha ao compilar o leitor SKP. / The SKP reader could not be built.' }

    $dest = Join-Path $app 'SKP-Trimble'
    $pending = (New-Item -ItemType Directory -Path (Join-Path $app ('.SKP-Trimble-'+[guid]::NewGuid().ToString('N')))).FullName
    $sdkFiles = @('SketchUpAPI.dll','SketchUpCommonPreferences.dll' | ForEach-Object { Join-Path $library.DirectoryName $_ })
    Copy-Item -LiteralPath (@($reader) + $sdkFiles) -Destination $pending
    $backup = $null
    if (Test-Path -LiteralPath $dest) {
        $backup = Join-Path $app ('SKP-Trimble-backup-'+[guid]::NewGuid().ToString('N'))
        $resolved = (Resolve-Path -LiteralPath $dest).Path
        if ((Split-Path $resolved -Parent) -ne $app -or !(Test-Path -LiteralPath $dest -PathType Container)) {
            throw 'Pasta SKP-Trimble inválida. / Invalid SKP-Trimble folder.'
        }
        Move-Item -LiteralPath $resolved -Destination $backup
    }
    try { Move-Item -LiteralPath $pending -Destination $dest; $pending = $null }
    catch {
        if ($backup -and !(Test-Path -LiteralPath $dest)) { Move-Item -LiteralPath $backup -Destination $dest }
        throw
    }
    Write-Host 'SKP configurado. Abra um SKP em Abrir modelo. / SKP is ready. Use Open model to open an SKP file.'
    if ($Graphical) { Skp-Message 'SKP configurado. Volte ao MagicObject e abra o arquivo novamente. / SKP is ready. Return to MagicObject and open your file again.' }
    if ($backup) { Write-Host "Cópia anterior / Previous setup: $backup" }
} finally {
    if ($pending -and (Test-Path -LiteralPath $pending)) {
        $path = (Resolve-Path -LiteralPath $pending).Path
        if ((Split-Path $path -Parent) -eq $app -and (Split-Path $path -Leaf) -match '^\.SKP-Trimble-[0-9a-f]{32}$') {
            Remove-Item -LiteralPath $path -Recurse -Force
        }
    }
    if (Test-Path -LiteralPath $work) {
        $path = (Resolve-Path -LiteralPath $work).Path
        if ((Split-Path $path -Parent) -eq $tmpRoot -and (Split-Path $path -Leaf) -match '^magicobject-skp-[0-9a-f]{32}$') {
            Remove-Item -LiteralPath $path -Recurse -Force
        }
    }
}
