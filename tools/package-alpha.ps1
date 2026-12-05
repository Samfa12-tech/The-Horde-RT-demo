param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [Parameter(Mandatory = $true)]
    [int]$VersionCode,
    [ValidateSet("Release", "Debug")]
    [string]$WindowsConfiguration = "Release",
    [string]$Horde17AssetRoot,
    [string]$BellwetherWindowsResidents,
    [string]$BellwetherAndroidResidents,
    [string]$BellwetherVoices,
    [string]$OutputRoot = (Join-Path $PSScriptRoot "..\releases\candidates"),
    [string]$CTestPath
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "release-version-policy.ps1")
. (Join-Path $PSScriptRoot "horde-night-audio-policy.ps1")
. (Join-Path $PSScriptRoot "horde-1.7-release-asset-policy.ps1")
Assert-HordeReleaseVersionIsMutable -Version $Version -VersionCode $VersionCode
$bellwetherRelease = $Version -eq '1.8.0'
$includeFoundation = $Version -in @('1.7.0', '1.8.0')
if ($includeFoundation) {
    if ([string]::IsNullOrWhiteSpace($Horde17AssetRoot)) { throw 'This package requires the pinned local Horde17AssetRoot.' }
    $Horde17AssetRoot=Assert-Horde17ReleaseAssets -AssetRoot $Horde17AssetRoot
} elseif ($Horde17AssetRoot) {
    throw 'The pinned flask and revival foundation is scoped to 1.7 and 1.8 packages.'
}
if ($bellwetherRelease) {
    if ($WindowsConfiguration -ne 'Release' -or !$BellwetherWindowsResidents -or !$BellwetherAndroidResidents) {
        throw 'Ordinary Bellwether packaging requires Windows Release and both pinned resident directories.'
    }
    . (Join-Path $PSScriptRoot 'horde-1.8-release-asset-policy.ps1')
    $bellwetherInputs = Get-Horde18ReleaseInputs -WindowsResidents $BellwetherWindowsResidents -AndroidResidents $BellwetherAndroidResidents -Voices $BellwetherVoices
} elseif ($BellwetherWindowsResidents -or $BellwetherAndroidResidents -or $BellwetherVoices) {
    throw 'Ordinary Bellwether assets require version 1.8.0.'
}

function Find-LatestVersionedTool {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string]$RelativeToolPath
    )

    $matches = foreach ($directory in Get-ChildItem -LiteralPath $Root -Directory -ErrorAction SilentlyContinue) {
        $version = $null
        if ([Version]::TryParse($directory.Name, [ref]$version)) {
            $candidate = Join-Path $directory.FullName $RelativeToolPath
            if (Test-Path -LiteralPath $candidate) {
                [PSCustomObject]@{ Version = $version; Path = $candidate }
            }
        }
    }
    $selected = $matches | Sort-Object Version -Descending | Select-Object -First 1
    if (-not $selected) {
        throw "Could not find $RelativeToolPath beneath $Root"
    }
    return $selected.Path
}

$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot ".."))
$compassVerifier = Join-Path $PSScriptRoot "verify-kit-compass-package.py"
& python $compassVerifier --source
if ($LASTEXITCODE -ne 0) { throw "Pinned Kit compass source verification failed." }
. (Join-Path $PSScriptRoot "music-asset-policy.ps1")
. (Join-Path $PSScriptRoot "third-party-notice-policy.ps1")
. (Join-Path $PSScriptRoot "horde-1.6.2-asset-policy.ps1")
$null = Assert-HordeMusicAssets -RepositoryRoot $repoRoot
$null = Assert-Horde162Assets -RepositoryRoot $repoRoot
$outputFull = [IO.Path]::GetFullPath($OutputRoot)
$allowedRoot = [IO.Path]::GetFullPath((Join-Path $repoRoot "releases\candidates"))
$allowedPrefix = $allowedRoot.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
if ($outputFull -ne $allowedRoot -and -not $outputFull.StartsWith($allowedPrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw "OutputRoot must stay inside $allowedRoot"
}

$cmake = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path -LiteralPath $cmake)) {
    $cmakeCommand = Get-Command cmake -ErrorAction Stop
    $cmake = $cmakeCommand.Source
}

