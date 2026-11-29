$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '../validation-storage.ps1')

$parent = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$name = 'horde-validation-storage-test-' + [guid]::NewGuid().ToString('N')
$root = Join-Path $parent $name
$cache = Join-Path $root 'cache'
$lease = Open-HordeValidationStorageLease $cache

function New-FixtureZip([string]$Path, [string]$Contents, [string]$Extra) {
    $archive = [IO.Compression.ZipFile]::Open($Path, 'Create')
    try {
        foreach ($pair in @(
            @('HordeLanternRT.exe', 'synthetic executable bytes'),
            @('Bellwether.playtest', 'synthetic marker'),
            @('assets/first.dat', $Contents)
        )) {
            $writer = [IO.StreamWriter]::new($archive.CreateEntry($pair[0]).Open())
            try { $writer.Write($pair[1]) } finally { $writer.Dispose() }
        }
        if ($Extra) { $null = $archive.CreateEntry($Extra) }
    } finally { $archive.Dispose() }
}

function Assert-Rejected([scriptblock]$Action, [string]$Pattern) {
    $exception = $null
    try { & $Action | Out-Null } catch { $exception = $_ }
    if (!$exception -or $exception.Exception.Message -notmatch $Pattern) {
        throw "Expected rejection matching $Pattern, received $exception"
    }
}

try {
    $first = Join-Path $root 'first.zip'
    $second = Join-Path $root 'second.zip'
    $invalid = Join-Path $root 'invalid.zip'
    New-FixtureZip $first '111' ''
    New-FixtureZip $second '222' ''
    New-FixtureZip $invalid '333' '../out.dat'

    $exeHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
        [Text.Encoding]::UTF8.GetBytes('synthetic executable bytes')))
    $firstHash = (Get-FileHash -LiteralPath $first).Hash
    $initial = Initialize-HordeValidationRuntime $cache $first $firstHash $exeHash
    $payload = Join-Path $initial.Path 'assets/first.dat'
    if ($initial.Reused -or [IO.File]::ReadAllText($payload) -ne '111') { throw 'First extraction failed' }

    $stamp = [datetime]::Parse('2020-01-01T12:00:00Z').ToUniversalTime()
    [IO.File]::SetLastWriteTimeUtc($payload, $stamp)
    $again = Initialize-HordeValidationRuntime $cache $first $firstHash $exeHash
    if (!$again.Reused -or [IO.File]::GetLastWriteTimeUtc($payload) -ne $stamp) { throw 'Exact archive was re-extracted' }
    Assert-Rejected { (Open-HordeValidationStorageLease $cache).Dispose() } 'Another validation run'

    Assert-Rejected { Initialize-HordeValidationRuntime $cache $second $firstHash $exeHash } 'ZIP differs'
    Assert-Rejected { Initialize-HordeValidationRuntime $cache $first $firstHash ('0' * 64) } 'executable differs'
    Assert-Rejected {
        Initialize-HordeValidationRuntime $cache $invalid (Get-FileHash -LiteralPath $invalid).Hash $exeHash
    } 'Invalid package entry'
    if ([IO.File]::ReadAllText($payload) -ne '111' -or (Test-Path -LiteralPath (Join-Path $root 'out.dat'))) {
        throw 'Rejected archive altered the existing runtime'
    }

    [IO.File]::WriteAllText($payload, 'bad')
    $repaired = Initialize-HordeValidationRuntime $cache $first $firstHash $exeHash
    if ($repaired.Reused -or [IO.File]::ReadAllText($payload) -ne '111') { throw 'Tampered cache was accepted' }

    $switched = Initialize-HordeValidationRuntime $cache $second (Get-FileHash -LiteralPath $second).Hash $exeHash
    $onlyPayload = @(Get-ChildItem -LiteralPath $cache -Directory)
    if ($switched.Reused -or $onlyPayload.Count -ne 1 -or [IO.File]::ReadAllText($payload) -ne '222') {
        throw 'New archive failed to replace the single slot'
    }

    $reports = Join-Path $switched.Path 'reports'
    [IO.Directory]::CreateDirectory($reports) | Out-Null
    [IO.File]::WriteAllText((Join-Path $reports 'capture.csv'), 'captured')
    [IO.File]::WriteAllText((Join-Path $switched.Path 'HordeLanternRT.settings.ini'), 'scale=1')
    $evidence = Join-Path $root 'evidence'
    Save-HordeValidationRuntimeOutputs $switched.Path $evidence
    if ((Test-Path -LiteralPath $reports) -or
        [IO.File]::ReadAllText((Join-Path $evidence 'reports/capture.csv')) -ne 'captured' -or
        [IO.File]::ReadAllText((Join-Path $evidence 'HordeLanternRT.settings.ini')) -ne 'scale=1') {
        throw 'Run-specific evidence did not leave the validation slot'
    }
    if (!(Initialize-HordeValidationRuntime $cache $second (Get-FileHash -LiteralPath $second).Hash $exeHash).Reused) {
        throw 'Saving run state left the cache dirty'
    }

    [IO.Directory]::CreateDirectory($reports) | Out-Null
    [IO.File]::WriteAllText((Join-Path $reports 'partial.csv'), 'interrupted')
    $abandoned = Join-Path $root 'interrupted-evidence'
    $afterInterruption = Initialize-HordeValidationRuntime $cache $second (Get-FileHash -LiteralPath $second).Hash `
        $exeHash -InterruptedEvidenceRoot $abandoned
    if (!$afterInterruption.Reused -or [IO.File]::ReadAllText((Join-Path $abandoned 'reports/partial.csv')) -ne 'interrupted') {
        throw 'Interrupted run evidence was lost or polluted the next run'
    }
    $unknown = Join-Path $root 'unknown-cache'
    $unknownDir = Join-Path $unknown 'payload/reports'
    [IO.Directory]::CreateDirectory($unknownDir) | Out-Null
    Assert-Rejected {
        Initialize-HordeValidationRuntime $unknown $first $firstHash $exeHash -InterruptedEvidenceRoot $abandoned
    } 'Unrecognised validation directory'
    if (!(Test-Path -LiteralPath $unknownDir -PathType Container)) { throw 'Unrecognised directory was changed' }
    Write-Host 'Validation storage reuse, recovery, isolation and rejection passed.'
} finally {
    $lease.Dispose()
    Remove-HordeValidationScratch $parent $name
}
