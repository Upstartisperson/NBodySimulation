param([switch]$BuildOnly, [string]$OutputDirectory = $PSScriptRoot)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$build = Join-Path ([IO.Path]::GetTempPath()) ('nbody-benchmark-' + $PID)
New-Item -ItemType Directory -Force $build | Out-Null
$installer = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $installer -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$tools = Get-ChildItem (Join-Path $vs 'VC\Tools\MSVC') -Directory |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10'
$sdkVersion = Get-ChildItem (Join-Path $sdk 'Lib') -Directory -Filter '10.*' |
    Where-Object { Test-Path (Join-Path $_.FullName 'ucrt\x64\ucrt.lib') } |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty Name
$toolPath = $tools.FullName
$previousInclude = $env:INCLUDE
$previousLib = $env:LIB
$env:INCLUDE = "$toolPath\include;$sdk\Include\$sdkVersion\ucrt;$sdk\Include\$sdkVersion\shared;$sdk\Include\$sdkVersion\um"
$env:LIB = "$toolPath\lib\x64;$sdk\Lib\$sdkVersion\ucrt\x64;$sdk\Lib\$sdkVersion\um\x64"
$exe = Join-Path $build 'gravity_benchmark.exe'

Push-Location $build
try {
    & "$toolPath\bin\Hostx64\x64\cl.exe" /nologo /O2 /MD /std:c++20 /EHsc /DNDEBUG `
        "/I$project" "/I$project\include" (Join-Path $PSScriptRoot 'gravity_benchmark.cpp') `
        "$project\ShaderMethods.cpp" "$project\utils.cpp" "$project\gl_core_4_3.c" `
        /link "/OUT:$exe" "$project\lib\glfw3.lib" opengl32.lib gdi32.lib user32.lib shell32.lib
    if ($LASTEXITCODE -ne 0) { throw 'Benchmark build failed.' }
} finally {
    Pop-Location
    $env:INCLUDE = $previousInclude
    $env:LIB = $previousLib
}

if ($BuildOnly) {
    $exe
    return
}

$output = (New-Item -ItemType Directory -Force $OutputDirectory).FullName
$sizes = @(10000, 31623, 100000, 316228, 1000000)
$exactFrames = @(100, 100, 10, 3, 1)
$exactWarmups = @(5, 5, 2, 1, 1)
$exactBatchGroups = @(4096, 4096, 32, 8, 4)
$caseFiles = @()
Push-Location $project
try {
    for ($i = 0; $i -lt $sizes.Count; ++$i) {
        $n = $sizes[$i]
        $caseFile = Join-Path $build "bh_$n.csv"
        & $exe bh $n 100 5 4096 $caseFile
        if ($LASTEXITCODE -ne 0) { throw "Barnes-Hut benchmark failed at N=$n." }
        $caseFiles += $caseFile
    }
    for ($i = 0; $i -lt $sizes.Count; ++$i) {
        $n = $sizes[$i]
        $caseFile = Join-Path $build "exact_$n.csv"
        & $exe exact $n $exactFrames[$i] $exactWarmups[$i] $exactBatchGroups[$i] $caseFile
        if ($LASTEXITCODE -ne 0) { throw "All-pairs benchmark failed at N=$n." }
        $caseFiles += $caseFile
    }
} finally {
    Pop-Location
}

$combined = Join-Path $output 'gravity_frames.csv'
$caseFiles | ForEach-Object { Import-Csv -LiteralPath $_ } |
    Export-Csv -LiteralPath $combined -NoTypeInformation -Encoding ascii
$combined