$safeVersion = $Version -replace '[^0-9A-Za-z.-]', '-'
$baseName = "Horde-Lantern-RT-Alpha-$safeVersion"
$releaseSigningConfigured = $false
if ($env:HORDE_VALIDATION_UNSIGNED -ne '1') {
    $releaseSigningValues = @(
        $env:HORDE_RELEASE_STORE_FILE,
        $env:HORDE_RELEASE_STORE_PASSWORD,
        $env:HORDE_RELEASE_KEY_ALIAS,
        $env:HORDE_RELEASE_KEY_PASSWORD
    )
    $releaseSigningConfigured = @($releaseSigningValues | Where-Object { [string]::IsNullOrWhiteSpace($_) }).Count -eq 0
}
$stageRoot = Join-Path $outputFull "stage"
$windowsStage = Join-Path $stageRoot "$baseName-Windows-x64"
$candidateFiles = @(
    (Join-Path $outputFull "$baseName-Windows-x64.zip"),
    (Join-Path $outputFull "$baseName-Android-preview-debug-signed.apk"),
    (Join-Path $outputFull "$baseName-Android.apk"),
    (Join-Path $outputFull "$baseName-Android-UNSIGNED-DO-NOT-PUBLISH.apk"),
    (Join-Path $outputFull "SHA256SUMS.txt")
)

foreach ($path in @($stageRoot, $outputFull)) {
    if (Test-Path -LiteralPath $path) {
        $resolved = [IO.Path]::GetFullPath($path)
        if ($resolved -ne $allowedRoot -and -not $resolved.StartsWith($allowedPrefix, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Refusing to clean path outside candidate output: $resolved"
        }
    }
}
if (Test-Path -LiteralPath $stageRoot) {
    Remove-Item -LiteralPath $stageRoot -Recurse -Force
}
foreach ($candidateFile in $candidateFiles) {
    if (Test-Path -LiteralPath $candidateFile) {
        Remove-Item -LiteralPath $candidateFile -Force
    }
}
New-Item -ItemType Directory -Force -Path $windowsStage | Out-Null

$windowsBuild = Join-Path $repoRoot $(if ($bellwetherRelease) { 'build/windows-bellwether-ordinary' } else { 'build' })
$bellwetherGraphics = if ($bellwetherRelease) {
    @('-DHORDE_RT_WINDOWS_TEMPORAL=ON', '-DHORDE_RT_WINDOWS_PATH_TRACING=OFF',
      '-DHORDE_RT_WINDOWS_DLSS=OFF', '-DHORDE_RT_WINDOWS_FSR=OFF')
} else { @() }
& $cmake -S $repoRoot -B $windowsBuild -G "Visual Studio 17 2022" -A x64 @bellwetherGraphics `
    -DHORDE_RT_PRIVATE_REVIVAL=OFF -DHORDE_RT_FLASK_CANDIDATE=OFF -DHORDE_RT_WINDOWS_ACCEPTANCE=OFF `
    -DHORDE_RT_WINDOWS_BELLWETHER_CANDIDATE=OFF `
    "-DHORDE_RT_WINDOWS_BELLWETHER_RELEASE=$(if($bellwetherRelease){'ON'}else{'OFF'})" `
    "-DHORDE_RT_SHIPPING17_CONTENT=$(if($includeFoundation){'ON'}else{'OFF'})"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
& $cmake --build $windowsBuild --config $WindowsConfiguration
if ($LASTEXITCODE -ne 0) { throw "Windows build failed." }
$ctest = if ($CTestPath) { (Get-Item -LiteralPath $CTestPath -ErrorAction Stop).FullName }
         else { Join-Path (Split-Path -Parent $cmake) "ctest.exe" }
& $ctest --test-dir $windowsBuild -C $WindowsConfiguration --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Windows CTest suite failed." }

$windowsExe = Join-Path $windowsBuild "$WindowsConfiguration\HordeLanternRT.exe"
& python $compassVerifier --exe $windowsExe
if ($LASTEXITCODE -ne 0) { throw "Assembled Windows compass resource verification failed." }
$windowsSdkBin = Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\bin"
$mt = Find-LatestVersionedTool -Root $windowsSdkBin -RelativeToolPath "x64\mt.exe"
$manifestAudit = Join-Path $outputFull "HordeLanternRT.embedded.manifest"
try {
    & $mt -nologo "-inputresource:$windowsExe;#1" "-out:$manifestAudit"
    if ($LASTEXITCODE -ne 0) { throw "Failed to extract the Windows application manifest." }
    $manifestText = Get-Content -LiteralPath $manifestAudit -Raw
    if ($manifestText -notmatch 'PerMonitorV2') {
        throw "Windows executable does not declare Per-Monitor V2 DPI awareness."
    }
} finally {
    if (Test-Path -LiteralPath $manifestAudit) {
        Remove-Item -LiteralPath $manifestAudit -Force
    }
}
$windowsBinaryText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($windowsExe))
if ($windowsBinaryText.Contains(' [isolated acceptance]')) {
    throw 'Development-only isolated Windows acceptance builds cannot enter release packaging.'
}
foreach ($creditMarker in @(
    "credits and licences", "cgltf by Johannes Kuhlmann", "THIRD_PARTY_NOTICES/cgltf-LICENSE.txt", "Hotstrike Studio", "FilmCow", "Meshy", "DRAGON-STUDIO", "Pixabay",
    "Production Gothic arming sword created with Meshy; runtime processing by Samfa12/Codex",
    "Production medieval hand torch created with Meshy; runtime processing by Samfa12/Codex"
    "Historical-Gothic traveller/fighter and viewmodel gauntlets created with Meshy; runtime processing and animation integration by Samfa12/Codex"
    "Production Gothic reward chest created with Meshy; runtime processing by Samfa12/Codex"
    "Production Gothic reward lantern created with Meshy; runtime processing by Samfa12/Codex"
)) {
    if ($windowsBinaryText -notmatch [regex]::Escape($creditMarker)) {
        throw "Windows executable is missing in-app credit marker: $creditMarker"
    }
}
$windowsVersion = (Get-Item -LiteralPath $windowsExe).VersionInfo
if ($windowsVersion.FileVersion -ne $Version -or $windowsVersion.ProductVersion -ne $Version) {
    throw "Windows executable version mismatch: file=$($windowsVersion.FileVersion), product=$($windowsVersion.ProductVersion), expected=$Version"
}
$releaseNoteMatches = @(Get-ChildItem -LiteralPath (Join-Path $repoRoot "docs") -Filter "*RELEASE_NOTES*.md" -File |
    Where-Object {
        $text = Get-Content -LiteralPath $_.FullName -Raw
        $text.Contains("Package version: ``$Version``") -and
            $text.Contains("Android version code: ``$VersionCode``")
    })
