# Disposable Windows test output lives beside the single cached runtime.
$script:HordeRuntimeOutputs = @('reports', 'state', 'HordeLanternRT.settings.ini')

function Assert-HordeValidationPlainPath([string]$Path) {
    $cursor = [IO.Path]::GetFullPath($Path)
    while ($cursor) {
        if ((Test-Path -LiteralPath $cursor) -and
            ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Validation storage crosses a reparse point: $cursor"
        }
        $cursor = [IO.Path]::GetDirectoryName($cursor)
    }
}

function Remove-HordeValidationScratch([string]$Parent, [string]$Name) {
    if ([IO.Path]::GetFileName($Name) -cne $Name -or $Name -in '', '.', '..') {
        throw 'Expected the name of one generated validation directory.'
    }
    $target = Join-Path ([IO.Path]::GetFullPath($Parent)) $Name
    Assert-HordeValidationPlainPath $target
    if (Test-Path -LiteralPath $target) {
        if (!(Test-Path -LiteralPath $target -PathType Container)) { throw "Expected a scratch directory: $target" }
        $linked = Get-ChildItem -LiteralPath $target -Recurse -Force -Attributes ReparsePoint | Select-Object -First 1
        if ($linked) { throw "Refusing to retire a validation directory with a link: $($linked.FullName)" }
        Remove-Item -LiteralPath $target -Recurse -Force
    }
}

function Open-HordeValidationStorageLease([string]$CacheRoot) {
    Assert-HordeValidationPlainPath $CacheRoot
    [IO.Directory]::CreateDirectory($CacheRoot) | Out-Null
    $lock = Join-Path $CacheRoot 'in-use.lock'
    Assert-HordeValidationPlainPath $lock
    try { return [IO.File]::Open($lock, 'OpenOrCreate', 'ReadWrite', 'None') }
    catch [IO.IOException] { throw "Another validation run owns this workspace: $CacheRoot" }
}

function Save-HordeValidationRuntimeOutputs([string]$Runtime, [string]$EvidenceRoot) {
    Assert-HordeValidationPlainPath $EvidenceRoot
    foreach ($name in $script:HordeRuntimeOutputs) {
        $source = Join-Path $Runtime $name
        if (!(Test-Path -LiteralPath $source)) { continue }
        Assert-HordeValidationPlainPath $source
        [IO.Directory]::CreateDirectory($EvidenceRoot) | Out-Null
        $target = Join-Path $EvidenceRoot $name
        if (Test-Path -LiteralPath $target) { throw "Runtime evidence already exists: $target" }
        if ([IO.Path]::GetPathRoot($source) -eq [IO.Path]::GetPathRoot($target)) {
            Move-Item -LiteralPath $source -Destination $target
        } elseif (Test-Path -LiteralPath $source -PathType Container) {
            if (Get-ChildItem -LiteralPath $source -Recurse -Force -Attributes ReparsePoint | Select-Object -First 1) {
                throw "Cannot copy linked runtime evidence: $source"
            }
            Copy-Item -LiteralPath $source -Destination $target -Recurse
            Remove-HordeValidationScratch $Runtime $name
        } else {
            Copy-Item -LiteralPath $source -Destination $target
            Remove-Item -LiteralPath $source
        }
    }
}

# Caller holds the lease during preparation, execution and evidence collection.
function Initialize-HordeValidationRuntime {
    param([string]$CacheRoot, [string]$Archive, [string]$ArchiveSha256, [string]$ExecutableSha256,
          [string]$InterruptedEvidenceRoot)
    $runtime = Join-Path $CacheRoot 'payload'
    $keyFile = Join-Path $CacheRoot 'archive-sha256.txt'
    Assert-HordeValidationPlainPath $runtime
    Assert-HordeValidationPlainPath $keyFile
    $cacheKey = if (Test-Path -LiteralPath $keyFile -PathType Leaf) { [IO.File]::ReadAllText($keyFile) }
    if ((Test-Path -LiteralPath $runtime) -and
        ([string]::IsNullOrEmpty($cacheKey) -or $cacheKey -notmatch '^(pending:)?[0-9a-f]{64}$')) {
        throw "Unrecognised validation directory: $runtime"
    }
    $handle = [IO.File]::Open($Archive, 'Open', 'Read', 'Read')
    try {
        $observed = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($handle))
        if ($observed -ne $ArchiveSha256) { throw 'Private Windows ZIP differs from its package receipt.' }
        $handle.Position = 0
        $zip = [IO.Compression.ZipArchive]::new($handle, 'Read', $true)
        try {
            $entries = [Collections.Generic.Dictionary[string,IO.Compression.ZipArchiveEntry]]::new([StringComparer]::OrdinalIgnoreCase)
            foreach ($entry in $zip.Entries) {
                $name = $entry.FullName.TrimEnd('/')
                if ($name -notmatch '^[^/\\:]+(/[^/\\:]+)*$' -or
                    ($name -split '/' | Where-Object { $_ -match '[. ]$|[<>|?*"\x00-\x1f]' -or
                        $_ -match '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\.|$)' })) {
                    throw "Invalid package entry: $($entry.FullName)"
                }
                if (($name -split '/')[0] -in $script:HordeRuntimeOutputs) {
                    throw "Package includes writable run state: $name"
                }
                if (!$entry.FullName.EndsWith('/')) { $entries.Add($name, $entry) }
            }
            if (!$entries.ContainsKey('Bellwether.playtest') -or !$entries.ContainsKey('HordeLanternRT.exe')) {
                throw 'The private Windows ZIP is missing its debug playtest marker or executable.'
            }
            $exeStream = $entries['HordeLanternRT.exe'].Open()
            try {
                if ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($exeStream)) -ne $ExecutableSha256) {
                    throw 'The private Windows executable differs from its package receipt.'
                }
            } finally { $exeStream.Dispose() }

            if ($InterruptedEvidenceRoot) {
                Save-HordeValidationRuntimeOutputs $runtime $InterruptedEvidenceRoot
            }
            $reused = (Test-Path -LiteralPath $runtime -PathType Container) -and $cacheKey -eq $ArchiveSha256
            if ($reused) {
                $items = @(Get-ChildItem -LiteralPath $runtime -Recurse -Force)
                if ($items | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
                    throw "Unexpected link beneath the validation runtime: $runtime"
                }
                $files = @($items | Where-Object { !$_.PSIsContainer })
                $reused = $files.Count -eq $entries.Count
                foreach ($file in $files) {
                    if (!$reused) { break }
                    $relative = [IO.Path]::GetRelativePath($runtime, $file.FullName).Replace('\','/')
                    if (!$entries.ContainsKey($relative) -or $file.Length -ne $entries[$relative].Length) {
                        $reused = $false
                        break
                    }
                    $stream = $entries[$relative].Open()
                    try {
                        $expected = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))
                        $reused = (Get-FileHash -LiteralPath $file.FullName).Hash -eq $expected
                    } finally { $stream.Dispose() }
                }
            }

            if (!$reused) {
                Remove-HordeValidationScratch $CacheRoot 'payload'
                try {
                    [IO.File]::WriteAllText($keyFile, "pending:$ArchiveSha256")
                    [IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip, $runtime)
                    [IO.File]::WriteAllText($keyFile, $ArchiveSha256)
                } catch {
                    Remove-HordeValidationScratch $CacheRoot 'payload'
                    throw
                }
            }
            return [pscustomobject]@{ Path = $runtime; Reused = $reused }
        } finally { $zip.Dispose() }
    } finally { $handle.Dispose() }
}
