$ErrorActionPreference = 'Stop'
$patterns = @(
    'winhttp|wininet|urlmon|ws2_32|winsock|URLDownloadToFile|Internet(Open|Connect)|HttpSendRequest|getaddrinfo|AF_INET6?',
    'api\.github|github\.com/s0ng1v|atomgit|feishu|webhook|telemetry\.[a-z]|analytics\.[a-z]|crashreport|https?://(?!schemas\.microsoft\.com/windows/2004/02/mit/task)',
    'CheckForUpdates|AutoCheckUpdates|TIMER_AUTO_UPDATE|BgUpdateWorker|UpdateInfo|downloadinstaller|ShellExecute|CreateProcess|WinExec|SetProcessWorkingSetSize|EmptyWorkingSet'
)
$deny = $patterns -join '|'
$files = Get-ChildItem app,core,engine,include,ui,cli -Recurse -File -Include *.c,*.cpp,*.h,*.inc,*.rc
foreach ($f in $files) {
    $src = Get-Content $f.FullName -Raw
    $code = $src -replace '(?s)/\*.*?\*/','' -replace '(?m)^\s*//.*$',''
    if ($code -match $deny) { throw "Review runtime source $f ($($Matches[0]))" }
    foreach ($match in [regex]::Matches($code,'(?:LoadLibrary(?:Ex)?[AW]?|GetProcAddress)\s*\([^;]*?\)')) {
        Write-Verbose "$($f.Name) $($match.Value)"
    }
}
foreach ($bin in 'build/VoltPerch.exe','build/voltperch-cli.exe') {
    $imports = & llvm-objdump -p $bin
    if ($LASTEXITCODE -or !($imports -match 'DLL Name:')) { throw "No PE imports for $bin" }
    $bytes = [IO.File]::ReadAllBytes((Resolve-Path $bin))
    foreach ($text in @(($imports -join [Environment]::NewLine),
                         [Text.Encoding]::ASCII.GetString($bytes),
                         [Text.Encoding]::Unicode.GetString($bytes),
                         [Text.Encoding]::Unicode.GetString($bytes,1,$bytes.Length-1))) {
        if ($text -match $deny) { throw "Review $bin ($($Matches[0]))" }
    }
}
Write-Host 'Offline source and PE checks passed.'
