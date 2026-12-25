param(
    [ValidateSet('run', 'build', 'smoke')]
    [string]$Mode = 'run',
    [string]$QtRoot = 'D:\Qt\6.8.3\mingw_64',
    [string]$ToolsRoot = 'D:\Qt\Tools'
)
$ErrorActionPreference = 'Stop'
$cmake = Join-Path $ToolsRoot 'CMake_64\bin\cmake.exe'
$env:PATH = "$QtRoot\bin;$ToolsRoot\mingw1310_64\bin;$ToolsRoot\Ninja;$env:PATH"
Push-Location $PSScriptRoot
try {
    & $cmake -S . -B build -G Ninja "-DCMAKE_PREFIX_PATH=$QtRoot" -DCMAKE_BUILD_TYPE=Debug
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
    & $cmake --build build --parallel 4
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
    if ($Mode -eq 'smoke') {
        & .\build\RenderDemo.exe --smoke-test
        if ($LASTEXITCODE -ne 0) { throw "Smoke test failed: $LASTEXITCODE" }
    } elseif ($Mode -eq 'run') {
        & .\build\RenderDemo.exe
        if ($LASTEXITCODE -ne 0) { throw "RenderDemo failed: $LASTEXITCODE" }
    }
} finally {
    Pop-Location
}