if ($releaseNoteMatches.Count -ne 1) {
    throw "Expected exactly one release-note file for $Version / Android versionCode $VersionCode; found $($releaseNoteMatches.Count)."
}
$releaseNotes = $releaseNoteMatches[0].FullName
Copy-Item -LiteralPath $windowsExe -Destination (Join-Path $windowsStage "HordeLanternRT.exe")
Copy-Item -LiteralPath (Join-Path $repoRoot "release\windows\README.txt") -Destination (Join-Path $windowsStage "README.txt")
Copy-Item -LiteralPath (Join-Path $repoRoot "ASSET_LICENSES.md") -Destination (Join-Path $windowsStage "ASSET_LICENSES.md")
Copy-HordeThirdPartyNotices -RepositoryRoot $repoRoot -PackageRoot $windowsStage
Copy-Item -LiteralPath $releaseNotes -Destination (Join-Path $windowsStage "ALPHA_RELEASE_NOTES.md")

$lichLicenceEvidence = @(
    (Join-Path $repoRoot "assets\models\enemies\meshy\lich_placeholder_source_licence.md"),
    (Join-Path $repoRoot "assets\models\enemies\meshy\lich_placeholder_source_licence.png")
) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if ($null -eq $lichLicenceEvidence) {
    throw "Lich public-package gate is unmet. Retain the original CC0 source URL or licence screenshot before packaging."
}

