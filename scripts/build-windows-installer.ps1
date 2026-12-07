param(
    [Parameter(Mandatory=$true)][string]$BuildDir,
    [Parameter(Mandatory=$true)][string]$Version,
    [Parameter(Mandatory=$true)][string]$Configuration,
    [Parameter(Mandatory=$true)][string]$NoticesDir
)
$ErrorActionPreference = 'Stop'

function Get-FileDigest([string]$Path) {
    $Hasher = [Security.Cryptography.SHA256]::Create()
    $Stream = [IO.File]::OpenRead($Path)
    try { return [BitConverter]::ToString($Hasher.ComputeHash($Stream)).Replace('-', '').ToLowerInvariant() }
    finally { $Stream.Dispose(); $Hasher.Dispose() }
}

$BuildDir = (Resolve-Path $BuildDir).Path
$PluginDir = Join-Path $BuildDir "GrooveStack_artefacts/$Configuration/VST3/GrooveStack.vst3"
$Binary = Join-Path $PluginDir 'Contents/x86_64-win/GrooveStack.vst3'
if (-not (Test-Path $Binary)) { throw "Windows x64 VST3 is missing: $Binary" }
$Compiler = Get-Command ISCC.exe -ErrorAction SilentlyContinue
if ($Compiler) { $Compiler = $Compiler.Source } else {
    $Compiler = @(
        "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
        "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
        "$env:ProgramFiles\Inno Setup 7\ISCC.exe"
    ) | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $Compiler) { throw 'Inno Setup 6.3+ is required; put ISCC.exe on PATH or install Inno Setup.' }
$OutputDir = Join-Path $BuildDir 'installers'
New-Item -ItemType Directory -Force $OutputDir | Out-Null
$Stage = Join-Path $OutputDir ('.stage-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $Stage | Out-Null
try {
    $Script = Join-Path $PSScriptRoot '../packaging/windows/GrooveStack.iss'
    & $Compiler "/DAppVersion=$Version" "/DPluginDir=$PluginDir" "/DNoticesDir=$NoticesDir" "/DInstallerOutput=$Stage" $Script
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed: $LASTEXITCODE" }
    $Name = "GrooveStack-$Version-Windows-x64-Setup.exe"
    $Package = Join-Path $Stage $Name
    if (-not (Test-Path $Package)) { throw 'Installer compiler produced no executable.' }
    # Optional signing uses a certificate already available in the Windows certificate store.
    if ($env:GROOVESTACK_WINDOWS_CERTIFICATE_SHA1) {
        & signtool.exe sign /sha1 $env:GROOVESTACK_WINDOWS_CERTIFICATE_SHA1 /fd SHA256 /tr 'http://timestamp.digicert.com' /td SHA256 $Package
        if ($LASTEXITCODE -ne 0) { throw "Installer signing failed: $LASTEXITCODE" }
    }
    Move-Item -Force $Package (Join-Path $OutputDir $Name)
    $Digest = Get-FileDigest (Join-Path $OutputDir $Name)
    [IO.File]::WriteAllText((Join-Path $OutputDir "$Name.sha256"), "$Digest  $Name`n")
    Write-Host "Installer ready: $(Join-Path $OutputDir $Name)"
} finally {
    Remove-Item -Recurse -Force $Stage -ErrorAction SilentlyContinue
}
