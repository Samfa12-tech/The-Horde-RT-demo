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
$packageVerifier = Join-Path $PSScriptRoot 'test-alpha-packages.ps1'
$packageValidationArguments = @{
    Version = $Version
    VersionCode = $VersionCode
    WindowsZipPath = $windowsZip
    AndroidPreviewApkPath = $debugCandidate
    AndroidApkPath = $androidCandidate
}
if ($bellwetherRelease -and $bellwetherInputs.Voices) { $packageValidationArguments.IncludeVoices = $true }
& $packageVerifier @packageValidationArguments
if ($LASTEXITCODE -ne 0) { throw 'Archive-only package admission failed.' }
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