$assetCopies = @(
    @{ Source = "assets\models\enemies\meshy\skeleton_biped_merged_animations_v01.glb"; Destination = "assets\models\enemies\meshy" },
    @{ Source = "assets\models\enemies\meshy\lich_placeholder_merged_animations_v01.glb"; Destination = "assets\models\enemies\meshy" },
    @{ Source = "assets\textures\meshy\lich_placeholder_v01\base-color-2048-rgba8.ktx2"; Destination = "assets\textures\meshy\lich_placeholder_v01" },
    @{ Source = "assets\textures\meshy\lich_placeholder_v01\emissive-2048-rgba8.ktx2"; Destination = "assets\textures\meshy\lich_placeholder_v01" },
    @{ Source = "assets\textures\polyhaven\mobile_1k\diff-array-512.rgba"; Destination = "assets\textures\polyhaven\mobile_1k" },
    @{ Source = "assets\textures\polyhaven\mobile_1k\normal-array-512.rgba"; Destination = "assets\textures\polyhaven\mobile_1k" },
    @{ Source = "assets\textures\polyhaven\mobile_1k\arm-array-512.rgba"; Destination = "assets\textures\polyhaven\mobile_1k" },
    @{ Source = "assets\models\weapons\runtime\asset.manifest.json"; Destination = "assets\models\weapons\runtime" },
    @{ Source = "assets\models\weapons\runtime\gothic-arming-sword-rh-lod0.runtime.glb"; Destination = "assets\models\weapons\runtime" },
    @{ Source = "assets\models\props\runtime\asset.manifest.json"; Destination = "assets\models\props\runtime" },
    @{ Source = "assets\models\props\runtime\gothic-hand-torch-lod0.runtime.glb"; Destination = "assets\models\props\runtime" },
    @{ Source = "assets\models\props\runtime\player-rag-torch\asset.manifest.json"; Destination = "assets\models\props\runtime\player-rag-torch" },
    @{ Source = "assets\models\props\runtime\player-rag-torch\rag-torch-player-lod0.runtime.glb"; Destination = "assets\models\props\runtime\player-rag-torch" },
    @{ Source = "assets\models\props\runtime\dielectric-fixture\asset.manifest.json"; Destination = "assets\models\props\runtime\dielectric-fixture" },
    @{ Source = "assets\models\props\runtime\dielectric-fixture\closed-glass-lod0.runtime.glb"; Destination = "assets\models\props\runtime\dielectric-fixture" },
    @{ Source = "assets\models\props\runtime\gothic-chest-base\asset.manifest.json"; Destination = "assets\models\props\runtime\gothic-chest-base" },
    @{ Source = "assets\models\props\runtime\gothic-chest-base\gothic-chest-base-lod0.runtime.glb"; Destination = "assets\models\props\runtime\gothic-chest-base" },
    @{ Source = "assets\models\props\runtime\gothic-chest-lid\asset.manifest.json"; Destination = "assets\models\props\runtime\gothic-chest-lid" },
    @{ Source = "assets\models\props\runtime\gothic-chest-lid\gothic-chest-lid-lod0.runtime.glb"; Destination = "assets\models\props\runtime\gothic-chest-lid" },
    @{ Source = "assets\models\props\runtime\reward-lantern-ring\asset.manifest.json"; Destination = "assets\models\props\runtime\reward-lantern-ring" },
    @{ Source = "assets\models\props\runtime\reward-lantern-ring\reward-lantern-ring-lod0.runtime.glb"; Destination = "assets\models\props\runtime\reward-lantern-ring" },
    @{ Source = "assets\models\props\runtime\reward-lantern-body\asset.manifest.json"; Destination = "assets\models\props\runtime\reward-lantern-body" },
    @{ Source = "assets\models\props\runtime\reward-lantern-body\reward-lantern-body-lod0.runtime.glb"; Destination = "assets\models\props\runtime\reward-lantern-body" },
    @{ Source = "assets\models\props\runtime\attack-warning-ring-v1\asset.manifest.json"; Destination = "assets\models\props\runtime\attack-warning-ring-v1" },
    @{ Source = "assets\models\props\runtime\attack-warning-ring-v1\attack-warning-ring-v1.runtime.glb"; Destination = "assets\models\props\runtime\attack-warning-ring-v1" },
    @{ Source = "assets\models\props\runtime\healing-flask-v1\asset.manifest.json"; Destination = "assets\models\props\runtime\healing-flask-v1" },
    @{ Source = "assets\models\props\runtime\healing-flask-v1\healing-flask-v1.runtime.glb"; Destination = "assets\models\props\runtime\healing-flask-v1" },
    @{ Source = "assets\models\player\runtime\asset.manifest.json"; Destination = "assets\models\player\runtime" },
    @{ Source = "assets\models\player\runtime\clip-manifest.json"; Destination = "assets\models\player\runtime" },
    @{ Source = "assets\models\player\runtime\gothic-traveller-lod0.runtime.glb"; Destination = "assets\models\player\runtime" },
    @{ Source = "assets\models\player\viewmodel\runtime\asset.manifest.json"; Destination = "assets\models\player\viewmodel\runtime" },
    @{ Source = "assets\models\player\viewmodel\runtime\gothic-traveller-viewmodel.runtime.glb"; Destination = "assets\models\player\viewmodel\runtime" },
    @{ Source = "assets\textures\props\runtime\asset.manifest.json"; Destination = "assets\textures\props\runtime" },
    @{ Source = "assets\textures\props\runtime\base-color.windows.ktx2"; Destination = "assets\textures\props\runtime" },
    @{ Source = "assets\textures\props\runtime\normal.windows.ktx2"; Destination = "assets\textures\props\runtime" },
    @{ Source = "assets\textures\props\runtime\orm.windows.ktx2"; Destination = "assets\textures\props\runtime" },
    @{ Source = "assets\textures\props\runtime\emissive.windows.ktx2"; Destination = "assets\textures\props\runtime" }
)
foreach ($copy in $assetCopies) {
    $destination = Join-Path $windowsStage $copy.Destination
    New-Item -ItemType Directory -Force -Path $destination | Out-Null
    Copy-Item -LiteralPath (Join-Path $repoRoot $copy.Source) -Destination $destination
}
$audioDestination = Join-Path $windowsStage "assets\audio\filmcow"
New-Item -ItemType Directory -Force -Path $audioDestination | Out-Null
Get-ChildItem -Path (Join-Path $repoRoot "assets\audio\filmcow\*.wav") |
    Where-Object Name -ne 'forest_distant_bird.wav' | Copy-Item -Destination $audioDestination
