# Frozen shader artifacts are tracked as configure dependencies only.  Runtime
# pipeline selection deliberately remains on the two compatibility includes.
function(horde_rt_configure_raygen_artifacts repository_root)
    find_program(HORDE_RT_RAYGEN_POLICY_POWERSHELL NAMES pwsh powershell REQUIRED)
    execute_process(
        COMMAND ${HORDE_RT_RAYGEN_POLICY_POWERSHELL} -NoProfile -File
            "${repository_root}/tools/GenerateRtPipelineVariantCatalog.ps1" -Check
        RESULT_VARIABLE HORDE_RT_RAYGEN_CATALOG_ADAPTER_RESULT)
    if(NOT HORDE_RT_RAYGEN_CATALOG_ADAPTER_RESULT EQUAL 0)
        message(FATAL_ERROR "Frozen RT catalog adapter is stale or malformed.")
    endif()
    set(HORDE_RT_RAYGEN_COMPATIBILITY_ARTIFACTS
        "${repository_root}/src/vulkan/raytracing/MinimalRayGenShader.inc"
        "${repository_root}/src/vulkan/raytracing/MinimalLegacyRayGenShader.inc"
        PARENT_SCOPE)
    set(HORDE_RT_RAYGEN_VARIANT_ARTIFACTS
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_high_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_high_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_mobile_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_mobile_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_high_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_high_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_mobile_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_mobile_opaque_fast.inc"
        PARENT_SCOPE)
    set(HORDE_RT_RAYGEN_ARTIFACT_AUTHORITIES
        "${repository_root}/tools/raygen-variant-catalog.json"
        "${repository_root}/tools/raygen-variants.json"
        "${repository_root}/tools/raygen-variant-budgets.json"
        "${repository_root}/tools/compile-raygen.ps1"
        "${repository_root}/tools/GenerateRtPipelineVariantCatalog.ps1"
        "${repository_root}/src/vulkan/raytracing/RtPipelineVariantCatalog.generated.h"
        PARENT_SCOPE)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${repository_root}/src/vulkan/raytracing/MinimalRayGenShader.inc"
        "${repository_root}/src/vulkan/raytracing/MinimalLegacyRayGenShader.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_high_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_high_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_mobile_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/diagnostic_mobile_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_high_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_high_opaque_fast.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_mobile_generic_dielectric.inc"
        "${repository_root}/src/vulkan/raytracing/variants/shipping_mobile_opaque_fast.inc"
        "${repository_root}/tools/raygen-variant-catalog.json"
        "${repository_root}/tools/raygen-variants.json"
        "${repository_root}/tools/raygen-variant-budgets.json"
        "${repository_root}/tools/compile-raygen.ps1")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${repository_root}/tools/GenerateRtPipelineVariantCatalog.ps1"
        "${repository_root}/src/vulkan/raytracing/RtPipelineVariantCatalog.generated.h")
endfunction()

