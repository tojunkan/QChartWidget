# Run after building QChartUnitTests with the matching Qt bin directory on PATH.
param(
    [string]$Build = 'build-mingw',
    [string]$Batch = ('s1_lifecycle_' + (Get-Date -Format 'yyyyMMdd_HHmmss'))
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if ($Batch -notmatch '^s1_lifecycle_[a-zA-Z0-9_-]+$') { throw 'Invalid batch name' }
$exe = (Resolve-Path (Join-Path $root "$Build/Test/unit/QChartUnitTests.exe")).Path
$out = New-Item -ItemType Directory -Path (Join-Path $root "docs/testing/evidence/$Batch")
$classes = 'TestWidgetLifecycle','TestObjectTeardown','TestGlHostLifecycle'
$inventory = foreach ($class in $classes) {
    $cases = & $exe -platform offscreen -test $class -datatags
    if ($LASTEXITCODE -or !$cases) { throw "No cases: $class" }
    $cases
}
$inventory | Set-Content "$out/inventory.txt" -Encoding utf8
@("HEAD $(git -C $root rev-parse HEAD)", "Executable $Build $( (Get-FileHash $exe).Hash )",
  "Command: Test/unit/run_s1.ps1 -Build $Build -Batch $Batch",
  'Arguments: -platform PLATFORM -test CLASS SLOT[:TAG] -nocrashhandler -o FILE,txt',
  'Working tree:', (git -C $root status --short -- src include Test/unit)) |
    Set-Content "$out/environment.txt" -Encoding utf8
$results = foreach ($row in $inventory) {
    $class,$slot,$tag = $row.Trim() -split '\s+',3
    if ($class -notin $classes -or !$slot) { throw "Unknown row: $row" }
    $platform = if ($class -eq 'TestGlHostLifecycle') {'windows'} else {'offscreen'}
    $case = $slot
    if ($tag) { $case += ":$tag" }
    $file = $case.Replace(':','_') + '.txt'
    $path = Join-Path $out $file
    & $exe -platform $platform -test $class $case -nocrashhandler -o "$path,txt" | Out-Null
    $code = $LASTEXITCODE
    $log = if (Test-Path $path) {Get-Content $path -Raw -Encoding utf8}
    $status = if (!$log -or $log -notmatch 'Totals:') {'INCOMPLETE'}
              elseif ($log -match 'QFATAL|FAIL!' -or $code) {'FAIL'}
              elseif ($log -match 'SKIP\s+:') {'SKIP'}
              elseif ($log.Contains("${class}::$slot(")) {'PASS'} else {'EMPTY'}
    [pscustomobject]@{Class=$class; Slot=$slot; Tag=$tag; Platform=$platform; Exit=$code; Status=$status; Log=$file}
}
$results | Export-Csv "$out/results.csv" -NoTypeInformation -Encoding utf8
# Publish completed runs, including failures. Keep machine-specific logs local.
$results | Select-Object Class,Slot,Tag,Platform,Exit,Status |
    Export-Csv (Join-Path $root 'docs/testing/S1_latest.csv') -NoTypeInformation -Encoding utf8
$results | Group-Object Status | Select-Object Name,Count
if ($results.Status -ne 'PASS') { exit 1 }
