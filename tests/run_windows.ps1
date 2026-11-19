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
    foreach ($Solution in @('Flux_DLL\Flux_DLL.sln','Injector_EXE\Injector_EXE.sln')) {
        $SolutionName = [IO.Path]::GetFileNameWithoutExtension($Solution)
        $BuildLog = Join-Path $Evidence "$SolutionName-$Config.txt"
        $Binlog = Join-Path $Evidence "$SolutionName-$Config.binlog"
        & $MsbuildPath (Join-Path $FluxRoot $Solution) /m /t:Build "/p:Configuration=$Config" /p:Platform=x64 "/bl:$Binlog" /v:minimal 2>&1 | Tee-Object -FilePath $BuildLog
        if ($LASTEXITCODE -ne 0) { throw "$SolutionName $Config build failed; inspect $BuildLog" }
    }
    $Bin = Join-Path $FluxRoot "bin\x64\$Config"
    & (Join-Path $Bin 'flux_core_tests.exe') 2>&1 | Tee-Object -FilePath (Join-Path $Evidence "core-$Config.txt")
    if ($LASTEXITCODE -ne 0) { throw "Core tests failed in $Config" }
    # No standalone host or its launcher flags remain in this release.
    & (Join-Path $Bin 'injector.exe') --help 2>&1 | Tee-Object -FilePath (Join-Path $Evidence "launcher-help-$Config.txt")
    if ($LASTEXITCODE -ne 0) { throw "Launcher help failed in $Config" }
}
'Requested DLL, injector and core test checks completed. In-game and live offset probes require a private -insecure CS2 session.' |
    Tee-Object -FilePath (Join-Path $Evidence 'automated-summary.txt')
