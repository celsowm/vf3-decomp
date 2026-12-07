param(
    [Parameter(Mandatory = $true)][string] $DreamRecomp,
    [string] $Build = (Join-Path $DreamRecomp 'build'),
    [switch] $CheckSlotSr,
    [switch] $CheckSlotT,
    [switch] $CheckBridge
)

$ErrorActionPreference = 'Stop'
$DreamRecomp = (Resolve-Path -LiteralPath $DreamRecomp).Path
$Build = (Resolve-Path -LiteralPath $Build).Path
$compiler = Get-Command g++ -ErrorAction Stop
$out = Join-Path $Build 'probe_ram_irq.exe'
$archives = @(
    'runtime/libdream_runtime.a',
    'third_party/libchdr/libchdr-static.a',
    'third_party/libchdr/deps/lzma-26.02/libchdr-lzma.a',
    'third_party/libchdr/deps/miniz-3.1.2/libminiz.a',
    'third_party/libchdr/deps/zstd-1.5.7/libzstd.a',
    'translator/libdream_sh4_decoder.a'
) | ForEach-Object { (Resolve-Path -LiteralPath (Join-Path $Build $_)).Path }

if ($CheckBridge) {
    if ($CheckSlotSr -or $CheckSlotT) { throw 'Choose one probe mode per run.' }
    $c = Get-Command gcc -ErrorAction Stop
    $obj = Join-Path $Build 'probe_ram_executor.o'
    $out = Join-Path $Build 'probe_ram_executor.exe'
    & $c.Source -std=c99 -Wall -Wextra -Werror -c (Join-Path $PSScriptRoot 'probe_ram_executor.c') -o $obj
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $compiler.Source -std=c++20 -Wall -Wextra -Werror -DDREAM_DEV_INTERPRETER=1 `
        -isystem (Join-Path $DreamRecomp 'runtime/include') `
        (Join-Path $PSScriptRoot 'ram_executor.cpp') $obj @archives -o $out
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $out
    exit $LASTEXITCODE
}

& $compiler.Source -std=c++20 -DDREAM_DEV_INTERPRETER=1 `
    -I (Join-Path $DreamRecomp 'runtime/include') `
    (Join-Path $PSScriptRoot 'probe_ram_irq.cpp') @archives -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($CheckSlotSr -and $CheckSlotT) { throw 'Choose one RTE slot check per run.' }
if ($CheckSlotSr) { & $out --check-slot-sr }
elseif ($CheckSlotT) { & $out --check-slot-t }
else { & $out }
exit $LASTEXITCODE
