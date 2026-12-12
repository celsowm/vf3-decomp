<#
.SYNOPSIS
Lists disposable files in this VF3tb checkout. Pass -Apply to remove them.
.DESCRIPTION
The default scope covers Python bytecode and old packaging/build temporaries.
-BuildCache also removes compiled objects and static libraries from configured
builds of this checkout. Existing executables and assets stay available, but
the next build recompiles the removed objects. Run when builds are idle.
.EXAMPLE
./tools/clean_repo.ps1 -BuildCache -List
.EXAMPLE
./tools/clean_repo.ps1 -BuildCache -Apply
#>
[CmdletBinding(SupportsShouldProcess)]
param(
    [switch]$Apply,
    [switch]$BuildCache,
    [switch]$List,
    [ValidateRange(1, 3650)][int]$TemporaryDays = 3
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
$cutoff = [DateTime]::UtcNow.AddDays(-$TemporaryDays)
$reparse = [IO.FileAttributes]::ReparsePoint
$comparison = if ($IsLinux -or $IsMacOS) { [StringComparison]::Ordinal } else { [StringComparison]::OrdinalIgnoreCase }
$comparer = if ($comparison -eq [StringComparison]::Ordinal) { [StringComparer]::Ordinal } else { [StringComparer]::OrdinalIgnoreCase }
$entries = [Collections.Generic.Dictionary[string, object]]::new($comparer)
$trackedPaths = [Collections.Generic.HashSet[string]]::new($comparer)

function Get-SafeItem([string]$RelativePath) {
    $current = $repo
    foreach ($part in ($RelativePath -split '/')) {
        if ($part -in '', '.', '..' -or $part.IndexOfAny([char[]]'\:') -ge 0) {
            throw "Unsafe repo path: $RelativePath"
        }
        $current = Join-Path $current $part
        if (-not (Test-Path -LiteralPath $current)) { return }
        $item = Get-Item -LiteralPath $current -Force
        if ($item.Attributes -band $reparse) { return }
    }
    $item
}

function Add-Candidate([IO.FileInfo]$File, [string]$Category) {
    $prefix = $repo + [IO.Path]::DirectorySeparatorChar
    if (-not $File.FullName.StartsWith($prefix, $comparison)) { throw "Path outside the repo: $($File.FullName)" }
    $relative = $File.FullName.Substring($prefix.Length).Replace('\', '/')
    if ($trackedPaths.Contains($relative) -or ($File.Attributes -band $reparse)) { return }
    $entries[$relative] = [pscustomobject]@{
        Path = $relative
        Category = $Category
        Bytes = $File.Length
        Modified = $File.LastWriteTimeUtc
        Created = $File.CreationTimeUtc
    }
}

function Test-ArArchive([IO.FileInfo]$File) {
    if ($File.Length -lt 8) { return $false }
    try {
        $stream = $File.Open([IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        try {
            $header = [byte[]]::new(8)
            if ($stream.Read($header, 0, $header.Length) -ne $header.Length) { return $false }
            return [Text.Encoding]::ASCII.GetString($header) -cin "!<arch>`n", "!<thin>`n"
        } finally {
            $stream.Dispose()
        }
    } catch [IO.IOException] {
        return $false
    }
}

function Find-BuildObjects([IO.DirectoryInfo]$Directory) {
    foreach ($item in (Get-ChildItem -LiteralPath $Directory.FullName -Force)) {
        if ($item.Attributes -band $reparse) { continue }
        if ($item.PSIsContainer) {
            Find-BuildObjects $item
        } elseif ($item.Name -match '\.(?:obj|o)(?:\.d)?$') {
            Add-Candidate $item 'Compiled objects'
        }
    }
}

# Directory discovery starts from source files known to Git. A gitignored
# emulator checkout, SDK, capture tree or local virtualenv is never walked.
$git = (Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $git -and $env:ProgramFiles) {
    $standardGit = Join-Path $env:ProgramFiles 'Git/cmd/git.exe'
    if (Test-Path -LiteralPath $standardGit -PathType Leaf) { $git = $standardGit }
}
if (-not $git) { throw 'Git is required to identify and preserve tracked files' }
$indexed = @(& $git -C $repo -c core.quotePath=false ls-files --cached)
if ($LASTEXITCODE -ne 0) { throw 'Could not read the Git index' }
foreach ($path in $indexed) { [void]$trackedPaths.Add($path) }
$untracked = @(& $git -C $repo -c core.quotePath=false ls-files --others --exclude-standard -- tools tests src)
if ($LASTEXITCODE -ne 0) { throw 'Could not find project source directories' }
$cacheDirectories = [Collections.Generic.HashSet[string]]::new($comparer)
foreach ($path in ($indexed + $untracked)) {
    if ($path -match '^((?:tools|tests|src)(?:/[^/]+)*)/[^/]+\.py$') {
        [void]$cacheDirectories.Add("$($Matches[1])/__pycache__")
    }
}
foreach ($relative in $cacheDirectories) {
    $directory = Get-SafeItem $relative
    if ($directory -and $directory.PSIsContainer) {
        foreach ($file in (Get-ChildItem -LiteralPath $directory.FullName -Force -File -Filter '*.pyc')) {
            Add-Candidate $file 'Python bytecode'
        }
    }
}

foreach ($build in 'build', 'build_sdl', 'build_tmu') {
    $cache = Get-SafeItem "$build/CMakeCache.txt"
    if (-not $cache -or $cache.PSIsContainer) { continue }
    $settings = Get-Content -LiteralPath $cache.FullName
    $homeLine = $settings | Where-Object { $_.StartsWith('CMAKE_HOME_DIRECTORY:INTERNAL=') } | Select-Object -First 1
    if (-not $homeLine -or $settings -notcontains 'CMAKE_PROJECT_NAME:STATIC=vf3decomp') { continue }
    $source = [IO.Path]::GetFullPath(($homeLine -split '=', 2)[1])
    if (-not $source.Equals($repo, $comparison)) { continue }

    foreach ($file in (Get-ChildItem -LiteralPath $cache.DirectoryName -Force -File)) {
        if ($file.Attributes -band $reparse) { continue }
        if ($file.LastWriteTimeUtc -lt $cutoff) {
            if ($file.Name -cmatch '^st[A-Za-z0-9]{6}$' -and (Test-ArArchive $file)) {
                Add-Candidate $file 'Abandoned archiver files'
            } elseif ($file.Name -match '^vf3_assets\.vfa(?:\.json)?\.tmp-[a-z0-9_]+$') {
                Add-Candidate $file 'Abandoned asset packaging files'
            }
        }
        if ($BuildCache -and $file.Name -match '^(?:lib)?vf3[a-z0-9_]+\.(?:a|lib)$' -and (Test-ArArchive $file)) {
            Add-Candidate $file 'Static libraries'
        }
    }
    if ($BuildCache) {
        $directory = Get-SafeItem "$build/CMakeFiles"
        if ($directory -and $directory.PSIsContainer) {
            foreach ($target in (Get-ChildItem -LiteralPath $directory.FullName -Directory -Filter '*.dir' -Force)) {
                if (-not ($target.Attributes -band $reparse)) { Find-BuildObjects $target }
            }
        }
    }
}

$plan = @($entries.Values | Sort-Object Path)
foreach ($group in ($plan | Group-Object Category | Sort-Object Name)) {
    $bytes = ($group.Group | Measure-Object Bytes -Sum).Sum
    '{0,-34} {1,6} files {2,10:N2} MiB' -f $group.Name, $group.Count, ($bytes / 1MB)
}
if ($List) {
    foreach ($entry in $plan) { '{0,12}  {1}' -f $entry.Bytes, $entry.Path }
}
$totalBytes = ($plan | Measure-Object Bytes -Sum).Sum
'Total: {0} files, {1:N2} MiB (logical size)' -f $plan.Count, ($totalBytes / 1MB)
if (-not $Apply) {
    'Preview only. Use -Apply to remove the listed files.'
    return
}

$removed = 0
$removedBytes = 0L
$failed = 0
foreach ($entry in $plan) {
    try {
        $file = Get-SafeItem $entry.Path
        if (-not $file -or $file.PSIsContainer -or $file.Length -ne $entry.Bytes -or
            $file.LastWriteTimeUtc -ne $entry.Modified -or $file.CreationTimeUtc -ne $entry.Created) {
            throw 'file changed since planning'
        }
        if ($PSCmdlet.ShouldProcess($entry.Path, 'Remove generated file')) {
            Remove-Item -LiteralPath $file.FullName
            $removed++
            $removedBytes += $entry.Bytes
        }
    } catch {
        $failed++
        Write-Warning "$($entry.Path): $_"
    }
}
'Removed: {0} files, {1:N2} MiB (logical size)' -f $removed, ($removedBytes / 1MB)
if ($failed) { throw "$failed file(s) could not be removed" }
