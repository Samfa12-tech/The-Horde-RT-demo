function(horde_rt_attach_private_windows_fsr target_name)
    set(HORDE_RT_FSR_SDK_ROOT "" CACHE PATH "Absolute path to Kits/FidelityFX in the private AMD FSR SDK 2.4")
    if(NOT IS_ABSOLUTE "${HORDE_RT_FSR_SDK_ROOT}" OR
       NOT EXISTS "${HORDE_RT_FSR_SDK_ROOT}/api/include/vk/ffx_api_vk.h" OR
       NOT EXISTS "${HORDE_RT_FSR_SDK_ROOT}/upscalers/include/ffx_upscale.h")
        message(FATAL_ERROR "Windows FSR requires HORDE_RT_FSR_SDK_ROOT pointing to Kits/FidelityFX in AMD FSR SDK 2.4.")
    endif()
    target_sources(${target_name} PRIVATE src/platform/windows/WindowsFsr.cpp)
    target_include_directories(${target_name} SYSTEM PRIVATE
        "${HORDE_RT_FSR_SDK_ROOT}/api/include"
        "${HORDE_RT_FSR_SDK_ROOT}/upscalers/include")
    target_link_libraries(${target_name} PRIVATE wintrust crypt32)
endfunction()
