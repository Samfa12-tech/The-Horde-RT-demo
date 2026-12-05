param(
    [string]$SessionRoot = (Join-Path $env:LOCALAPPDATA 'HordePlaytestLink'),
    [string]$SessionToken,
    [switch]$TextOnly
)
$ErrorActionPreference='Stop'
[Console]::InputEncoding = New-Object System.Text.UTF8Encoding($false)
$reply = [Console]::In.ReadToEnd()
$session = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $SessionRoot 'session.json') | ConvertFrom-Json
if (!$session.active -or ($SessionToken -and $session.first -ne $SessionToken)) {
    throw 'The playtest voice session has ended.'
}
# Publish the text first so the player can read it even if speech playback fails.
$stamp = ([DateTime]::UtcNow.Ticks - 621355968000000000L) * 100L
$id = [Guid]::NewGuid().ToString('N')
$temp = Join-Path $SessionRoot "$id.tmp"
$packet = @{session=$session.first;kind='reply';text=$reply} | ConvertTo-Json -Compress
[IO.File]::WriteAllText($temp, $packet, (New-Object System.Text.UTF8Encoding($false)))
[IO.File]::Move($temp, (Join-Path $SessionRoot "chat-$stamp-$id.json"))
Get-ChildItem -LiteralPath $SessionRoot -Filter 'chat-*.json' -File | Sort-Object Name -Descending |
    Select-Object -Skip 64 | ForEach-Object { [IO.File]::Delete($_.FullName) }
if ($TextOnly) { return }
Add-Type -AssemblyName System.Speech
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
try { $synth.Speak($reply) } finally { $synth.Dispose() }
