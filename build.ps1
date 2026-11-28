# Configure, compile, test and optionally install with MSVC or MinGW.
[CmdletBinding()]
param(
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [string]$BuildDir,
    [string]$Generator,
    [string]$Architecture,
    [ValidateRange(1,256)][int]$Jobs = 4,
    [ValidateSet('17','20','23')][string]$Standard = '17',
    [switch]$Headless,
    [switch]$CoreOnly,
    [switch]$SkipTests,
    [switch]$ForceFetchDependencies,
    [switch]$NoFetchDependencies,
    [string]$DependencyArchiveDir,
    [switch]$ForceWxFetch,
    [switch]$NoWxFetch,
    [string]$WxSourceArchive,
    [string]$InstallPrefix,
    [string[]]$CMakeArgs = @()
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (-not $BuildDir) {
    $mode = if ($Headless) { 'headless-' } else { '' }
    $BuildDir = Join-Path $root ('build-' + $mode + $Configuration.ToLowerInvariant())
}
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$logs = Join-Path $BuildDir 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
if (($ForceWxFetch -and $NoWxFetch) -or ($ForceFetchDependencies -and ($NoFetchDependencies -or $NoWxFetch)) -or ($NoFetchDependencies -and ($ForceWxFetch -or $WxSourceArchive))) { throw 'Conflicting dependency fetch options.' }
Get-Command cmake -ErrorAction Stop | Out-Null
function Invoke-Logged([string]$Phase, [string]$Tool, [string[]]$Arguments) {
    Write-Host "[$Phase] $Tool $($Arguments -join ' ')"
    # Native stderr is diagnostic output, not necessarily a failure.
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $Tool @Arguments 2>&1 | Tee-Object -FilePath (Join-Path $logs "$Phase.log")
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $previous }
    if ($code -ne 0) { throw "$Phase failed (exit $code). See $logs/$Phase.log" }
}
$gui = if ($Headless) { 'OFF' } else { 'ON' }
$example = if ($CoreOnly) { 'OFF' } else { 'ON' }
$tests = if ($SkipTests) { 'OFF' } else { 'ON' }
$configure = @('-S',$root,'-B',$BuildDir,"-DCMAKE_BUILD_TYPE=$Configuration","-DCMAKE_CXX_STANDARD=$Standard","-DDODEV_BUILD_GUI=$gui","-DDODEV_BUILD_EXAMPLE=$example","-DDODEV_BUILD_TESTS=$tests",'-DDODEV_WX_FETCH_PROGRESS=ON')
if ($Generator) { $configure += @('-G',$Generator) }
if ($Architecture) { $configure += @('-A',$Architecture) }
# Explicitly select dependency policy on each invocation, even with a reused cache.
if ($NoFetchDependencies) {
    $configure += @('-DDODEV_FETCH_DEPS=OFF','-DDODEV_FORCE_FETCH_DEPS=OFF','-DDODEV_FETCH_WXWIDGETS=OFF','-DDODEV_WX_FORCE_FETCH=OFF')
} elseif ($ForceFetchDependencies) {
    $configure += @('-DDODEV_FETCH_DEPS=ON','-DDODEV_FORCE_FETCH_DEPS=ON','-DDODEV_FETCH_WXWIDGETS=ON','-DDODEV_WX_FORCE_FETCH=ON')
} else {
    $configure += @('-DDODEV_FETCH_DEPS=ON','-DDODEV_FORCE_FETCH_DEPS=OFF','-DDODEV_FETCH_WXWIDGETS=ON','-DDODEV_WX_FORCE_FETCH=OFF')
}
$configure += '-DDODEV_DEPS_PROGRESS=ON'
if ($DependencyArchiveDir) { $configure += "-DDODEV_DEPS_ARCHIVE_DIR=$([IO.Path]::GetFullPath($DependencyArchiveDir))" }
if ($ForceWxFetch) { $configure += '-DDODEV_WX_FORCE_FETCH=ON' }
if ($NoWxFetch) { $configure += '-DDODEV_FETCH_WXWIDGETS=OFF'; $configure += '-DDODEV_WX_FORCE_FETCH=OFF' }
if ($WxSourceArchive) { $configure += "-DDODEV_WX_SOURCE_ARCHIVE=$WxSourceArchive" }
$configure += $CMakeArgs
Invoke-Logged 'configure' 'cmake' $configure
Invoke-Logged 'build' 'cmake' @('--build',$BuildDir,'--config',$Configuration,'--parallel',"$Jobs")
if (-not $SkipTests) { Invoke-Logged 'tests' 'ctest' @('--test-dir',$BuildDir,'-C',$Configuration,'--output-on-failure') }
if ($InstallPrefix) { Invoke-Logged 'install' 'cmake' @('--install',$BuildDir,'--config',$Configuration,'--prefix',$InstallPrefix) }
Write-Host "Build successful. Logs: $logs"
