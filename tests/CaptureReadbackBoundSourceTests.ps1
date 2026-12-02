$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot

function Require([bool]$condition, [string]$message) {
    if (-not $condition) { throw $message }
}

$scene = Get-Content -LiteralPath (Join-Path $repoRoot 'src\vulkan\raytracing\PresentableTinyRtScene.cpp') -Raw
$windows = Get-Content -LiteralPath (Join-Path $repoRoot 'src\platform\windows\DiagnosticWindow.cpp') -Raw
$android = Get-Content -LiteralPath (Join-Path $repoRoot 'android\app\src\main\cpp\android_probe_bridge.cpp') -Raw

$captureStart = $scene.IndexOf('bool PresentableTinyRtScene::CaptureStorageImage(')
$captureEnd = $scene.IndexOf('} // namespace horde::vulkan::raytracing', $captureStart + 1)
Require ($captureStart -ge 0 -and $captureEnd -gt $captureStart) 'CaptureStorageImage implementation boundary is missing.'
$capture = $scene.Substring($captureStart, $captureEnd - $captureStart)
$limitCheck = $capture.IndexOf('BoundedRgba8ReadbackSize(')
$cpuAllocation = $capture.IndexOf('pixels.resize(')
$gpuAllocation = $capture.IndexOf('CreateBuffer(')
Require ($capture -match 'capturedExtent\s*=\s*reconstructed\s*\?\s*reconstructionOutput_->output\s*:\s*dispatchExtent_' -and
    $capture -match 'BoundedRgba8ReadbackSize\(\s*capturedExtent\.width,\s*capturedExtent\.height,\s*maxSourcePixels' -and
    $limitCheck -ge 0 -and
    $cpuAllocation -gt $limitCheck -and $gpuAllocation -gt $limitCheck) `
    'The selected native/reconstructed capture extent must pass its byte bound before CPU or GPU readback allocation.'

$windowStart = $windows.IndexOf('services.captureGameFrame = [&context]')
$windowEnd = $windows.IndexOf('ShowWindowsRemotePlaytestReport(', $windowStart)
Require ($windowStart -ge 0 -and $windowEnd -gt $windowStart) 'Windows consented capture callback boundary is missing.'
$windowCapture = $windows.Substring($windowStart, $windowEnd - $windowStart)
Require ($windowCapture.Contains('CaptureStorageImage(image, diagnostic,') -and
    $windowCapture.Contains('kPlaytestScreenshotMaxSourcePixels') -and
    -not $windowCapture.Contains('DispatchExtent()')) `
    'Windows report capture must bound the selected image in CaptureStorageImage, not precheck dispatch dimensions.'

$androidStart = $android.IndexOf('void CaptureConsentedPlaytestFrameOnRenderOwner(')
$androidEnd = $android.IndexOf("`nhorde::gameplay::ShowcaseBenchmarkMetadata", $androidStart)
Require ($androidStart -ge 0 -and $androidEnd -gt $androidStart) 'Android consented capture owner boundary is missing.'
$androidCapture = $android.Substring($androidStart, $androidEnd - $androidStart)
Require ($androidCapture.Contains('CaptureStorageImage(raw, diagnostic,') -and
    $androidCapture.Contains('kPlaytestScreenshotMaxSourcePixels') -and
    -not $androidCapture.Contains('DispatchExtent()')) `
    'Android report capture must bound the selected image in CaptureStorageImage, not precheck dispatch dimensions.'

Write-Output 'Capture readback bound source contracts passed.'
