param(
    [ValidateSet('Debug','Release','Both')][string]$Configuration = 'Both'
)
$ErrorActionPreference = 'Stop'
$FluxRoot = Split-Path -Parent $PSScriptRoot
$Evidence = Join-Path $FluxRoot 'docs\evidence\windows'
New-Item -ItemType Directory -Force $Evidence | Out-Null
$MsbuildCommand = Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if ($MsbuildCommand) {
    $MsbuildPath = $MsbuildCommand.Source
} else {
    $Vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path $Vswhere)) { throw 'MSBuild not found. Use the Visual Studio 2026 Developer PowerShell.' }
    $MsbuildPath = & $Vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    if (!$MsbuildPath) { throw 'MSBuild not found by vswhere.' }
}
$MsbuildPath | Set-Content (Join-Path $Evidence 'msbuild-path.txt')
& $MsbuildPath -version | Set-Content (Join-Path $Evidence 'msbuild-version.txt')
$Configurations = if ($Configuration -eq 'Both') { @('Debug','Release') } else { @($Configuration) }
foreach ($Config in $Configurations) {
    $BuildLog = Join-Path $Evidence "FLUX-$Config.txt"
    $Binlog = Join-Path $Evidence "FLUX-$Config.binlog"
    & $MsbuildPath (Join-Path $FluxRoot 'FLUX.sln') /m /t:Build "/p:Configuration=$Config" /p:Platform=x64 "/bl:$Binlog" /v:minimal 2>&1 | Tee-Object -FilePath $BuildLog
    if ($LASTEXITCODE -ne 0) { throw "FLUX $Config build failed; inspect $BuildLog" }
    $Bin = Join-Path $FluxRoot "bin\x64\$Config"
    foreach ($Filename in @('flux.dll','FluxInjector.exe','FluxLogo.png','offsets.json')) {
        if (!(Test-Path (Join-Path $Bin $Filename))) { throw "Required output missing: $Filename ($Config)" }
    }
}
'FLUX.sln (production DLL + Injector), output inventory checks completed; in-game Windows test pending.' |
    Tee-Object -FilePath (Join-Path $Evidence 'automated-summary.txt')
