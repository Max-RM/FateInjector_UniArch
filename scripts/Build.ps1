[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('all', 'x64', 'x86', 'ARM32', 'ARM64')]
    [string]$Target = 'all',

    [Parameter(Position = 1)]
    [string]$LlvmRoot,

    [Parameter(Position = 2)]
    [ValidateRange(1, 128)]
    [int]$Jobs = 2
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cacheRoot = Join-Path $root 'build'
$bin = Join-Path $root 'bin'
$toolchain = Join-Path $root 'cmake\toolchains\llvm-mingw.cmake'
$targets = [ordered]@{
    x64   = @{ Cpu = 'x86_64'; Machine = 0x8664 }
    x86   = @{ Cpu = 'i686'; Machine = 0x014C }
    ARM32 = @{ Cpu = 'armv7'; Machine = 0x01C4 }
    ARM64 = @{ Cpu = 'aarch64'; Machine = 0xAA64 }
}
$selected = $targets.Keys | Where-Object { $Target -eq 'all' -or $_ -eq $Target }

if (-not $LlvmRoot) { $LlvmRoot = $env:LLVM_MINGW_ROOT }
foreach ($directory in $PSScriptRoot, $root) {
    if ($LlvmRoot) { break }
    $pathFile = Join-Path $directory 'llvm-path.txt'
    if (Test-Path -LiteralPath $pathFile -PathType Leaf) {
        $LlvmRoot = Get-Content -LiteralPath $pathFile -TotalCount 1
    }
}
if (-not $LlvmRoot) { $LlvmRoot = 'C:\llvm-mingw' }
$LlvmRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LlvmRoot.Trim().Trim('"'))

$cmake = (Get-Command cmake -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
Get-Command ninja -CommandType Application -ErrorAction Stop | Out-Null
foreach ($arch in $selected) {
    $triple = $targets[$arch].Cpu + '-w64-mingw32'
    foreach ($tool in 'clang', 'clang++', 'windres') {
        $path = Join-Path $LlvmRoot "bin\$triple-$tool.exe"
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Missing $arch compiler tool: $path. Set -LlvmRoot or LLVM_MINGW_ROOT."
        }
    }
}

foreach ($directory in $cacheRoot, $bin) {
    if ((Test-Path -LiteralPath $directory) -and
        ((Get-Item -LiteralPath $directory -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a project directory, not a link: $directory"
    }
}

function Get-PeMachine([string]$Path) {
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($Path))
    try {
        if ($reader.ReadUInt16() -ne 0x5A4D) { throw "Not a PE executable: $Path" }
        $reader.BaseStream.Position = 0x3C
        $peOffset = $reader.ReadUInt32()
        $reader.BaseStream.Position = $peOffset
        if ($reader.ReadUInt32() -ne 0x4550) { throw "Not a PE executable: $Path" }
        return $reader.ReadUInt16()
    } finally {
        $reader.Dispose()
    }
}

function Invoke-CMake([string[]]$Arguments, [string]$Failure) {
    # Windows PowerShell reports redirected native stderr as PowerShell errors.
    $ErrorActionPreference = 'Continue'
    & $cmake @Arguments 2>&1 | ForEach-Object { $_.ToString() }
    if ($LASTEXITCODE) { throw "$Failure (exit $LASTEXITCODE)." }
}

$null = [IO.Directory]::CreateDirectory($cacheRoot)
foreach ($arch in $selected) {
    $lock = [IO.File]::Open((Join-Path $cacheRoot "$arch.lock"), 'OpenOrCreate', 'ReadWrite', 'None')
    try {
        $build = Join-Path $cacheRoot $arch
        $marker = Join-Path $build '.fateinjector-cache'
        if (Test-Path -LiteralPath $build) {
            if (((Get-Item -LiteralPath $build -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                -not (Test-Path -LiteralPath $marker -PathType Leaf)) {
                throw "Not a build directory owned by this script: $build"
            }
        } else {
            $null = [IO.Directory]::CreateDirectory($build)
            [IO.File]::WriteAllText($marker, 'FateInjector CMake build cache')
        }

        Write-Host "Building $arch ($($targets[$arch].Cpu), $Jobs jobs)..."
        $configure = @(
            '-S', $root, '-B', $build, '-G', 'Ninja',
            '-DCMAKE_BUILD_TYPE=Release',
            "-DLLVM_MINGW_ROOT=$LlvmRoot", "-DFATE_LLVM_ARCH=$($targets[$arch].Cpu)"
        )
        if (-not (Test-Path -LiteralPath (Join-Path $build 'CMakeCache.txt') -PathType Leaf)) {
            $configure += "-DCMAKE_TOOLCHAIN_FILE=$toolchain"
        }
        Invoke-CMake $configure "CMake configure failed for $arch"

        Invoke-CMake @('--build', $build, '--target', 'fateInjector', '--parallel', $Jobs) "Compilation failed for $arch"

        $exeName = "fateInjector_$arch.exe"
        $exe = Join-Path $build $exeName
        $actual = Get-PeMachine $exe
        if ($actual -ne $targets[$arch].Machine) {
            throw ('Unexpected PE machine for {0}: 0x{1:X4}' -f $arch, $actual)
        }
        $null = [IO.Directory]::CreateDirectory($bin)
        $output = Join-Path $bin $exeName
        Copy-Item -LiteralPath $exe -Destination $output -Force
        Write-Host "Built: $output"
    } finally {
        $lock.Dispose()
    }
}
