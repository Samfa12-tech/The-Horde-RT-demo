function(horde_rt_attach_windows_path_tracing target)
    if(TARGET horde_rt_windows_path_trace_shader)
        add_dependencies(${target} horde_rt_windows_path_trace_shader)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/pathtrace")
        target_compile_definitions(${target} PUBLIC HORDE_RT_WINDOWS_PATH_TRACING=1)
        return()
    endif()
    if(NOT Vulkan_GLSLANG_VALIDATOR_EXECUTABLE)
        message(FATAL_ERROR "The Windows path tracing mode needs Vulkan SDK glslangValidator.")
    endif()
    get_filename_component(sdk_bin "${Vulkan_GLSLANG_VALIDATOR_EXECUTABLE}" DIRECTORY)
    find_program(path_spirv_validator NAMES spirv-val HINTS "${sdk_bin}" REQUIRED)
    set(shader_dir "${PROJECT_SOURCE_DIR}/shaders/raytracing")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/pathtrace")
    set(shader_source "${shader_dir}/pathtrace.rgen")
    set(shader_spirv "${output_dir}/pathtrace.rgen.spv")
    set(shader_header "${output_dir}/PathTraceRayGen.generated.h")
    set(embed_script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/HordeRtEmbedPathTrace.cmake")
    file(GLOB shader_includes CONFIGURE_DEPENDS "${shader_dir}/include/*.glsl")
    add_custom_command(
        OUTPUT "${shader_header}"
        BYPRODUCTS "${shader_spirv}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
        COMMAND "${Vulkan_GLSLANG_VALIDATOR_EXECUTABLE}" --target-env vulkan1.2
            -o "${shader_spirv}" "${shader_source}"
        COMMAND "${path_spirv_validator}" --target-env vulkan1.2 "${shader_spirv}"
        COMMAND ${CMAKE_COMMAND} "-DINPUT=${shader_spirv}" "-DOUTPUT=${shader_header}" -P "${embed_script}"
        DEPENDS "${shader_source}" ${shader_includes} "${embed_script}"
        VERBATIM)
    add_custom_target(horde_rt_windows_path_trace_shader DEPENDS "${shader_header}")
    add_dependencies(${target} horde_rt_windows_path_trace_shader)
    target_include_directories(${target} PRIVATE "${output_dir}")
    target_compile_definitions(${target} PUBLIC HORDE_RT_WINDOWS_PATH_TRACING=1)
endfunction()