Copy-Item -LiteralPath (Join-Path $repoRoot "assets\audio\filmcow\forest-distant-bird.manifest.json") -Destination $audioDestination
Copy-HordeNightAudioRuntimeAssets -RepositoryRoot $repoRoot -AssetRoot (Join-Path $windowsStage 'assets')
$null = Copy-Horde162RuntimeAssets -RepositoryRoot $repoRoot -AssetRoot (Join-Path $windowsStage "assets") -Platform Windows
$null = Copy-HordeMusicRuntimeAssets -RepositoryRoot $repoRoot -AssetRoot (Join-Path $windowsStage "assets")
if ($includeFoundation) { Copy-Horde17ReleaseAssets -AssetRoot $Horde17AssetRoot -DestinationRoot $windowsStage }
if ($bellwetherRelease) { Copy-Horde18WindowsAssets -Inputs $bellwetherInputs -PackageRoot $windowsStage }

$windowsZip = Join-Path $outputFull "$baseName-Windows-x64.zip"
if (Test-Path -LiteralPath $windowsZip) { Remove-Item -LiteralPath $windowsZip -Force }
Compress-Archive -Path (Join-Path $windowsStage "*") -DestinationPath $windowsZip -CompressionLevel Optimal
$null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $windowsZip
Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $windowsZip -Platform Windows
Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $windowsZip -Platform Windows
if ($includeFoundation) { Assert-Horde17ReleasePackage -ArchivePath $windowsZip -Platform Windows }
if ($bellwetherRelease) { Assert-Horde18ReleasePackage -ArchivePath $windowsZip -Platform Windows -IncludeVoices:([bool]$bellwetherInputs.Voices) }

$androidAssetArguments = @("-PhordeShipping17AssetDir=$Horde17AssetRoot")
if ($bellwetherRelease) {
    $androidAssetArguments += @('-PhordeBellwetherRelease=true',
        "-PhordeBellwetherResidentDir=$($bellwetherInputs.AndroidResidents)",
        "-PhordeBellwetherVoiceDir=$($bellwetherInputs.Voices)")
}
$previewVariant = if ($bellwetherRelease) { 'bellwetherPreview' } else { 'debug' }
$previewTask = if ($bellwetherRelease) { 'assembleBellwetherPreview' } else { 'assembleDebug' }
Push-Location (Join-Path $repoRoot "android")
try {
    .\gradlew.bat $previewTask assembleRelease lintRelease -PhordePrivateRevivalDir= -PhordeFlaskCandidateDir= @androidAssetArguments --console=plain
    if ($LASTEXITCODE -ne 0) { throw "Android build or lint failed." }
} finally {
    Pop-Location
}

