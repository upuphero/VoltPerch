param([string] $Compiler = 'ISCC.exe')
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
try {
    New-Item -Force -ItemType Directory dist | Out-Null
    $portable = 'dist/VoltPerch-v0.1.0-Windows-x64-Portable.zip'
    $setup = 'dist/VoltPerch-Setup-v0.1.0.exe'
    Compress-Archive -Path build/VoltPerch.exe,build/voltperch-cli.exe,LICENSE,NOTICE,THIRD_PARTY_NOTICES.md -DestinationPath $portable -Force
    & $Compiler installer/voltperch.iss
    if ($LASTEXITCODE) { throw 'Installer compilation failed' }
    Get-FileHash $portable,$setup -Algorithm SHA256 | ForEach-Object {
        "$($_.Hash.ToLowerInvariant())  $(Split-Path $_.Path -Leaf)"
    } | Set-Content -Encoding ascii dist/SHA256SUMS.txt
} finally { Pop-Location }