# Each opt-in package adds one generic material module per hardware backend for
# its selected build profile. The frozen ordinary route is still the default.
function(horde_rt_attach_reconstruction_guides target_name repository_root platform_name)
    if(ARGC EQUAL 5)
        set(instrumentation "${ARGV3}")
        set(quality "${ARGV4}")
    else()
        get_target_property(instrumentation ${target_name} HORDE_RT_GUIDE_INSTRUMENTATION)
        get_target_property(quality ${target_name} HORDE_RT_GUIDE_QUALITY)
        if(instrumentation MATCHES "-NOTFOUND$" OR quality MATCHES "-NOTFOUND$")
            message(FATAL_ERROR "Configure the RT raygen policy before attaching reconstruction guides.")
        endif()
    endif()
    if(platform_name STREQUAL "Windows")
        set(mode 2)
        set(extra_flags -DHORDE_RT_DLSS_GUIDES=1)
    elseif(platform_name STREQUAL "Android" OR platform_name STREQUAL "WindowsTemporal")
        set(mode 1)
    else()
        message(FATAL_ERROR "Unknown reconstruction shader platform: ${platform_name}")
    endif()
    find_program(HORDE_RT_GUIDE_GLSLANG NAMES glslangValidator
        HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    get_filename_component(shader_tools "${HORDE_RT_GUIDE_GLSLANG}" DIRECTORY)
    find_program(HORDE_RT_GUIDE_SPIRV_OPT NAMES spirv-opt
        HINTS "${shader_tools}" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    find_program(HORDE_RT_GUIDE_SPIRV_VAL NAMES spirv-val
        HINTS "${shader_tools}" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    set(shader_dir "${repository_root}/shaders/raytracing")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/reconstruction/${target_name}/$<CONFIG>")
    set(embed_script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/HordeRtEmbedPathTrace.cmake")
    file(GLOB shader_includes CONFIGURE_DEPENDS "${shader_dir}/include/*.glsl")
    foreach(stage IN ITEMS rgen comp)
        if(stage STREQUAL "rgen")
            set(symbol kGuidedRayGen)
            set(header_name GuidedRayGen.generated.h)
        else()
            set(symbol kGuidedRayQuery)
            set(header_name GuidedRayQuery.generated.h)
        endif()
        set(header "${output_dir}/${header_name}")
        set(raw "${output_dir}/minimal.${stage}.raw.spv")
        set(spirv "${output_dir}/minimal.${stage}.spv")
        add_custom_command(
            OUTPUT "${header}"
            BYPRODUCTS "${raw}" "${spirv}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
            COMMAND "${HORDE_RT_GUIDE_GLSLANG}" --target-env vulkan1.2
                -DHORDE_RT_RECON_GUIDES=1 ${extra_flags}
                "-DHORDE_RT_VARIANT_INSTRUMENTATION=${instrumentation}"
                "-DHORDE_RT_VARIANT_QUALITY=${quality}"
                -DHORDE_RT_VARIANT_MATERIAL=1 -o "${raw}" "${shader_dir}/minimal.${stage}"
            # Keep generic traversal helpers and avoid inlining on mobile drivers.
            COMMAND "${HORDE_RT_GUIDE_SPIRV_OPT}"
                --eliminate-dead-functions --eliminate-local-single-block
                --eliminate-local-single-store --eliminate-local-multi-store
                --eliminate-dead-code-aggressive --simplify-instructions --if-conversion
                --ccp --eliminate-dead-branches --eliminate-dead-code-aggressive
                --cfg-cleanup --merge-blocks "${raw}" -o "${spirv}"
            COMMAND "${HORDE_RT_GUIDE_SPIRV_VAL}" --target-env vulkan1.2 "${spirv}"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${spirv}" "-DOUTPUT=${header}"
                "-DSYMBOL=${symbol}" -P "${embed_script}"
            DEPENDS "${shader_dir}/minimal.${stage}" ${shader_includes} "${embed_script}"
            VERBATIM)
        list(APPEND headers "${header}")
    endforeach()
    add_custom_target(${target_name}_reconstruction_guides DEPENDS ${headers})
    add_dependencies(${target_name} ${target_name}_reconstruction_guides)
    target_include_directories(${target_name} PRIVATE "${output_dir}")
    target_compile_definitions(${target_name} PRIVATE HORDE_RT_COMPILED_GUIDE_MODE=${mode})
    set_property(TARGET ${target_name} PROPERTY HORDE_RT_RECONSTRUCTION_SHADER_DIRECTORY "${output_dir}")
endfunction()

function(horde_rt_attach_raygen_artifacts target_name)
    target_sources(${target_name} PRIVATE ${HORDE_RT_RAYGEN_VARIANT_ARTIFACTS})
    set_source_files_properties(${HORDE_RT_RAYGEN_VARIANT_ARTIFACTS} PROPERTIES HEADER_FILE_ONLY TRUE)
endfunction()
