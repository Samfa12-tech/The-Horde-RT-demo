[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Version,
    [Parameter(Mandatory=$true)][int]$VersionCode,
    [Parameter(Mandatory=$true)][string]$WindowsZipPath,
    [Parameter(Mandatory=$true)][string]$AndroidPreviewApkPath,
    [Parameter(Mandatory=$true)][string]$AndroidApkPath,
    [switch]$IncludeVoices,
    [string]$Aapt2Path,
    [string]$ZipalignPath
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$windowsZip = [IO.Path]::GetFullPath($WindowsZipPath)
$debugCandidate = [IO.Path]::GetFullPath($AndroidPreviewApkPath)
$androidCandidate = [IO.Path]::GetFullPath($AndroidApkPath)
foreach ($path in @($windowsZip,$debugCandidate,$androidCandidate)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Package artifact does not exist: $path" }
}
$includeFoundation = $Version -in @('1.7.0','1.8.0')
$bellwetherRelease = $Version -eq '1.8.0'
if ($IncludeVoices -and -not $bellwetherRelease) { throw 'Pinned Bellwether voices are only valid for a 1.8.0 package.' }
. (Join-Path $PSScriptRoot 'music-asset-policy.ps1')
. (Join-Path $PSScriptRoot 'third-party-notice-policy.ps1')
. (Join-Path $PSScriptRoot 'horde-1.6.2-asset-policy.ps1')
. (Join-Path $PSScriptRoot 'horde-1.7-release-asset-policy.ps1')
if ($bellwetherRelease) { . (Join-Path $PSScriptRoot 'horde-1.8-release-asset-policy.ps1') }

function Find-LatestVersionedTool {
    param([Parameter(Mandatory=$true)][string]$Root,[Parameter(Mandatory=$true)][string]$RelativeToolPath)
    $matches = foreach ($directory in Get-ChildItem -LiteralPath $Root -Directory -ErrorAction SilentlyContinue) {
        $version = $null
        if ([Version]::TryParse($directory.Name,[ref]$version)) {
            $candidate = Join-Path $directory.FullName $RelativeToolPath
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { [PSCustomObject]@{ Version=$version; Path=$candidate } }
        }
    }
    $selected = $matches | Sort-Object Version -Descending | Select-Object -First 1
    if (-not $selected) { throw "Could not find $RelativeToolPath beneath $Root" }
    return $selected.Path
}

$androidSdkRoot = if (-not [string]::IsNullOrWhiteSpace($env:ANDROID_HOME)) {
    [IO.Path]::GetFullPath($env:ANDROID_HOME)
} elseif (-not [string]::IsNullOrWhiteSpace($env:ANDROID_SDK_ROOT)) {
    [IO.Path]::GetFullPath($env:ANDROID_SDK_ROOT)
} else { throw 'ANDROID_HOME or ANDROID_SDK_ROOT is required to inspect the Android candidates.' }
$androidBuildTools = Join-Path $androidSdkRoot 'build-tools'
$aapt2 = if ($Aapt2Path) {
    (Get-Item -LiteralPath $Aapt2Path -ErrorAction Stop).FullName
} else {
    Find-LatestVersionedTool -Root $androidBuildTools -RelativeToolPath 'aapt2.exe'
}
$zipalign = if ($ZipalignPath) {
    (Get-Item -LiteralPath $ZipalignPath -ErrorAction Stop).FullName
} else {
    Find-LatestVersionedTool -Root $androidBuildTools -RelativeToolPath 'zipalign.exe'
}
$compassVerifier = Join-Path $PSScriptRoot 'verify-kit-compass-package.py'
$windowsSdkBin = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits\10\bin'
$mt = Find-LatestVersionedTool -Root $windowsSdkBin -RelativeToolPath 'x64\mt.exe'
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.IO.Compression
$tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$scratch = Join-Path $tempRoot ('HordeAlphaPackageCheck-'+[Guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $scratch

try {
    # Resolve AAPT2 above before checking either exact APK compass payload.
    $null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $windowsZip
    Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $windowsZip -Platform Windows
    Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $windowsZip -Platform Windows
    if ($includeFoundation) { Assert-Horde17ReleasePackage -ArchivePath $windowsZip -Platform Windows }
    if ($bellwetherRelease) { Assert-Horde18ReleasePackage -ArchivePath $windowsZip -Platform Windows -IncludeVoices:$IncludeVoices }

    $null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $debugCandidate
    & python $compassVerifier --apk $debugCandidate --aapt2 $aapt2
    if ($LASTEXITCODE -ne 0) { throw 'Debug Android compass payload verification failed.' }
    Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $debugCandidate -Platform Android
    Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $debugCandidate -Platform Android

    $null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $androidCandidate
    & python $compassVerifier --apk $androidCandidate --aapt2 $aapt2
    if ($LASTEXITCODE -ne 0) { throw 'Release Android compass payload verification failed.' }
    Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $androidCandidate -Platform Android
    Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $androidCandidate -Platform Android
    if ($includeFoundation) { Assert-Horde17ReleasePackage -ArchivePath $androidCandidate -Platform Android }
    if ($bellwetherRelease) {
        Assert-Horde18ReleasePackage -ArchivePath $androidCandidate -Platform Android -IncludeVoices:$IncludeVoices
        Assert-Horde18AndroidPreviewParity -ReleaseApk $androidCandidate -PreviewApk $debugCandidate
    }

    $windowsArchive = [IO.Compression.ZipFile]::OpenRead($windowsZip)
    try {
        $exeEntries = @($windowsArchive.Entries | Where-Object { $_.FullName -ceq 'HordeLanternRT.exe' })
        if ($exeEntries.Count -ne 1) { throw 'Windows package must contain exactly one root HordeLanternRT.exe.' }
        $windowsExe = Join-Path $scratch 'HordeLanternRT.exe'
        $exeSource = $exeEntries[0].Open()
        $exeDestination = [IO.File]::Open($windowsExe,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
        try { $exeSource.CopyTo($exeDestination) }
        finally { $exeDestination.Dispose(); $exeSource.Dispose() }
    } finally { $windowsArchive.Dispose() }

    & python $compassVerifier --exe $windowsExe
    if ($LASTEXITCODE -ne 0) { throw 'Packaged Windows compass resource verification failed.' }
    $manifestAudit = Join-Path $scratch 'HordeLanternRT.embedded.manifest'
    & $mt -nologo "-inputresource:$windowsExe;#1" "-out:$manifestAudit"
    if ($LASTEXITCODE -ne 0) { throw 'Failed to extract the packaged Windows application manifest.' }
    $manifestText = Get-Content -LiteralPath $manifestAudit -Raw
    if ($manifestText -notmatch 'PerMonitorV2') { throw 'Windows executable does not declare Per-Monitor V2 DPI awareness.' }
    $windowsBinaryText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($windowsExe))
    if ($windowsBinaryText.Contains(' [isolated acceptance]')) { throw 'Development-only isolated Windows acceptance builds cannot enter release packaging.' }
    foreach ($creditMarker in @(
        'credits and licences','cgltf by Johannes Kuhlmann','THIRD_PARTY_NOTICES/cgltf-LICENSE.txt','Hotstrike Studio','FilmCow','Meshy','DRAGON-STUDIO','Pixabay',
        'Production Gothic arming sword created with Meshy; runtime processing by Samfa12/Codex',
        'Production medieval hand torch created with Meshy; runtime processing by Samfa12/Codex',
        'Historical-Gothic traveller/fighter and viewmodel gauntlets created with Meshy; runtime processing and animation integration by Samfa12/Codex',
        'Production Gothic reward chest created with Meshy; runtime processing by Samfa12/Codex',
        'Production Gothic reward lantern created with Meshy; runtime processing by Samfa12/Codex'
    )) {
        if ($windowsBinaryText -notmatch [regex]::Escape($creditMarker)) { throw "Windows executable is missing in-app credit marker: $creditMarker" }
    }
    $windowsVersion = (Get-Item -LiteralPath $windowsExe).VersionInfo
    if ($windowsVersion.FileVersion -ne $Version -or $windowsVersion.ProductVersion -ne $Version) {
        throw "Windows executable version mismatch: file=$($windowsVersion.FileVersion), product=$($windowsVersion.ProductVersion), expected=$Version"
    }

    $androidResources = (& $aapt2 dump resources $androidCandidate 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0) { throw "Failed to inspect Android resources in $androidCandidate" }
    foreach ($creditMarker in @(
        'string/credits_body','cgltf by Johannes Kuhlmann','THIRD_PARTY_NOTICES/cgltf-LICENSE.txt','Hotstrike Studio','FilmCow','Meshy','DRAGON-STUDIO','Pixabay',
        'Production Gothic arming sword created with Meshy; runtime processing by Samfa12/Codex',
        'Production medieval hand torch created with Meshy; runtime processing by Samfa12/Codex',
        'Historical-Gothic traveller/fighter and viewmodel gauntlets created with Meshy; runtime processing and animation integration by Samfa12/Codex',
        'Production Gothic reward chest created with Meshy; runtime processing by Samfa12/Codex',
        'Production Gothic reward lantern created with Meshy; runtime processing by Samfa12/Codex'
    )) {
        if ($androidResources -notmatch [regex]::Escape($creditMarker)) { throw "Android candidate is missing in-app credit marker: $creditMarker" }
    }

    $heldContract = Join-Path $PSScriptRoot 'test-held-item-package-contract.ps1'
    & $heldContract -AndroidApkPath $androidCandidate -WindowsZipPath $windowsZip -RequireHorde162World
    if ($LASTEXITCODE -ne 0) { throw 'Held-item package attribution contract failed.' }

    $androidManifest = (& $aapt2 dump xmltree --file AndroidManifest.xml $androidCandidate 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0) { throw "Failed to inspect Android manifest in $androidCandidate" }
    $escapedVersion = [regex]::Escape($Version)
    if ($androidManifest -notmatch ("versionName[^\r\n]*=" + [char]34 + $escapedVersion + [char]34)) { throw "Android candidate does not contain versionName $Version." }
    if ($androidManifest -notmatch "versionCode[^\r\n]*=$VersionCode(?:\s|$)") { throw "Android candidate does not contain versionCode $VersionCode." }
    if ($androidManifest -notmatch 'screenOrientation[^\r\n]*=13(?:\s|$)') { throw "Android candidate must support portrait/landscape with fullUser=13." }
    if ($androidManifest -notmatch 'configChanges[^\r\n]*=(?:0x0*4f0|1264)(?:\s|$)') { throw 'Android candidate must retain Activity across orientation, screen and controller changes.' }

    & $zipalign -c -P 16 -v 4 $androidCandidate | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Android candidate failed 16 KiB APK alignment verification.' }
$apkArchive = [IO.Compression.ZipFile]::OpenRead($androidCandidate)
try {
    $apkEntryNames = @($apkArchive.Entries | ForEach-Object FullName)
    foreach ($requiredAudio in @(
        'assets/audio/pixabay/waterfall_core_loop.wav',
        'assets/audio/pixabay/waterfall-core.manifest.json',
        'assets/audio/pixabay/water_wet_step_1_core.wav',
        'assets/audio/pixabay/water_wet_step_2_core.wav',
        'assets/audio/pixabay/water_wet_step_3_core.wav',
        'assets/audio/pixabay/water_wet_step_4_core.wav',
        'assets/audio/pixabay/water-contact.manifest.json',
        'assets/audio/pixabay/keeper_death_core.wav',
        'assets/audio/kit/runtime/prologue.kit_grate.wav',
        'assets/audio/kit/runtime/rescue.found.wav',
        'assets/audio/kit/runtime/rescue.rope.wav',
        'assets/audio/kit/runtime/reunion.question.wav',
        'assets/audio/kit/runtime/reunion.hint.wav',
        'assets/audio/kit/runtime/reunion.proof.wav',
        'assets/audio/kit/runtime/reunion.first_piece.wav',
        'assets/audio/kit/runtime/reunion.depart.wav',
        'assets/audio/kit/runtime/forest.night.wav',
        'assets/audio/kit/runtime/forest.waystone.wav',
        'assets/audio/kit/runtime/forest.clue.wav',
        'assets/audio/kit/runtime/forest.wait.wav',
        'assets/audio/kit/runtime/forest.village.wav',
        'assets/audio/kit/runtime/flask.empty.wav',
        'assets/audio/kit/runtime/flask.topup.wav',
        'assets/audio/kit/runtime/flask-guidance.manifest.json',
        'assets/audio/kit/runtime/asset.manifest.json',
        'assets/audio/pixabay/keeper-death.manifest.json',
        'assets/audio/pixabay/chest_unlock.wav',
        'assets/audio/pixabay/chest_open.wav',
        'assets/audio/pixabay/torch_extinguish.wav')) {
        if ($apkEntryNames -notcontains $requiredAudio) {
            throw "Android candidate is missing licensed runtime audio: $requiredAudio"
        }
    }
    foreach ($requiredHeldItem in @(
        'assets/models/weapons/runtime/asset.manifest.json',
        'assets/models/weapons/runtime/gothic-arming-sword-rh-lod0.runtime.glb',
        'assets/models/props/runtime/asset.manifest.json',
        'assets/models/props/runtime/gothic-hand-torch-lod0.runtime.glb',
        'assets/models/props/runtime/player-rag-torch/asset.manifest.json',
        'assets/models/props/runtime/player-rag-torch/rag-torch-player-lod0.runtime.glb',
        'assets/models/props/runtime/player-sword-scabbard/asset.manifest.json',
        'assets/models/props/runtime/player-sword-scabbard/processing-receipt.json',
        'assets/models/props/runtime/player-sword-scabbard/player-sword-scabbard-lod0.runtime.glb',
        'assets/audio/menu/menu_room.wav',
        'assets/audio/menu/menu_chain.wav',
        'assets/audio/menu/asset.manifest.json',
        'assets/audio/filmcow/equipment/asset.manifest.json',
        'assets/audio/filmcow/equipment/sword_draw.wav',
        'assets/audio/filmcow/equipment/sword_sheath.wav',
        'assets/models/world/runtime/collapsed-entry/asset.manifest.json',
        'assets/models/world/runtime/chapter-entry-return-v1/asset.manifest.json',
        'assets/models/world/runtime/chapter-terrain-v1/asset.manifest.json',
        'assets/models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb',
        'assets/models/world/runtime/collapsed-entry/collapsed-entry-lod0.runtime.glb',
        'assets/models/world/runtime/chapter-entry-return-v1/collapsed-entry-lod0.runtime.glb',
        'assets/models/world/runtime/forest-tree-pair-v1/asset.manifest.json',
        'assets/models/world/runtime/forest-road-clue-v1/asset.manifest.json',
        'assets/models/world/runtime/forest-road-clue-v1/horde-road-kerb.glb',
        'assets/models/world/runtime/forest-road-clue-v1/horde-road-waystone.glb',
        'assets/models/world/runtime/forest-deadwood-v1/asset.manifest.json',
        'assets/models/world/runtime/forest-deadwood-v1/horde-dead-snag-lod2.glb',
        'assets/models/world/runtime/forest-deadwood-v1/horde-fallen-log.glb',
        'assets/models/world/runtime/forest-deadwood-v1/horde-gnarled-stump.glb',
        'assets/models/world/runtime/forest-deadwood-v1/horde-root-tangle.glb',
        'assets/models/world/runtime/forest-surroundings-v1/alder-far.glb',
        'assets/models/world/runtime/forest-surroundings-v1/alder-middle.glb',
        'assets/models/world/runtime/forest-surroundings-v1/asset.manifest.json',
        'assets/models/world/runtime/forest-surroundings-v1/boundary-panel.glb',
        'assets/models/world/runtime/forest-surroundings-v1/pine-far.glb',
        'assets/models/world/runtime/forest-surroundings-v1/pine-middle.glb',
        'assets/models/world/runtime/forest-surroundings-v1/runtime-roster.json',
        'assets/models/world/runtime/forest-surroundings-v1/woodland-low-fern.glb',
        'assets/models/world/runtime/forest-understory-v1/asset.manifest.json',
        'assets/models/world/runtime/forest-understory-v1/horde-fern-open-clump.glb',
        'assets/models/world/runtime/forest-understory-v1/horde-fern-small-clump.glb',
        'assets/models/world/runtime/forest-tree-pair-v1/runtime-roster.json',
        'assets/models/world/runtime/forest-tree-pair-v1/horde-irregular-pine-v1-lod1.glb',
        'assets/models/world/runtime/forest-tree-pair-v1/horde-upright-alder-v1-lod1.glb',
        'assets/models/props/runtime/dielectric-fixture/asset.manifest.json',
        'assets/models/props/runtime/dielectric-fixture/closed-glass-lod0.runtime.glb',
        'assets/models/props/runtime/gothic-chest-base/asset.manifest.json',
        'assets/models/props/runtime/gothic-chest-base/gothic-chest-base-lod0.runtime.glb',
        'assets/models/props/runtime/gothic-chest-lid/asset.manifest.json',
        'assets/models/props/runtime/gothic-chest-lid/gothic-chest-lid-lod0.runtime.glb',
        'assets/models/props/runtime/reward-lantern-ring/asset.manifest.json',
        'assets/models/props/runtime/reward-lantern-ring/reward-lantern-ring-lod0.runtime.glb',
        'assets/models/props/runtime/reward-lantern-body/asset.manifest.json',
        'assets/models/props/runtime/reward-lantern-body/reward-lantern-body-lod0.runtime.glb',
        'assets/models/props/runtime/attack-warning-ring-v1/asset.manifest.json',
        'assets/models/props/runtime/attack-warning-ring-v1/attack-warning-ring-v1.runtime.glb',
        'assets/models/props/runtime/healing-flask-v1/asset.manifest.json',
        'assets/models/props/runtime/healing-flask-v1/healing-flask-v1.runtime.glb',
        'assets/models/player/runtime/asset.manifest.json',
        'assets/models/player/runtime/clip-manifest.json',
        'assets/models/player/runtime/gothic-traveller-lod0.runtime.glb',
        'assets/models/player/viewmodel/runtime/asset.manifest.json',
        'assets/models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb',
        'assets/textures/props/runtime/asset.manifest.json',
        'assets/textures/props/runtime/base-color.android.ktx2',
        'assets/textures/props/runtime/chapter-terrain/base-color.android.ktx2',
        'assets/textures/props/runtime/chapter-terrain/normal.android.ktx2',
        'assets/textures/props/runtime/chapter-terrain/orm.android.ktx2',
        'assets/models/characters/runtime/kit-warden-v1/asset.manifest.json',
        'assets/models/characters/runtime/kit-warden-v1/kit-warden-turn.runtime.glb',
        'assets/textures/characters/runtime/kit-warden-v1/base-color.android.ktx2',
        'assets/textures/characters/runtime/kit-warden-v1/normal.android.ktx2',
        'assets/textures/characters/runtime/kit-warden-v1/orm.android.ktx2',
        'assets/textures/characters/runtime/kit-warden-v1/emissive.android.ktx2',
        'assets/textures/props/runtime/normal.android.ktx2',
        'assets/textures/props/runtime/orm.android.ktx2',
        'assets/textures/props/runtime/emissive.android.ktx2')) {
        if ($apkEntryNames -notcontains $requiredHeldItem) {
            throw "Android candidate is missing production held-item runtime entry: $requiredHeldItem"
        }
    }
    if (@($apkEntryNames | Where-Object {
        $_ -match 'assets/.+/(source|high)/' -or
        $_ -match 'assets/models/props/meshy/production-' -or
        $_ -match '\.processing\.json$' -or
        $_ -match 'assets/textures/props/runtime/.+\.windows\.ktx2$'
    }).Count -ne 0) {
        throw "Android candidate contains source/high or Windows-only held-item content."
    }
    $nativeEntries = @($apkArchive.Entries | Where-Object { $_.FullName -match '^lib/.+\.so$' } | ForEach-Object FullName)
    if ($nativeEntries.Count -lt 1) {
        throw "Android candidate does not contain a native runtime library."
    }
    if ($nativeEntries -match 'libc\+\+_shared\.so$') {
        throw "Android candidate still packages the r26 shared C++ runtime, which is not 16 KiB-page compatible."
    }
} finally {
    $apkArchive.Dispose()
}

$ndkRoot = Join-Path $androidSdkRoot "ndk"
$readelf = Find-LatestVersionedTool -Root $ndkRoot -RelativeToolPath "toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-readelf.exe"
$nativeArchive = [IO.Compression.ZipFile]::OpenRead($androidCandidate)
try {
    $nativeEntries = @($nativeArchive.Entries | Where-Object { $_.FullName -match '^lib/.+\.so$' })
    if ($nativeEntries.Count -lt 1) { throw "Android candidate does not contain a native runtime library." }
    if (@($nativeEntries | Where-Object { $_.FullName -match 'libc\+\+_shared\.so$' }).Count -gt 0) {
        throw "Android candidate still packages the r26 shared C++ runtime, which is not 16 KiB-page compatible."
    }
    $nativeIndex = 0
    foreach ($nativeEntry in $nativeEntries) {
        $nativePath = Join-Path $scratch ("android-native-{0}.so" -f $nativeIndex++)
        $nativeSource = $nativeEntry.Open()
        $nativeDestination = [IO.File]::Open($nativePath,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
        try { $nativeSource.CopyTo($nativeDestination) }
        finally { $nativeDestination.Dispose(); $nativeSource.Dispose() }
        $programHeaders = @(& $readelf -l $nativePath 2>&1 | Select-String '^\s*LOAD\s')
        if ($LASTEXITCODE -ne 0 -or $programHeaders.Count -lt 1) {
            throw "Failed to inspect APK ELF program headers: $($nativeEntry.FullName)"
        }
        foreach ($header in $programHeaders) {
            if ($header.Line -notmatch '\s0x4000\s*$') {
                throw "Android release library has a LOAD segment below 16 KiB alignment: $($nativeEntry.FullName)"
            }
        }
    }
} finally { $nativeArchive.Dispose() }
$archive = [IO.Compression.ZipFile]::OpenRead($windowsZip)
try {
    $entryNames = @($archive.Entries | ForEach-Object FullName)
    foreach ($required in @(
        "HordeLanternRT.exe",
        "README.txt",
        "ASSET_LICENSES.md",
        "LICENSE",
        "LICENSE_SCOPE.md",
        "assets/models/enemies/meshy/skeleton_biped_merged_animations_v01.glb",
        "assets/models/enemies/meshy/lich_placeholder_merged_animations_v01.glb",
        "assets/textures/meshy/lich_placeholder_v01/base-color-2048-rgba8.ktx2",
        "assets/textures/meshy/lich_placeholder_v01/emissive-2048-rgba8.ktx2",
        "assets/textures/polyhaven/mobile_1k/diff-array-512.rgba",
        "assets/models/weapons/runtime/asset.manifest.json",
        "assets/models/weapons/runtime/gothic-arming-sword-rh-lod0.runtime.glb",
        "assets/models/props/runtime/asset.manifest.json",
        "assets/models/props/runtime/gothic-hand-torch-lod0.runtime.glb",
        "assets/models/props/runtime/player-rag-torch/asset.manifest.json",
        "assets/models/props/runtime/player-rag-torch/rag-torch-player-lod0.runtime.glb",
        "assets/models/props/runtime/player-sword-scabbard/asset.manifest.json",
        "assets/models/props/runtime/player-sword-scabbard/processing-receipt.json",
        "assets/models/props/runtime/player-sword-scabbard/player-sword-scabbard-lod0.runtime.glb",
        "assets/audio/menu/menu_room.wav",
        "assets/audio/menu/menu_chain.wav",
        "assets/audio/menu/asset.manifest.json",
        "assets/audio/filmcow/equipment/asset.manifest.json",
        "assets/audio/filmcow/equipment/sword_draw.wav",
        "assets/audio/filmcow/equipment/sword_sheath.wav",
        "assets/models/world/runtime/collapsed-entry/asset.manifest.json",
        "assets/models/world/runtime/chapter-entry-return-v1/asset.manifest.json",
        "assets/models/world/runtime/chapter-terrain-v1/asset.manifest.json",
        "assets/models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb",
        "assets/models/world/runtime/collapsed-entry/collapsed-entry-lod0.runtime.glb",
        "assets/models/world/runtime/chapter-entry-return-v1/collapsed-entry-lod0.runtime.glb",
        "assets/models/world/runtime/forest-tree-pair-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-rocks-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-rocks-v1/horde-rock-low_boulder.glb",
        "assets/models/world/runtime/forest-rocks-v1/horde-rock-split_shelf.glb",
        "assets/models/world/runtime/forest-rocks-v1/horde-rock-upright_crag.glb",
        "assets/models/world/runtime/forest-road-clue-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-road-clue-v1/horde-road-kerb.glb",
        "assets/models/world/runtime/forest-road-clue-v1/horde-road-waystone.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/asset.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/bellwether-tavern-v1.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/south-door.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/bellwether-south-door.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/mill-bench-drive.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/mill-bench-drive.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/mill-waterwheel.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/mill-waterwheel.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/window.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/bellwether-window.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.glb",
        "assets/models/world/runtime/bellwether-tavern-v1/wayside-road-register.manifest.json",
        "assets/models/world/runtime/bellwether-tavern-v1/wayside-road-register.glb",
        "assets/models/world/runtime/bellwether-loose-road-stone-v1/asset.manifest.json",
        "assets/models/world/runtime/bellwether-loose-road-stone-v1/loose-road-stone.glb",
        "assets/models/world/runtime/forest-deadwood-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-deadwood-v1/horde-dead-snag-lod2.glb",
        "assets/models/world/runtime/forest-deadwood-v1/horde-fallen-log.glb",
        "assets/models/world/runtime/forest-deadwood-v1/horde-gnarled-stump.glb",
        "assets/models/world/runtime/forest-deadwood-v1/horde-root-tangle.glb",
        "assets/models/world/runtime/forest-surroundings-v1/alder-far.glb",
        "assets/models/world/runtime/forest-surroundings-v1/alder-middle.glb",
        "assets/models/world/runtime/forest-surroundings-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-surroundings-v1/boundary-panel.glb",
        "assets/models/world/runtime/forest-surroundings-v1/pine-far.glb",
        "assets/models/world/runtime/forest-surroundings-v1/pine-middle.glb",
        "assets/models/world/runtime/forest-surroundings-v1/runtime-roster.json",
        "assets/models/world/runtime/forest-surroundings-v1/woodland-low-fern.glb",
        "assets/models/world/runtime/forest-understory-v1/asset.manifest.json",
        "assets/models/world/runtime/forest-understory-v1/horde-fern-open-clump.glb",
        "assets/models/world/runtime/forest-understory-v1/horde-fern-small-clump.glb",
        "assets/models/world/runtime/forest-tree-pair-v1/runtime-roster.json",
        "assets/models/world/runtime/forest-tree-pair-v1/horde-irregular-pine-v1-lod1.glb",
        "assets/models/world/runtime/forest-tree-pair-v1/horde-upright-alder-v1-lod1.glb",
        "assets/models/props/runtime/dielectric-fixture/asset.manifest.json",
        "assets/models/props/runtime/dielectric-fixture/closed-glass-lod0.runtime.glb",
        "assets/models/props/runtime/gothic-chest-base/asset.manifest.json",
        "assets/models/props/runtime/gothic-chest-base/gothic-chest-base-lod0.runtime.glb",
        "assets/models/props/runtime/gothic-chest-lid/asset.manifest.json",
        "assets/models/props/runtime/gothic-chest-lid/gothic-chest-lid-lod0.runtime.glb",
        "assets/models/props/runtime/reward-lantern-ring/asset.manifest.json",
        "assets/models/props/runtime/reward-lantern-ring/reward-lantern-ring-lod0.runtime.glb",
        "assets/models/props/runtime/reward-lantern-body/asset.manifest.json",
        "assets/models/props/runtime/reward-lantern-body/reward-lantern-body-lod0.runtime.glb",
        "assets/models/props/runtime/attack-warning-ring-v1/asset.manifest.json",
        "assets/models/props/runtime/attack-warning-ring-v1/attack-warning-ring-v1.runtime.glb",
        "assets/models/props/runtime/healing-flask-v1/asset.manifest.json",
        "assets/models/props/runtime/healing-flask-v1/healing-flask-v1.runtime.glb",
        "assets/models/player/runtime/asset.manifest.json",
        "assets/models/player/runtime/clip-manifest.json",
        "assets/models/player/runtime/gothic-traveller-lod0.runtime.glb",
        "assets/models/player/viewmodel/runtime/asset.manifest.json",
        "assets/models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb",
        "assets/textures/props/runtime/asset.manifest.json",
        "assets/textures/props/runtime/base-color.windows.ktx2",
        "assets/textures/props/runtime/chapter-terrain/base-color.windows.ktx2",
        "assets/textures/props/runtime/chapter-terrain/normal.windows.ktx2",
        "assets/textures/props/runtime/chapter-terrain/orm.windows.ktx2",
        "assets/models/characters/runtime/kit-warden-v1/asset.manifest.json",
        "assets/models/characters/runtime/kit-warden-v1/kit-warden-turn.runtime.glb",
        "assets/textures/characters/runtime/kit-warden-v1/base-color.windows.ktx2",
        "assets/textures/characters/runtime/kit-warden-v1/normal.windows.ktx2",
        "assets/textures/characters/runtime/kit-warden-v1/orm.windows.ktx2",
        "assets/textures/characters/runtime/kit-warden-v1/emissive.windows.ktx2",
        "assets/textures/props/runtime/normal.windows.ktx2",
        "assets/textures/props/runtime/orm.windows.ktx2",
        "assets/textures/props/runtime/emissive.windows.ktx2",
        "assets/audio/filmcow/sword_swing_1.wav",
        "assets/audio/pixabay/water_wet_step_1.wav",
        "assets/audio/pixabay/water_wet_step_2.wav",
        "assets/audio/pixabay/water_wet_step_3.wav",
        "assets/audio/pixabay/water_wet_step_4.wav",
        "assets/audio/pixabay/water-contact.manifest.json",
        "assets/audio/pixabay/keeper_death.wav",
        "assets/audio/kit/runtime/prologue.kit_grate.wav",
        "assets/audio/kit/runtime/rescue.found.wav",
        "assets/audio/kit/runtime/rescue.rope.wav",
        "assets/audio/kit/runtime/reunion.question.wav",
        "assets/audio/kit/runtime/reunion.hint.wav",
        "assets/audio/kit/runtime/reunion.proof.wav",
        "assets/audio/kit/runtime/reunion.first_piece.wav",
        "assets/audio/kit/runtime/reunion.depart.wav",
        "assets/audio/kit/runtime/forest.night.wav",
        "assets/audio/kit/runtime/forest.waystone.wav",
        "assets/audio/kit/runtime/forest.clue.wav",
        "assets/audio/kit/runtime/forest.wait.wav",
        "assets/audio/kit/runtime/forest.village.wav",
        "assets/audio/kit/runtime/flask.empty.wav",
        "assets/audio/kit/runtime/flask.topup.wav",
        "assets/audio/kit/runtime/flask-guidance.manifest.json",
        "assets/audio/kit/runtime/asset.manifest.json",
        "assets/audio/pixabay/keeper-death.manifest.json",
        "assets/audio/pixabay/waterfall_loop.wav",
        "assets/audio/pixabay/chest_unlock.wav",
        "assets/audio/pixabay/chest_open.wav",
        "assets/audio/pixabay/torch_extinguish.wav"
    )) {
        if ($entryNames -notcontains $required) { throw "Windows zip is missing required entry: $required" }
    }
    foreach ($forbidden in @("/source/", "/high/", "runtime-development", "gothic_arming_sword", "models/props/meshy/production-", ".processing.json", ".android.ktx2")) {
        if (@($entryNames | Where-Object { $_ -like "*$forbidden*" }).Count -ne 0) {
            throw "Windows zip contains forbidden development static asset content: $forbidden"
        }
    }
} finally {
    $archive.Dispose()
}

    foreach ($artifact in @($windowsZip,$debugCandidate,$androidCandidate)) {
        $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $artifact).Hash.ToLowerInvariant()
        Write-Output ("Verified SHA256: {0}  {1}" -f $hash,[IO.Path]::GetFileName($artifact))
    }
    Write-Output "Archive admission passed for $Version / Android versionCode $VersionCode; no build, signing, or package changes requested."
} finally {
    $resolved = [IO.Path]::GetFullPath($scratch)
    $prefix = $tempRoot.TrimEnd([IO.Path]::DirectorySeparatorChar,[IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    if (-not $resolved.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)) { throw 'Refusing to clean a package-check path outside the temp root.' }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}
