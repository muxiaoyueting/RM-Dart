param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$sourceRoot = Join-Path $projectRoot 'STM32F405'
$outputRoot = Join-Path $projectRoot "build/$Configuration"
$msbuild = 'D:/Program Files/Microsoft Visual Studio/18/Community/MSBuild/Current/Bin/MSBuild.exe'
$toolchainBin = 'C:/SysGCC/arm-eabi/bin'

if (-not (Test-Path -LiteralPath $msbuild)) { throw "MSBuild not found: $msbuild" }
Push-Location $projectRoot
try {
    & $msbuild 'FreeRTOS.sln' /t:Build "/p:Configuration=$Configuration" /p:Platform=VisualGDB /m /nologo /v:minimal
    if ($LASTEXITCODE -ne 0) { throw "VisualGDB build failed: $LASTEXITCODE" }

    # VisualGDB's actual linked executable has no filename extension.
    $linkedElf = Join-Path $projectRoot "VisualGDB/$Configuration/STM32F405"
    if (-not (Test-Path -LiteralPath $linkedElf)) { throw "Linked ELF missing: $linkedElf" }
    New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
    Copy-Item -LiteralPath $linkedElf -Destination (Join-Path $outputRoot 'STM32F405.elf')
    Copy-Item -LiteralPath (Join-Path $projectRoot "VisualGDB/$Configuration/STM32F405.bin") -Destination $outputRoot

    # Use the actual compiler response files for IntelliSense, rather than
    # maintaining a second list of source files, include paths and macros.
    $compileEntries = foreach ($responseFile in Get-ChildItem -LiteralPath (Join-Path $sourceRoot "VisualGDB/$Configuration") -Recurse -Filter '*.gcc.rsp') {
        $responseText = Get-Content -LiteralPath $responseFile.FullName -Raw
        $compilerArguments = @([regex]::Matches($responseText, '"[^"\r\n]*"|[^\s"]+') | ForEach-Object { $_.Value.Trim('"') })
        $compileIndex = [array]::IndexOf($compilerArguments, '-c')
        if ($compileIndex -lt 0 -or $compileIndex + 1 -ge $compilerArguments.Count) { continue }
        $sourceFile = $compilerArguments[$compileIndex + 1]
        if (-not [IO.Path]::IsPathRooted($sourceFile)) { $sourceFile = Join-Path $sourceRoot $sourceFile }
        $sourceFile = [IO.Path]::GetFullPath($sourceFile)
        if (-not (Test-Path -LiteralPath $sourceFile)) { throw "Response file references missing source: $sourceFile" }
        $compilerName = if ([IO.Path]::GetExtension($sourceFile) -eq '.c') { 'arm-none-eabi-gcc.exe' } else { 'arm-none-eabi-g++.exe' }
        [ordered]@{
            directory = $sourceRoot.Replace('\', '/')
            file = $sourceFile.Replace('\', '/')
            arguments = @((Join-Path $toolchainBin $compilerName).Replace('\', '/')) + $compilerArguments
        }
    }
    $compileEntries | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $outputRoot 'compile_commands.json') -Encoding UTF8
    Write-Host "ELF: $outputRoot/STM32F405.elf"
    Write-Host "Compilation database: $($compileEntries.Count) source files"
}
finally {
    Pop-Location
}
