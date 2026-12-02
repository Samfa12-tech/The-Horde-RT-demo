function(horde_rt_attach_private_windows_dlss target_name)
    set(HORDE_RT_NGX_SDK_ROOT "" CACHE PATH "Absolute path to the private NVIDIA NGX SDK")
    # Horde uses /MT and /MTd. Select NVIDIA's matching static-CRT libraries.
    set(ngx_lib "${HORDE_RT_NGX_SDK_ROOT}/lib/Windows_x86_64/x64")
    if(NOT IS_ABSOLUTE "${HORDE_RT_NGX_SDK_ROOT}" OR
       NOT EXISTS "${HORDE_RT_NGX_SDK_ROOT}/include/nvsdk_ngx_helpers_dlssd_vk.h" OR
       NOT EXISTS "${ngx_lib}/nvsdk_ngx_s.lib" OR
       NOT EXISTS "${ngx_lib}/nvsdk_ngx_s_dbg.lib")
        message(FATAL_ERROR "Windows DLSS requires HORDE_RT_NGX_SDK_ROOT pointing to the NVIDIA DLSS SDK with static-CRT x64 NGX libraries.")
    endif()

    target_sources(${target_name} PRIVATE src/platform/windows/WindowsDlss.cpp)
    target_include_directories(${target_name} SYSTEM PRIVATE "${HORDE_RT_NGX_SDK_ROOT}/include")
    target_link_libraries(${target_name} PRIVATE
        "$<$<CONFIG:Debug>:${ngx_lib}/nvsdk_ngx_s_dbg.lib>"
        "$<$<NOT:$<CONFIG:Debug>>:${ngx_lib}/nvsdk_ngx_s.lib>")
endfunction()
