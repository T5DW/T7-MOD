param([string]$Formatter = '')

$projectRoot = $PSScriptRoot

if (-not $Formatter) {
    $command = Get-Command clang-format.exe -ErrorAction SilentlyContinue
    if ($command) {
        $Formatter = $command.Source
    } else {
        $Formatter = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe'
    }
}

if (-not (Test-Path -LiteralPath $Formatter)) {
    throw 'clang-format was not found. Run this script with -Formatter pointing to clang-format.exe.'
}

$sourceFiles = Get-ChildItem -LiteralPath $projectRoot -Recurse -File |
    Where-Object {
        $_.Extension -in '.cpp', '.hpp', '.h', '.inc' -and
        $_.FullName.Substring($projectRoot.Length) -notmatch '[\\/](vendor|build|build-ninja|bin|\.git)[\\/]'
    }

foreach ($file in $sourceFiles) {
    & $Formatter -i --style=file $file.FullName
    if ($LASTEXITCODE -ne 0) {
        throw "Formatting failed: $($file.FullName)"
    }
}

Write-Host "Formatted $($sourceFiles.Count) project source files."
