# Windows AMD FSR playtest

The Windows Vulkan build can use AMD FSR to upscale the hardware ray-traced scene before tonemapping. Use the signed AMD FSR SDK 2.4 distribution. The build reads its headers in place, and the game loads the signed Vulkan DLLs from the runtime directory you set. [AMD FSR SDK](https://gpuopen.com/amd-fsr-sdk/)

## Build and launch

Use a private Windows CMake build directory. Set `HORDE_RT_WINDOWS_FSR=ON` and point `HORDE_RT_FSR_SDK_ROOT` to `Kits/FidelityFX` inside the SDK. You can also enable DLSS in the same build if you have the NVIDIA SDK. Keep any game-specific asset and packaging options from your private build profile when reconfiguring it.

```powershell
$fsrSdk = 'C:\path\to\AMD-FSR-SDK\Kits\FidelityFX'
$privateBuild = 'C:\path\to\private-windows-build'
cmake -S . -B $privateBuild -DHORDE_RT_WINDOWS_FSR=ON "-DHORDE_RT_FSR_SDK_ROOT=$fsrSdk"
cmake --build $privateBuild --config Release --target horde_rt_diagnostic_window
$env:HORDE_RT_FSR_RUNTIME_DIR = Join-Path $fsrSdk 'signedbin'
& (Join-Path $privateBuild 'Release\HordeLanternRT.exe') --fsr-quality
```

The runtime directory needs both `amd_fidelityfx_loader_vk.dll` and `amd_fidelityfx_upscaler_vk.dll`. Use `--fsr-quality` for the 1.5× upscale or `--fsr-balanced` for 1.7×. `--fsr` also selects Quality. Select one reconstruction mode per launch. The SDK sets the render resolution for the chosen mode and output size. [AMD scaling modes](https://gpuopen.com/manuals/fsr_sdk/techniques/super-resolution-ml/)

## Confirm the active provider

The `HORDE_FSR_PROVIDER` log line identifies the exact SDK provider, quality preset and input/output extents. `HORDE_FSR_PRESENTED` confirms the first successful presentation of an FSR result.

In the private playtest launcher, option 4 selects Quality and option 5 selects Balanced. Start with Quality to retain more detail in the paths and timber. Try Balanced when the GPU budget matters more. For the first test of a Radeon card or integrated GPU, record its model and driver, then compare native, Quality and Balanced on the same route. The [track analysis](AGENT_VALIDATION.md) reads the SDK log alongside the completed frames.

The RTX Balanced validation log hit the layer's ten-message cap on storage image format mismatches. FSR dispatches declared 32-bit float storage for depth, motion, luminance and mip-chain intermediates bound through 16-bit views. Vulkan requires these storage formats to match. Frame presentation establishes that the path ran. Image correctness for those intermediates remains open pending a clean vendor-provider validation run. [Vulkan storage image format rules](https://docs.vulkan.org/guide/latest/storage_image_and_texel_buffers.html)

AMD lists the Radeon RX 6000, 7000 and 9000 discrete families and selected Ryzen integrated GPUs for FSR 4.1.2. Vulkan support requires Adrenalin 26.10.1 or later. The Radeon 780M is expected to use FSR 3.1.6 if the device meets the game's Vulkan RT and storage-image requirements. Let the SDK select the version and check the provider line on the target machine. [AMD supported GPUs and drivers](https://gpuopen.com/amd-fsr-sdk/) · [AMD Radeon 780M specification](https://www.amd.com/en/products/processors/laptop/ryzen/7000-series/amd-ryzen-7-7840u.html)

On an RTX 5050 Laptop GPU, a private Debug checkpoint capture selected FSR 3.1.6. Quality rendered at 640×360 and Balanced at 564×317, both for a 960×540 output. The Balanced validation run reported ten storage-image format mismatch warnings within SDK-owned intermediate passes. Both modes captured and presented a frame. The latest compact-guide build also presented a Quality frame at Bellwether Square. FSR 4.1.2 on the Radeon RX 6000 series and the Radeon 780M fallback still need physical-device validation.

On the moving Bellwether track the same RTX laptop presented 1232×803 throughout. At the market the two native runs measured 5.69 and 5.82 ms median GPU time. Quality used 821×535 input and took 4.09 ms. Balanced used 724×472 and took 3.72 ms. Near the hearth the medians were 7.04 and 7.67 ms native, 4.53 ms Quality and 3.98 ms Balanced. At the gate the Quality p95 was 8.55 ms, close to the native controls at 8.31 and 8.55 ms. These four hidden runs measure GPU commands including reconstruction and transfer. The final captures show the same chair and masonry at the same display size. [Section timings and conditions](evidence/2026-12-03-reconstruction/windows-fsr-track.json) · [Hearth detail at display resolution](evidence/2026-12-03-reconstruction/windows-fsr-hearth-crops.png)
