param(
    [Parameter(Mandatory=$true)][string]$Package,
    [Parameter(Mandatory=$true)][string]$PluginDir
)
# Run only on a disposable Windows CI worker. This performs a real silent install/uninstall.
$ErrorActionPreference = 'Stop'

function Get-FileDigest([string]$Path) {
    $Hasher = [Security.Cryptography.SHA256]::Create()
    $Stream = [IO.File]::OpenRead($Path)
    try { return [BitConverter]::ToString($Hasher.ComputeHash($Stream)).Replace('-', '').ToLowerInvariant() }
    finally { $Stream.Dispose(); $Hasher.Dispose() }
}

$Package = (Resolve-Path $Package).Path
$PluginDir = (Resolve-Path $PluginDir).Path
$Target = Join-Path $env:CommonProgramFiles 'VST3/GrooveStack.vst3'
$Support = Join-Path $env:ProgramFiles 'GrooveStack Audio/GrooveStack'
if ((Test-Path $Target) -or (Test-Path $Support)) { throw 'Refusing to overwrite an existing installation during verification.' }
$LogDir = Join-Path (Split-Path $Package) 'verification'
New-Item -ItemType Directory -Force $LogDir | Out-Null
$UserData = Join-Path $env:APPDATA 'GrooveStack'
New-Item -ItemType Directory -Force $UserData | Out-Null
$Sentinel = Join-Path $UserData ('installer-test-' + [Guid]::NewGuid().ToString('N') + '.txt')
Set-Content $Sentinel 'Preserve user data'
try {
    $Install = Start-Process $Package -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',"/LOG=`"$(Join-Path $LogDir 'install.log')`"") -Wait -PassThru
    if ($Install.ExitCode -ne 0) { throw "Silent installation failed: $($Install.ExitCode)" }
    $Files = Get-ChildItem $PluginDir -File -Recurse
    if ($Files.Count -eq 0) { throw 'Empty source plugin bundle.' }
    foreach ($File in $Files) {
        $Relative = [IO.Path]::GetRelativePath($PluginDir, $File.FullName)
        $Installed = Join-Path $Target $Relative
        if (-not (Test-Path $Installed)) { throw "Missing installed file: $Relative" }
        if ((Get-FileDigest $Installed) -ne (Get-FileDigest $File.FullName)) { throw "Installed bytes differ: $Relative" }
    }
    $Binary = Join-Path $Target 'Contents/x86_64-win/GrooveStack.vst3'
    $Bytes = [IO.File]::ReadAllBytes($Binary)
    $PeOffset = [BitConverter]::ToInt32($Bytes, 0x3c)
    if ([BitConverter]::ToUInt16($Bytes,$PeOffset+4) -ne 0x8664) { throw 'Plugin is not an x64 PE binary.' }
    $Dependencies = (& dumpbin.exe /dependents $Binary | Out-String)
    if ($LASTEXITCODE -ne 0) { throw 'Cannot inspect plugin DLL dependencies.' }
    if ($Dependencies -match '(?i)(VCRUNTIME140|MSVCP140)[^\s]*\.dll') { throw 'Unexpected external Visual C++ runtime requirement.' }
    if (-not (Test-Path (Join-Path $Support 'Notices/JUCE.md'))) { throw 'Dependency notices missing.' }
    $Uninstaller = Join-Path $Support 'unins000.exe'
    if (-not (Test-Path $Uninstaller)) { throw 'Windows uninstaller missing.' }
    Write-Host "PASS: x64 plugin installed to $Target; all $($Files.Count) payload files match; no separate MSVC runtime required"
    $Remove = Start-Process $Uninstaller -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',"/LOG=`"$(Join-Path $LogDir 'uninstall.log')`"") -Wait -PassThru
    if ($Remove.ExitCode -ne 0) { throw "Silent uninstallation failed: $($Remove.ExitCode)" }
    if (Test-Path $Binary) { throw 'Plugin binary remains after uninstall.' }
    if (-not (Test-Path $Sentinel)) { throw 'Uninstaller removed user data.' }
    Write-Host 'PASS: silent uninstall removed the plugin and preserved user data'
    Set-Content (Join-Path $LogDir 'result.txt') 'PASS: install location, payload hashes, x64 PE, static runtime, dependency notices, uninstall, user-data preservation'
} finally {
    Remove-Item $Sentinel -Force -ErrorAction SilentlyContinue
}
