param(
    [Parameter(Mandatory)][string]$Data,
    [switch]$Inland,
    [switch]$Grounding
)
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot '../build-prototype'
$cache = Get-Content (Join-Path $build 'CMakeCache.txt')
$qt = ($cache | Select-String '^Qt6_DIR:[^=]+=(.*)$').Matches.Groups[1].Value
$compiler = ($cache | Select-String '^CMAKE_CXX_COMPILER:[^=]+=(.*)$').Matches.Groups[1].Value
$previous = $env:PATH
try {
    $env:PATH = "$(Join-Path $qt '../../../bin');$(Split-Path $compiler);$previous"
    $options = @()
    if ($Inland) { $options += '--inland' }
    if ($Grounding) { $options += '--grounding' }
    & (Join-Path $build 'CoastlineDemo.exe') $Data @options
    if ($LASTEXITCODE) { throw "CoastlineDemo exited with code $LASTEXITCODE" }
} finally {
    $env:PATH = $previous
}