$resolveApk = Join-Path $PSScriptRoot 'resolve-android-apk.ps1'
$androidRoot = Join-Path $repoRoot 'android'
$debugApk = & $resolveApk -AndroidRoot $androidRoot -Variant $previewVariant
$debugCandidate = Join-Path $outputFull "$baseName-Android-preview-debug-signed.apk"
Copy-Item -LiteralPath $debugApk -Destination $debugCandidate -Force
$null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $debugCandidate
& python $compassVerifier --apk $debugCandidate
if ($LASTEXITCODE -ne 0) { throw "Debug Android compass payload verification failed." }
Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $debugCandidate -Platform Android
Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $debugCandidate -Platform Android

$releaseApk = & $resolveApk -AndroidRoot $androidRoot -Variant release
$releaseApkName = Split-Path -Leaf $releaseApk
if ($releaseSigningConfigured -and $releaseApkName -eq 'app-release.apk') {
    $androidCandidate = Join-Path $outputFull "$baseName-Android.apk"
    Copy-Item -LiteralPath $releaseApk -Destination $androidCandidate -Force
    $androidStatus = "SIGNED"
} elseif (!$releaseSigningConfigured -and $releaseApkName -eq 'app-release-unsigned.apk') {
    $androidCandidate = Join-Path $outputFull "$baseName-Android-UNSIGNED-DO-NOT-PUBLISH.apk"
    Copy-Item -LiteralPath $releaseApk -Destination $androidCandidate -Force
    $androidStatus = "UNSIGNED - DO NOT PUBLISH"
} elseif ($releaseSigningConfigured) {
    throw "Release signing was configured, but no signed release APK was produced."
} else {
    throw "No unsigned Android release APK was produced."
}
$null = Assert-HordeMusicPackage -RepositoryRoot $repoRoot -ArchivePath $androidCandidate
& python $compassVerifier --apk $androidCandidate
if ($LASTEXITCODE -ne 0) { throw "Assembled Android compass payload verification failed." }
Assert-HordeThirdPartyNoticesPackage -RepositoryRoot $repoRoot -ArchivePath $androidCandidate -Platform Android
Assert-Horde162Package -RepositoryRoot $repoRoot -ArchivePath $androidCandidate -Platform Android
if ($includeFoundation) { Assert-Horde17ReleasePackage -ArchivePath $androidCandidate -Platform Android }
if ($bellwetherRelease) {
    Assert-Horde18ReleasePackage -ArchivePath $androidCandidate -Platform Android -IncludeVoices:([bool]$bellwetherInputs.Voices)
    Assert-Horde18AndroidPreviewParity -ReleaseApk $androidCandidate -PreviewApk $debugCandidate
}

$androidSdkRoot = if (-not [string]::IsNullOrWhiteSpace($env:ANDROID_HOME)) {
    $env:ANDROID_HOME
} elseif (-not [string]::IsNullOrWhiteSpace($env:ANDROID_SDK_ROOT)) {
    $env:ANDROID_SDK_ROOT
} else {
    throw "ANDROID_HOME or ANDROID_SDK_ROOT is required to inspect the Android candidate."
}
$androidBuildTools = Join-Path $androidSdkRoot "build-tools"
$aapt2 = Find-LatestVersionedTool -Root $androidBuildTools -RelativeToolPath "aapt2.exe"
$zipalign = Find-LatestVersionedTool -Root $androidBuildTools -RelativeToolPath "zipalign.exe"
$androidResources = (& $aapt2 dump resources $androidCandidate 2>&1 | Out-String)
if ($LASTEXITCODE -ne 0) { throw "Failed to inspect Android resources in $androidCandidate" }
foreach ($creditMarker in @(
    "string/credits_body", "cgltf by Johannes Kuhlmann", "THIRD_PARTY_NOTICES/cgltf-LICENSE.txt", "Hotstrike Studio", "FilmCow", "Meshy", "DRAGON-STUDIO", "Pixabay",
    "Production Gothic arming sword created with Meshy; runtime processing by Samfa12/Codex",
    "Production medieval hand torch created with Meshy; runtime processing by Samfa12/Codex"
    "Historical-Gothic traveller/fighter and viewmodel gauntlets created with Meshy; runtime processing and animation integration by Samfa12/Codex"
    "Production Gothic reward chest created with Meshy; runtime processing by Samfa12/Codex"
    "Production Gothic reward lantern created with Meshy; runtime processing by Samfa12/Codex"
)) {
    if ($androidResources -notmatch [regex]::Escape($creditMarker)) {
        throw "Android candidate is missing in-app credit marker: $creditMarker"
    }
}

