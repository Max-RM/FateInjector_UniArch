[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Position = 0)]
    [ValidateSet('all', 'x64', 'x86', 'ARM32', 'ARM64')]
    [string]$Target = 'all'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cacheRoot = Join-Path $root 'build'
if (-not (Test-Path -LiteralPath $cacheRoot)) { return }
if ((Get-Item -LiteralPath $cacheRoot -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
    throw "Expected a project directory, not a link: $cacheRoot"
}

foreach ($arch in 'x64', 'x86', 'ARM32', 'ARM64') {
    if ($Target -ne 'all' -and $Target -ne $arch) { continue }
    $build = Join-Path $cacheRoot $arch
    if (-not (Test-Path -LiteralPath $build)) { continue }
    if (((Get-Item -LiteralPath $build -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        -not (Test-Path -LiteralPath (Join-Path $build '.fateinjector-cache') -PathType Leaf)) {
        Write-Warning "Skipping directory not owned by the build script: $build"
        continue
    }
    if ($PSCmdlet.ShouldProcess($build, 'Remove CMake and wxWidgets build cache')) {
        $lock = [IO.File]::Open((Join-Path $cacheRoot "$arch.lock"), 'OpenOrCreate', 'ReadWrite', 'None')
        try {
            if ([IO.Directory]::Exists($build)) {
                [IO.Directory]::Delete($build, $true)
                Write-Host "Removed: $build"
            }
        } finally {
            $lock.Dispose()
        }
    }
}
