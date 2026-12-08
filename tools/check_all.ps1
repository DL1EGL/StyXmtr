# Build and test StyXmtr on this Windows PC and on other computers over SSH,
# without GitHub. From the source tree:
#
#     powershell -ExecutionPolicy Bypass -File tools\check_all.ps1 [-Debug] [-NoLocal] [-Hosts pi,mac]
#
# The other computers are listed in tools\check_hosts.local (not in the
# repository), one per line:
#
#     <name> <user@host> [<ssh key>] [<folder there>]
#     mac  me@mac.local   ~/.ssh/id_ed25519
#     pi   me@pi.local    ~/.ssh/id_ed25519   styxmtr-check
#
# What is checked: the working tree as it is: tracked files with their
# changes, plus new files under the source folders (src, tests, tools,
# contract, design, third_party, packaging) that .gitignore does not exclude.
# Other new files stay out. On every remote computer the
# folder (default styxmtr-check in the home directory) is replaced, then
# tools/check.sh runs there. They run at the same time; this PC builds
# meanwhile. At the end one line per computer: OK or FAILED, and the log.
param(
    [switch]$Debug,
    [switch]$NoLocal,
    # Only these computers from check_hosts.local, e.g. -Hosts pi
    [string[]]$Hosts
)
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$logDir = Join-Path $root 'build\check-logs'
New-Item -ItemType Directory -Force $logDir | Out-Null

# The source as an archive, built in a temporary index so that the real one
# stays untouched.
$index = Join-Path $logDir 'index.tmp'
Copy-Item (git rev-parse --git-path index) $index
$env:GIT_INDEX_FILE = $index
try {
    git add -u 2>$null
    git add -- src tests tools contract design third_party packaging 2>$null
    $tree = "$(git write-tree)".Trim()
} finally {
    Remove-Item Env:GIT_INDEX_FILE
    Remove-Item $index
}
if (-not $tree) { throw 'git write-tree fehlgeschlagen' }
$archive = Join-Path $logDir 'source.tar'
git archive --format=tar -o $archive $tree
if ($LASTEXITCODE -ne 0) { throw 'git archive fehlgeschlagen' }
$commit = "$(git rev-parse --short HEAD)".Trim()
$dirty = if ($tree -ne "$(git rev-parse 'HEAD^{tree}')".Trim()) { ' mit Aenderungen' } else { '' }
Write-Host "Stand: $commit$dirty"

$hostsFile = Join-Path $PSScriptRoot 'check_hosts.local'
$targets = @()
if (Test-Path $hostsFile) {
    foreach ($line in Get-Content $hostsFile) {
        $line = $line.Trim()
        if (-not $line -or $line.StartsWith('#')) { continue }
        $parts = $line -split '\s+'
        if ($Hosts -and $Hosts -notcontains $parts[0]) { continue }
        $targets += [pscustomobject]@{
            Name   = $parts[0]
            Target = $parts[1]
            Key    = if ($parts.Count -gt 2 -and $parts[2] -ne '-') { $parts[2] } else { '' }
            Folder = if ($parts.Count -gt 3) { $parts[3] } else { 'styxmtr-check' }
        }
    }
} else {
    Write-Host "Keine anderen Rechner: $hostsFile fehlt."
}

$jobs = @()
foreach ($h in $targets) {
    $log = Join-Path $logDir "$($h.Name).log"
    $jobs += Start-Job -Name $h.Name -ArgumentList $h, $archive, $log, ($Debug.IsPresent) -ScriptBlock {
        param($h, $archive, $log, $debug)
        # cmd /c, so that the output reaches the log byte for byte.
        $opt = '-o BatchMode=yes -o ConnectTimeout=10'
        if ($h.Key) { $opt += " -i `"$($h.Key)`"" }
        $folder = $h.Folder
        $flag = if ($debug) { ' --debug' } else { '' }
        cmd /c "ssh $opt $($h.Target) `"rm -rf ~/$folder && mkdir -p ~/$folder`" > `"$log`" 2>&1"
        if ($LASTEXITCODE -ne 0) { return "$($h.Name): NICHT ERREICHBAR (siehe $log)" }
        cmd /c "scp $opt -q `"$archive`" $($h.Target):$folder/source.tar >> `"$log`" 2>&1"
        if ($LASTEXITCODE -ne 0) { return "$($h.Name): UEBERTRAGUNG FEHLGESCHLAGEN (siehe $log)" }
        cmd /c "ssh $opt $($h.Target) `"cd ~/$folder && tar -xf source.tar && rm source.tar && bash tools/check.sh$flag`" >> `"$log`" 2>&1"
        $last = (Get-Content $log | Where-Object { $_ -match '^CHECK ' } | Select-Object -Last 1)
        if ($LASTEXITCODE -eq 0) { return "$($h.Name): OK  $last" }
        return "$($h.Name): FEHLER  $last (siehe $log)"
    }
}

$results = @()
if (-not $NoLocal) {
    $log = Join-Path $logDir 'windows.log'
    Write-Host 'Windows: bauen und testen ...'
    $arg = if ($Debug) { 'debug' } else { '' }
    & cmd /c "tools\check_windows.cmd $arg > `"$log`" 2>&1"
    $last = (Get-Content $log | Where-Object { $_ -match '^CHECK ' } | Select-Object -Last 1)
    if ($LASTEXITCODE -eq 0) { $results += "windows: OK  $last" }
    else { $results += "windows: FEHLER  $last (siehe $log)" }
}

if ($jobs.Count -gt 0) {
    Write-Host "Warte auf: $($targets.Name -join ', ') ..."
    $results += $jobs | Wait-Job | Receive-Job
    $jobs | Remove-Job
}

Write-Host ''
Write-Host "Ergebnis fuer $commit${dirty}:"
$results | ForEach-Object { Write-Host "  $_" }
if ($results | Where-Object { $_ -notmatch ': OK ' }) { exit 1 }
exit 0