& (Join-Path $repoRoot "tools\test-held-item-package-contract.ps1") `
    -AndroidApkPath $androidCandidate -WindowsZipPath $windowsZip -RequireHorde162World
if ($LASTEXITCODE -ne 0) { throw "Held-item package attribution contract failed." }
$androidManifest = (& $aapt2 dump xmltree --file AndroidManifest.xml $androidCandidate 2>&1 | Out-String)
if ($LASTEXITCODE -ne 0) { throw "Failed to inspect the Android manifest in $androidCandidate" }
$escapedVersion = [regex]::Escape($Version)
if ($androidManifest -notmatch "versionName[^\r\n]*=`"$escapedVersion`"") {
    throw "Android candidate does not contain versionName $Version."
}
if ($androidManifest -notmatch "versionCode[^\r\n]*=$VersionCode(?:\s|$)") {
    throw "Android candidate does not contain versionCode $VersionCode."
}
if ($androidManifest -notmatch 'screenOrientation[^\r\n]*=13(?:\s|$)') {
    throw "Android candidate must support portrait/landscape with the user's rotation preference (fullUser=13)."
}
if ($androidManifest -notmatch 'configChanges[^\r\n]*=(?:0x0*4f0|1264)(?:\s|$)') {
    throw "Android candidate must retain the Activity/session across orientation, screen-size and controller keyboard/navigation changes."
}

& $zipalign -c -P 16 -v 4 $androidCandidate | Out-Null
if ($LASTEXITCODE -ne 0) {
    throw "Android candidate failed 16 KiB APK alignment verification."
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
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
$strippedNativeRoot = Join-Path $repoRoot "android\app\build\intermediates\stripped_native_libs\release\stripReleaseDebugSymbols\out\lib"
$releaseNativeLibraries = @(Get-ChildItem -LiteralPath $strippedNativeRoot -Recurse -Filter "*.so")
if ($releaseNativeLibraries.Count -lt 1) {
    throw "Could not find stripped Android release libraries for 16 KiB ELF verification."
}
foreach ($nativeLibrary in $releaseNativeLibraries) {
    $programHeaders = @(& $readelf -l $nativeLibrary.FullName 2>&1 | Select-String '^\s*LOAD\s')
    if ($LASTEXITCODE -ne 0 -or $programHeaders.Count -lt 1) {
        throw "Failed to inspect ELF program headers: $($nativeLibrary.FullName)"
    }
    foreach ($header in $programHeaders) {
        if ($header.Line -notmatch '\s0x4000\s*$') {
            throw "Android release library has a LOAD segment below 16 KiB alignment: $($nativeLibrary.FullName)"
        }
    }
}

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

$knownCandidates = @(
    $windowsZip,
    $debugCandidate,
    (Join-Path $outputFull "$baseName-Android.apk"),
    (Join-Path $outputFull "$baseName-Android-UNSIGNED-DO-NOT-PUBLISH.apk")
)
$hashTargets = @($knownCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -Unique)
$hashLines = foreach ($target in $hashTargets) {
    $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $target
    "$($hash.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($target))"
}
$hashFile = Join-Path $outputFull "SHA256SUMS.txt"
$hashLines | Set-Content -LiteralPath $hashFile -Encoding ascii

if (Test-Path -LiteralPath $stageRoot) {
    Remove-Item -LiteralPath $stageRoot -Recurse -Force
}

Write-Host "Windows candidate: $windowsZip"
Write-Host "Android preview:   $debugCandidate"
Write-Host "Android release:   $androidCandidate ($androidStatus)"
Write-Host "Hashes:            $hashFile"
