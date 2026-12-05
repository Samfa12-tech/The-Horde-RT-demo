cmake_minimum_required(VERSION 3.22)

if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

include(cmake/HordeRtVersion.cmake)
include(cmake/HordeRtRaygenArtifacts.cmake)
include(cmake/HordeRtRaygenPolicy.cmake)
include(cmake/HordeRtStagedPrimary.cmake)
horde_rt_validate_raygen_policy()

project(HordeLanternRT
    VERSION ${HORDE_RT_PACKAGE_VERSION}
    DESCRIPTION "Native Vulkan hardware ray tracing technology demo"
    LANGUAGES CXX
)

horde_rt_configure_raygen_artifacts("${CMAKE_CURRENT_SOURCE_DIR}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(HORDE_RT_BUILD_CAPABILITY_PROBE_EXECUTABLE "Build the standalone command line Vulkan capability probe" ON)
option(HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW "Build the Win32 diagnostic shell" ON)
option(HORDE_RT_BUILD_VULKAN_TARGETS "Build targets that require a Vulkan SDK" ON)
option(HORDE_RT_CHAPTER_MEASUREMENT "Enable the bounded chapter Shipping route in an optimized Windows development build" OFF)
option(HORDE_RT_FLASK_CANDIDATE "Explicit isolated flask application integration; RT/input acceptance pending" OFF)
option(HORDE_RT_PRIVATE_REVIVAL "Private owner game integration; requires pinned local stand/cry package, never a release admission" OFF)
option(HORDE_RT_SHIPPING17_CONTENT "Explicit 1.7 ordinary-package flask and revival admission; requires pinned local package assets" OFF)
option(HORDE_RT_WINDOWS_ACCEPTANCE "Require isolated state for an interactive Windows development acceptance package" OFF)
option(HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE "Enable the isolated private Bellwether package in Windows Release" OFF)
option(HORDE_RT_WINDOWS_BELLWETHER_RELEASE "Enable Bellwether in the ordinary Windows 1.8 package" OFF)
option(HORDE_RT_WINDOWS_PATH_TRACING "Include the opt-in Vulkan path tracing mode in the Windows game" OFF)
option(HORDE_RT_WINDOWS_TEMPORAL "Include the optional temporal reconstruction shaders for Windows validation" OFF)
option(HORDE_RT_WINDOWS_DLSS "Include NVIDIA DLSS for private Windows Vulkan validation" OFF)
option(HORDE_RT_WINDOWS_FSR "Include AMD FSR upscaling for private Windows Vulkan validation" OFF)
option(HORDE_RT_ACTOR_WORKER_EXPERIMENT "Opt-in exclusive CPU actor preparation experiment; not admitted for shipping" OFF)
option(HORDE_RT_FRAME_STAGE_PROBE "Opt-in GPU AS/dispatch/transfer observation; no shader changes" OFF)

if(HORDE_RT_WINDOWS_DLSS AND
   (NOT WIN32 OR NOT HORDE_RT_BUILD_VULKAN_TARGETS OR NOT HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW OR
    HORDE_RT_WINDOWS_BELLWETHER_RELEASE))
    message(FATAL_ERROR "Windows DLSS requires the private Windows Vulkan game build.")
endif()
if(HORDE_RT_WINDOWS_FSR AND
   (NOT WIN32 OR NOT HORDE_RT_BUILD_VULKAN_TARGETS OR NOT HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW OR
    HORDE_RT_WINDOWS_BELLWETHER_RELEASE))
    message(FATAL_ERROR "Windows FSR requires the private Windows Vulkan game build.")
endif()

if((HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE OR HORDE_RT_WINDOWS_BELLWETHER_RELEASE) AND
   (NOT WIN32 OR NOT HORDE_RT_BUILD_VULKAN_TARGETS OR NOT HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW OR
    NOT HORDE_RT_SHIPPING17_CONTENT OR HORDE_RT_WINDOWS_ACCEPTANCE OR HORDE_RT_CHAPTER_MEASUREMENT OR
    (HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE AND HORDE_RT_WINDOWS_BELLWETHER_RELEASE) OR
    HORDE_RT_ACTOR_WORKER_EXPERIMENT OR HORDE_RT_FRAME_STAGE_PROBE OR HORDE_RT_INSTRUMENTATION_OVERRIDE OR
    HORDE_RT_DIELECTRIC_QUALITY_OVERRIDE OR HORDE_RT_REGION_PAGE_PROTOTYPE_ROOT OR HORDE_RT_STAGED_PRIMARY_SHADER_DIR))
    message(FATAL_ERROR "Optimized Bellwether requires one Windows Vulkan package profile, its pinned foundation and standard Shipping/High policy.")
endif()

include(CTest)
if(WIN32 AND (BUILD_TESTING OR (HORDE_RT_BUILD_VULKAN_TARGETS AND HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW)))
    include(cmake/HordeRtWebView2.cmake)
    horde_rt_add_report_webview2("${CMAKE_CURRENT_SOURCE_DIR}")
endif()
include(cmake/HordeRtPocketAudioCore.cmake)
horde_rt_add_pocket_audio_core("${CMAKE_CURRENT_SOURCE_DIR}" "${BUILD_TESTING}")
add_library(horde_world_streaming STATIC
    src/world/streaming/RegionStreaming.cpp
    src/world/streaming/GeometryPartition.cpp)
target_include_directories(horde_world_streaming PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(BUILD_TESTING)
    add_executable(horde_rt_region_streaming_tests tests/RegionStreamingTests.cpp)
    target_link_libraries(horde_rt_region_streaming_tests PRIVATE horde_world_streaming)
    add_test(NAME horde_rt_region_streaming_tests COMMAND horde_rt_region_streaming_tests)
    set_tests_properties(horde_rt_region_streaming_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_geometry_page_table_tests tests/GeometryPageTableTests.cpp)
    target_include_directories(horde_rt_geometry_page_table_tests PRIVATE src)
    add_test(NAME horde_rt_geometry_page_table_tests COMMAND horde_rt_geometry_page_table_tests)
    set_tests_properties(horde_rt_geometry_page_table_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_geometry_partition_tests tests/GeometryPartitionTests.cpp)
    target_link_libraries(horde_rt_geometry_partition_tests PRIVATE horde_world_streaming)
    add_test(NAME horde_rt_geometry_partition_tests COMMAND horde_rt_geometry_partition_tests)
    set_tests_properties(horde_rt_geometry_partition_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_sky_attribution_launch_tests tests/WindowsSkyAttributionLaunchTests.cpp)
    target_include_directories(horde_rt_sky_attribution_launch_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_sky_attribution_launch_tests COMMAND horde_rt_sky_attribution_launch_tests)
    set_tests_properties(horde_rt_sky_attribution_launch_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_triangle_support_surface_tests tests/TriangleSupportSurfaceTests.cpp)
    target_include_directories(horde_rt_triangle_support_surface_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_triangle_support_surface_tests COMMAND horde_rt_triangle_support_surface_tests)
    add_executable(horde_rt_character_step_geometry_tests tests/CharacterStepGeometryTests.cpp)
    target_include_directories(horde_rt_character_step_geometry_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_character_step_geometry_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_character_step_geometry_tests COMMAND horde_rt_character_step_geometry_tests)
    add_executable(horde_rt_menu_ambience_tests tests/MenuAmbienceTests.cpp)
    target_include_directories(horde_rt_menu_ambience_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_menu_ambience_tests COMMAND horde_rt_menu_ambience_tests)
    add_executable(horde_rt_indoor_dust_tests tests/IndoorDustTests.cpp)
    target_include_directories(horde_rt_indoor_dust_tests PRIVATE src)
    target_compile_features(horde_rt_indoor_dust_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_indoor_dust_tests COMMAND horde_rt_indoor_dust_tests)
    add_executable(horde_rt_retirement_owner_tests tests/RetirementOwnerTests.cpp)
    target_include_directories(horde_rt_retirement_owner_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_retirement_owner_tests COMMAND horde_rt_retirement_owner_tests)

    add_executable(horde_rt_windows_benchmark_menu_owner_tests tests/WindowsBenchmarkMenuOwnerTests.cpp)
    target_include_directories(horde_rt_windows_benchmark_menu_owner_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_benchmark_menu_owner_tests COMMAND horde_rt_windows_benchmark_menu_owner_tests)
    set_tests_properties(horde_rt_windows_benchmark_menu_owner_tests PROPERTIES TIMEOUT 10)

    add_executable(horde_rt_graphics_settings_tests tests/GraphicsSettingsTests.cpp)
    target_include_directories(horde_rt_graphics_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_graphics_settings_tests COMMAND horde_rt_graphics_settings_tests)

    add_executable(horde_rt_benchmark_profile_tests tests/BenchmarkProfileTests.cpp)
    target_include_directories(horde_rt_benchmark_profile_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_benchmark_profile_tests COMMAND horde_rt_benchmark_profile_tests)
    set_tests_properties(horde_rt_benchmark_profile_tests PROPERTIES TIMEOUT 30)

    add_executable(horde_rt_entry_menu_handoff_tests tests/EntryMenuHandoffTests.cpp)
    target_include_directories(horde_rt_entry_menu_handoff_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_entry_menu_handoff_tests COMMAND horde_rt_entry_menu_handoff_tests)

    add_executable(horde_rt_foreground_pause_render_cadence_tests tests/ForegroundPauseRenderCadenceTests.cpp)
    target_include_directories(horde_rt_foreground_pause_render_cadence_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_foreground_pause_render_cadence_tests COMMAND horde_rt_foreground_pause_render_cadence_tests)

    add_executable(horde_rt_surface_presentation_policy_tests tests/SurfacePresentationPolicyTests.cpp)
    target_include_directories(horde_rt_surface_presentation_policy_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_surface_presentation_policy_tests COMMAND horde_rt_surface_presentation_policy_tests)

    add_executable(horde_rt_presentation_transform_tests tests/RtPresentationTransformTests.cpp)
    target_include_directories(horde_rt_presentation_transform_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_presentation_transform_tests COMMAND horde_rt_presentation_transform_tests)

    add_executable(horde_rt_compiled_pipeline_cache_tests tests/RtCompiledPipelineCacheTests.cpp)
    target_include_directories(horde_rt_compiled_pipeline_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_compiled_pipeline_cache_tests COMMAND horde_rt_compiled_pipeline_cache_tests)

    add_executable(horde_rt_pipeline_cache_seed_tests tests/PipelineCacheSeedTests.cpp)
    target_include_directories(horde_rt_pipeline_cache_seed_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_pipeline_cache_seed_tests COMMAND horde_rt_pipeline_cache_seed_tests)

    foreach(scale_fixture IN ITEMS horde_rt_graphics_scale_min25_tests horde_rt_graphics_scale_min33_tests horde_rt_graphics_scale_legacy50_tests)
        add_executable(${scale_fixture} tests/BenchmarkScaleAdmissionTests.cpp)
        target_include_directories(${scale_fixture} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        add_test(NAME ${scale_fixture} COMMAND ${scale_fixture})
    endforeach()
    target_compile_definitions(horde_rt_graphics_scale_min33_tests PRIVATE HORDE_RT_MIN_RENDER_SCALE_PERCENT=33)
    target_compile_definitions(horde_rt_graphics_scale_legacy50_tests PRIVATE HORDE_RT_MIN_RENDER_SCALE_PERCENT=50)

    add_executable(horde_rt_graphics_preview_tests
        tests/GraphicsPreviewTests.cpp
        src/gameplay/effects/FireEmitterState.cpp
        src/gameplay/items/HeldItemState.cpp)
    target_include_directories(horde_rt_graphics_preview_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_graphics_preview_tests COMMAND horde_rt_graphics_preview_tests)

    add_executable(horde_rt_graphics_preview_performance_tests tests/GraphicsPreviewPerformanceTests.cpp)
    target_include_directories(horde_rt_graphics_preview_performance_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_graphics_preview_performance_tests COMMAND horde_rt_graphics_preview_performance_tests)

    add_executable(horde_rt_texture_layer_subset_tests tests/RtTextureLayerSubsetTests.cpp)
    target_include_directories(horde_rt_texture_layer_subset_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_texture_layer_subset_tests COMMAND horde_rt_texture_layer_subset_tests)
    if(HORDE_RT_BUILD_VULKAN_TARGETS)
        add_test(NAME horde_rt_chapter_texture_append_payload_tests COMMAND horde_rt_texture_layer_subset_tests
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/props/runtime
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/props/source/chapter-terrain-maps-r03
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/props/runtime/bellwether-roof-v1
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/characters/runtime/kit-warden-v1)
    endif()

    add_executable(horde_rt_shaft_dressing_geometry_tests tests/ShaftDressingGeometryTests.cpp)
    target_include_directories(horde_rt_shaft_dressing_geometry_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_shaft_dressing_geometry_tests COMMAND horde_rt_shaft_dressing_geometry_tests)

    if(WIN32)
        add_executable(horde_rt_graphics_windows_persistence_tests tests/GraphicsWindowsPersistenceTests.cpp)
        target_include_directories(horde_rt_graphics_windows_persistence_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        add_test(NAME horde_rt_graphics_windows_persistence_tests COMMAND horde_rt_graphics_windows_persistence_tests)
    endif()

    add_executable(horde_rt_device_address_layout_tests tests/RtDeviceAddressLayoutTests.cpp)
    target_include_directories(horde_rt_device_address_layout_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_device_address_layout_tests COMMAND horde_rt_device_address_layout_tests)

    add_executable(horde_rt_player_primitive_contract_tests tests/PlayerPrimitiveContractTests.cpp)
    target_include_directories(horde_rt_player_primitive_contract_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_player_primitive_contract_tests COMMAND horde_rt_player_primitive_contract_tests)

    # Resolve the runner before registering any PowerShell-backed fixture.  CTest
    # records this exact executable in its generated command line.
    find_program(HORDE_RT_POWERSHELL_EXECUTABLE NAMES pwsh powershell REQUIRED)
    add_test(NAME horde_rt_third_party_notice_admission_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/ThirdPartyNoticeAdmissionTests.ps1)
    add_test(NAME horde_rt_raygen_artifact_ownership_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/RaygenArtifactOwnershipTests.ps1)
    add_test(NAME horde_rt_player_manifest_agreement_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/PlayerManifestAgreementTests.ps1)
    add_test(NAME horde_rt_player_package_inventory_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/PlayerPackageInventoryTests.ps1)
endif()

include(cmake/HordeRtSources.cmake)
include(cmake/HordeRtStrictAssetMath.cmake)
horde_rt_enable_strict_asset_math("${CMAKE_CURRENT_SOURCE_DIR}")
set(HORDE_RT_SOURCE_FILES)
foreach(source IN LISTS HORDE_RT_CORE_RELATIVE_SOURCES)
    list(APPEND HORDE_RT_SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/${source}")
endforeach()
list(FILTER HORDE_RT_SOURCE_FILES EXCLUDE REGEX "/(audio/(AmbiencePcmLoop|MusicDirector|MusicPcmStream|MusicPcmWave|MusicPcmAssetBank|MusicPlaybackSession)|reporting/(PlaytestReport|PlaytestSubmission)|gameplay/(simulation/GameSimulation(Rescue|Dialogue)?|traversal/RescueTraversal|animation/(PlayerAnimationState|PlayerIkTargets)|effects/FireEmitterState|interactions/(InteractionState|ChestRewardSequence|FinaleSequence)|items/(HeldItemState|HeldItemKinematics|HeldLightState|LanternPendulum)))\\.cpp$")

list(REMOVE_ITEM HORDE_RT_SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/world/streaming/RegionStreaming.cpp")
list(REMOVE_ITEM HORDE_RT_SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/world/streaming/GeometryPartition.cpp")
add_library(horde_gameplay_simulation STATIC
    src/audio/AmbiencePcmLoop.cpp
    src/audio/MusicDirector.cpp
    src/audio/MusicPcmStream.cpp
    src/audio/MusicPcmWave.cpp
    src/audio/MusicPcmAssetBank.cpp
    src/audio/MusicPlaybackSession.cpp
    src/reporting/PlaytestReport.cpp
    src/reporting/PlaytestSubmission.cpp
    src/reporting/BenchmarkSummarySubmission.cpp
    src/reporting/CompatibilityReport.cpp
    src/reporting/DeveloperReportSubmission.cpp
    src/gameplay/simulation/GameSimulation.cpp
    src/gameplay/effects/WaterContact.cpp
    src/gameplay/simulation/GameSimulationRescue.cpp
    src/gameplay/simulation/GameSimulationDialogue.cpp
    src/gameplay/simulation/GameSimulationCampaign.cpp
    src/gameplay/traversal/RescueTraversal.cpp
    src/gameplay/animation/PlayerAnimationState.cpp
    src/gameplay/animation/PlayerIkTargets.cpp
    src/gameplay/effects/FireEmitterState.cpp
    src/gameplay/interactions/InteractionState.cpp
    src/gameplay/interactions/ChestRewardSequence.cpp
    src/gameplay/interactions/FinaleSequence.cpp
    src/gameplay/items/LanternPendulum.cpp
    src/gameplay/items/HeldItemState.cpp
    src/gameplay/items/HeldItemKinematics.cpp
    src/gameplay/items/HeldLightState.cpp
)
target_include_directories(horde_gameplay_simulation
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_features(horde_gameplay_simulation PUBLIC cxx_std_20)
target_link_libraries(horde_gameplay_simulation PUBLIC pocket_audio_native_pcm)

find_package(Threads REQUIRED)
add_library(horde_campaign_persistence STATIC
    src/gameplay/campaign/CampaignCheckpointCodec.cpp
    src/gameplay/campaign/CampaignCheckpointStorage.cpp
    src/gameplay/campaign/CampaignSaveCoordinator.cpp
    src/gameplay/campaign/CampaignSaveWorker.cpp)
target_include_directories(horde_campaign_persistence PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(horde_campaign_persistence PUBLIC cxx_std_20)
target_link_libraries(horde_campaign_persistence PUBLIC Threads::Threads)

add_library(horde_campaign_session STATIC src/gameplay/campaign/CampaignSession.cpp
    src/gameplay/campaign/CampaignPlaySession.cpp)
target_link_libraries(horde_campaign_session PUBLIC horde_campaign_persistence horde_gameplay_simulation)

if(WIN32)
    add_library(horde_windows_campaign_ui STATIC src/platform/windows/WindowsCampaignMenu.cpp)
    target_include_directories(horde_windows_campaign_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_windows_campaign_ui PUBLIC horde_campaign_session user32 gdi32)
    if(BUILD_TESTING)
        add_executable(horde_rt_windows_campaign_menu_tests tests/WindowsCampaignMenuTests.cpp)
        target_link_libraries(horde_rt_windows_campaign_menu_tests PRIVATE horde_windows_campaign_ui)
        add_test(NAME horde_rt_windows_campaign_menu_tests COMMAND horde_rt_windows_campaign_menu_tests)
        set_tests_properties(horde_rt_windows_campaign_menu_tests PROPERTIES TIMEOUT 30)
        add_executable(horde_rt_windows_lookout_objective_panel_tests tests/WindowsLookoutObjectivePanelTests.cpp)
        target_include_directories(horde_rt_windows_lookout_objective_panel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_features(horde_rt_windows_lookout_objective_panel_tests PRIVATE cxx_std_20)
        target_link_libraries(horde_rt_windows_lookout_objective_panel_tests PRIVATE user32 gdi32)
        add_test(NAME horde_rt_windows_lookout_objective_panel_tests COMMAND horde_rt_windows_lookout_objective_panel_tests)
        set_tests_properties(horde_rt_windows_lookout_objective_panel_tests PROPERTIES TIMEOUT 30)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(horde_rt_chapter_regional_water_tests tests/ChapterRegionalWaterTests.cpp)
    target_include_directories(horde_rt_chapter_regional_water_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_chapter_regional_water_tests PRIVATE cxx_std_20)
    target_compile_definitions(horde_rt_chapter_regional_water_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_chapter_regional_water_tests COMMAND horde_rt_chapter_regional_water_tests)
    set_tests_properties(horde_rt_chapter_regional_water_tests PROPERTIES TIMEOUT 30)
    if(WIN32)
        add_executable(horde_rt_windows_benchmark_window_api_tests tests/WindowsBenchmarkWindowApiTests.cpp)
        target_include_directories(horde_rt_windows_benchmark_window_api_tests PRIVATE src)
        target_link_libraries(horde_rt_windows_benchmark_window_api_tests PRIVATE user32)
        add_test(NAME horde_rt_windows_benchmark_window_api_tests COMMAND horde_rt_windows_benchmark_window_api_tests)
    endif()
    foreach(admission IN ITEMS 0 1)
        add_executable(horde_rt_application_config_${admission}_tests tests/ApplicationSimulationConfigTests.cpp)
        target_link_libraries(horde_rt_application_config_${admission}_tests PRIVATE horde_gameplay_simulation)
        target_compile_definitions(horde_rt_application_config_${admission}_tests PRIVATE HORDE_RT_PRIVATE_REVIVAL=${admission} HORDE_RT_FLASK_CANDIDATE=${admission})
        add_test(NAME horde_rt_application_config_${admission}_tests COMMAND horde_rt_application_config_${admission}_tests)
    endforeach()
    add_executable(horde_rt_application_config_shipping17_tests tests/ApplicationSimulationConfigTests.cpp)
    target_link_libraries(horde_rt_application_config_shipping17_tests PRIVATE horde_gameplay_simulation)
    target_compile_definitions(horde_rt_application_config_shipping17_tests PRIVATE HORDE_RT_PRIVATE_REVIVAL=0 HORDE_RT_FLASK_CANDIDATE=0 HORDE_RT_SHIPPING17_CONTENT=1)
    add_test(NAME horde_rt_application_config_shipping17_tests COMMAND horde_rt_application_config_shipping17_tests)
    add_executable(horde_rt_android_campaign_load_barrier_tests tests/AndroidCampaignLoadBarrierTests.cpp)
    target_include_directories(horde_rt_android_campaign_load_barrier_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_android_campaign_load_barrier_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_android_campaign_load_barrier_tests COMMAND horde_rt_android_campaign_load_barrier_tests)
    add_executable(horde_rt_campaign_play_session_tests tests/CampaignPlaySessionTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_link_libraries(horde_rt_campaign_play_session_tests PRIVATE horde_campaign_session)
    target_include_directories(horde_rt_campaign_play_session_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_campaign_play_session_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(horde_rt_campaign_play_session_tests PRIVATE
        HORDE_RT_PLAY_SESSION_FIXTURE_BASE="${CMAKE_CURRENT_BINARY_DIR}/Testing/horde-earned-journey-$<CONFIG>")
    add_test(NAME horde_rt_campaign_play_session_tests COMMAND horde_rt_campaign_play_session_tests --produce-earned-fixture)
    add_test(NAME horde_rt_flask_confirmed_retry_tests
        COMMAND horde_rt_campaign_play_session_tests --flask-confirmed-retry)
    set_tests_properties(horde_rt_flask_confirmed_retry_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_campaign_earned_return_tests COMMAND horde_rt_campaign_play_session_tests --consume-earned-fixture)
    add_test(NAME horde_rt_campaign_earned_fixture_cleanup COMMAND horde_rt_campaign_play_session_tests --cleanup-earned-fixture)
    set_tests_properties(horde_rt_campaign_play_session_tests PROPERTIES FIXTURES_SETUP HordeEarnedEndpoint)
    set_tests_properties(horde_rt_campaign_earned_return_tests PROPERTIES FIXTURES_REQUIRED HordeEarnedEndpoint)
    set_tests_properties(horde_rt_campaign_earned_fixture_cleanup PROPERTIES FIXTURES_CLEANUP HordeEarnedEndpoint)
    set_tests_properties(horde_rt_campaign_play_session_tests horde_rt_campaign_earned_return_tests
        horde_rt_campaign_earned_fixture_cleanup PROPERTIES TIMEOUT 30)
    # Evaluated by CTest on EACH invocation (including filtered/rerun selection),
    # not at configure time. Separate runners/configurations cannot share saves.
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/PlaySessionFixture.cmake" [=[
string(RANDOM LENGTH 32 ALPHABET 0123456789abcdef _horde_earned_run)
set(ENV{HORDE_RT_EARNED_JOURNEY_RUN} "${_horde_earned_run}")
]=])
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${CMAKE_CURRENT_BINARY_DIR}/PlaySessionFixture.cmake")
    add_executable(horde_rt_campaign_session_tests tests/CampaignSessionTests.cpp
        src/scene/BellwetherShell.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_link_libraries(horde_rt_campaign_session_tests PRIVATE horde_campaign_session)
    target_include_directories(horde_rt_campaign_session_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_campaign_session_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_campaign_session_tests COMMAND horde_rt_campaign_session_tests)
    set_tests_properties(horde_rt_campaign_session_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_chapter_step_movement_tests tests/ChapterStepMovementTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_link_libraries(horde_rt_chapter_step_movement_tests PRIVATE horde_gameplay_simulation)
    target_include_directories(horde_rt_chapter_step_movement_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_chapter_step_movement_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_chapter_step_movement_tests
        COMMAND horde_rt_chapter_step_movement_tests --positive-lifecycle)
    set_tests_properties(horde_rt_chapter_step_movement_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_chapter_posture_rejection_tests
        COMMAND horde_rt_chapter_step_movement_tests --rejections)
    set_tests_properties(horde_rt_chapter_posture_rejection_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_paused_terrain_rebind_tests
        COMMAND horde_rt_chapter_step_movement_tests --paused-terrain-rebind-only)
    set_tests_properties(horde_rt_paused_terrain_rebind_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_campaign_save_worker_tests tests/CampaignSaveWorkerTests.cpp)
    target_link_libraries(horde_rt_campaign_save_worker_tests PRIVATE horde_campaign_persistence)
    add_test(NAME horde_rt_campaign_save_worker_tests COMMAND horde_rt_campaign_save_worker_tests)
    set_tests_properties(horde_rt_campaign_save_worker_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_campaign_save_coordinator_tests tests/CampaignSaveCoordinatorTests.cpp)
    target_link_libraries(horde_rt_campaign_save_coordinator_tests PRIVATE horde_campaign_persistence)
    add_test(NAME horde_rt_campaign_save_coordinator_tests COMMAND horde_rt_campaign_save_coordinator_tests)
    set_tests_properties(horde_rt_campaign_save_coordinator_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_healing_flask_tests tests/HealingFlaskTests.cpp)
    target_include_directories(horde_rt_healing_flask_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_healing_flask_tests COMMAND horde_rt_healing_flask_tests)
    set_tests_properties(horde_rt_healing_flask_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_campaign_codec_tests tests/CampaignCheckpointCodecTests.cpp)
    target_link_libraries(horde_rt_campaign_codec_tests PRIVATE horde_campaign_persistence)
    add_test(NAME horde_rt_campaign_codec_tests COMMAND horde_rt_campaign_codec_tests)
    add_executable(horde_rt_campaign_storage_tests tests/CampaignCheckpointStorageTests.cpp)
    target_link_libraries(horde_rt_campaign_storage_tests PRIVATE horde_campaign_persistence)
    add_test(NAME horde_rt_campaign_storage_tests COMMAND horde_rt_campaign_storage_tests)
    set_tests_properties(horde_rt_campaign_codec_tests horde_rt_campaign_storage_tests PROPERTIES TIMEOUT 60)
    add_executable(horde_rt_chapter_dialogue_tests tests/ChapterDialogueTests.cpp)
    target_link_libraries(horde_rt_chapter_dialogue_tests PRIVATE horde_gameplay_simulation)
    target_compile_definitions(horde_rt_chapter_dialogue_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_chapter_dialogue_tests COMMAND horde_rt_chapter_dialogue_tests)
    add_executable(horde_rt_companion_acting_tests tests/CompanionActingTests.cpp)
    target_include_directories(horde_rt_companion_acting_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_companion_acting_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_companion_acting_tests COMMAND horde_rt_companion_acting_tests)
    set_tests_properties(horde_rt_companion_acting_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_companion_locomotion_tests tests/CompanionLocomotionTests.cpp)
    target_link_libraries(horde_rt_companion_locomotion_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_companion_locomotion_tests COMMAND horde_rt_companion_locomotion_tests)
    set_tests_properties(horde_rt_companion_locomotion_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_flask_simulation_tests tests/FlaskSimulationTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_link_libraries(horde_rt_flask_simulation_tests PRIVATE horde_gameplay_simulation)
    target_include_directories(horde_rt_flask_simulation_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_flask_simulation_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_flask_simulation_tests COMMAND horde_rt_flask_simulation_tests)
    add_test(NAME horde_rt_flask_utility_owner_tests COMMAND horde_rt_flask_simulation_tests --utility)
    set_tests_properties(horde_rt_flask_utility_owner_tests PROPERTIES TIMEOUT 30)
    set_tests_properties(horde_rt_flask_simulation_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_campaign_checkpoint_tests tests/CampaignCheckpointTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_link_libraries(horde_rt_campaign_checkpoint_tests PRIVATE horde_gameplay_simulation)
    target_include_directories(horde_rt_campaign_checkpoint_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_campaign_checkpoint_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_campaign_checkpoint_tests COMMAND horde_rt_campaign_checkpoint_tests)
    set_tests_properties(horde_rt_campaign_checkpoint_tests PROPERTIES TIMEOUT 60)
    add_test(NAME horde_rt_skeleton_revival_restore_tests COMMAND horde_rt_campaign_checkpoint_tests --revival-restore)
    set_tests_properties(horde_rt_skeleton_revival_restore_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_windows_player_retry_tests tests/WindowsPlayerRetryTests.cpp)
    target_include_directories(horde_rt_windows_player_retry_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_windows_player_retry_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_windows_player_retry_tests COMMAND horde_rt_windows_player_retry_tests)
    set_tests_properties(horde_rt_windows_player_retry_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_windows_vitality_layout_tests tests/WindowsVitalityHudLayoutTests.cpp)
    target_include_directories(horde_rt_windows_vitality_layout_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_windows_vitality_layout_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_windows_vitality_layout_tests COMMAND horde_rt_windows_vitality_layout_tests)
    set_tests_properties(horde_rt_windows_vitality_layout_tests PROPERTIES TIMEOUT 10)
    add_executable(horde_rt_combat_foundation_tests tests/CombatFoundationTests.cpp)
    target_link_libraries(horde_rt_combat_foundation_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_combat_foundation_tests COMMAND horde_rt_combat_foundation_tests)
    set_tests_properties(horde_rt_combat_foundation_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_skeleton_revival_integration_tests COMMAND horde_rt_combat_foundation_tests --revival-integration)
    set_tests_properties(horde_rt_skeleton_revival_integration_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_held_item_transition_tests tests/HeldItemTransitionTests.cpp)
    target_link_libraries(horde_rt_held_item_transition_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_held_item_transition_tests COMMAND horde_rt_held_item_transition_tests)
    add_executable(horde_rt_utility_hand_return_tests tests/UtilityHandReturnTests.cpp)
    target_link_libraries(horde_rt_utility_hand_return_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_utility_hand_return_tests COMMAND horde_rt_utility_hand_return_tests)
    set_tests_properties(horde_rt_utility_hand_return_tests PROPERTIES TIMEOUT 30)

    add_executable(horde_rt_combat_timing_trace_tests tests/CombatTimingTraceTests.cpp)
    target_link_libraries(horde_rt_combat_timing_trace_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_combat_timing_trace_tests COMMAND horde_rt_combat_timing_trace_tests)

    add_executable(horde_rt_input_presentation_trace_tests tests/InputPresentationTraceTests.cpp)
    target_link_libraries(horde_rt_input_presentation_trace_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_input_presentation_trace_tests COMMAND horde_rt_input_presentation_trace_tests)

    add_executable(horde_rt_held_item_clearance_tests tests/HeldItemClearanceTests.cpp)
    target_sources(horde_rt_held_item_clearance_tests PRIVATE
        src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp
    )
    target_include_directories(horde_rt_held_item_clearance_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(horde_rt_held_item_clearance_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(horde_rt_held_item_clearance_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_held_item_clearance_tests COMMAND horde_rt_held_item_clearance_tests)

    add_executable(horde_rt_ambience_pcm_loop_tests tests/AmbiencePcmLoopTests.cpp)
    target_link_libraries(horde_rt_ambience_pcm_loop_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_ambience_pcm_loop_tests COMMAND horde_rt_ambience_pcm_loop_tests)
    set_tests_properties(horde_rt_ambience_pcm_loop_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(HORDE_RT_BUILD_VULKAN_TARGETS)
    find_package(Vulkan REQUIRED)
    message(STATUS "Vulkan SDK found: ${Vulkan_VERSION}")

    add_library(horde_rt_probe_core STATIC
        ${HORDE_RT_SOURCE_FILES}
    )
    target_compile_definitions(horde_rt_probe_core PUBLIC
        HORDE_RT_ACTOR_WORKER_EXPERIMENT=$<BOOL:${HORDE_RT_ACTOR_WORKER_EXPERIMENT}>
        HORDE_RT_FRAME_STAGE_PROBE=$<BOOL:${HORDE_RT_FRAME_STAGE_PROBE}>)

    target_include_directories(horde_rt_probe_core
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/src
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    )
    target_compile_features(horde_rt_probe_core PUBLIC cxx_std_20)
    target_link_libraries(horde_rt_probe_core PUBLIC Vulkan::Vulkan horde_gameplay_simulation horde_world_streaming)
    horde_rt_attach_raygen_artifacts(horde_rt_probe_core)
    horde_rt_apply_raygen_policy(horde_rt_probe_core Windows)
    if(WIN32 AND (HORDE_RT_WINDOWS_DLSS OR HORDE_RT_WINDOWS_FSR))
        horde_rt_attach_reconstruction_guides(horde_rt_probe_core "${PROJECT_SOURCE_DIR}" Windows)
    elseif(WIN32 AND HORDE_RT_WINDOWS_TEMPORAL)
        horde_rt_attach_reconstruction_guides(horde_rt_probe_core "${PROJECT_SOURCE_DIR}" WindowsTemporal)
    endif()
    if(WIN32 AND HORDE_RT_WINDOWS_PATH_TRACING)
        include(cmake/HordeRtPathTracing.cmake)
        horde_rt_attach_windows_path_tracing(horde_rt_probe_core)
    endif()
    include(cmake/HordeRtRegionPages.cmake)
    horde_rt_attach_private_region_pages(horde_rt_probe_core)
    set(HORDE_RT_BELLWETHER_RAY_WITNESS_ROOT "" CACHE PATH "Private Windows Debug Bellwether ray-witness shaders")
    if(NOT "${HORDE_RT_BELLWETHER_RAY_WITNESS_ROOT}" STREQUAL "")
        set(_witness "${HORDE_RT_BELLWETHER_RAY_WITNESS_ROOT}")
        if(NOT IS_ABSOLUTE "${_witness}" OR NOT EXISTS "${_witness}/furniture-ray-witness.json" OR
           NOT "${HORDE_RT_REGION_PAGE_PROTOTYPE_ROOT}" STREQUAL "" OR
           NOT "${HORDE_RT_STAGED_PRIMARY_SHADER_DIR}" STREQUAL "" OR
           HORDE_RT_INSTRUMENTATION_OVERRIDE STREQUAL "Shipping")
            message(FATAL_ERROR "Bellwether ray witness needs an isolated absolute private shader root.")
        endif()
        foreach(header RtPipelineVariantCatalog.generated.h RtRayQueryVariantCatalog.generated.h)
            if(NOT EXISTS "${_witness}/src/vulkan/raytracing/${header}")
                message(FATAL_ERROR "Generate the private Bellwether ray-witness catalogs before configuring.")
            endif()
        endforeach()
        target_include_directories(horde_rt_probe_core BEFORE PRIVATE "$<$<CONFIG:Debug>:${_witness}/src>")
        target_compile_definitions(horde_rt_probe_core PUBLIC "$<$<CONFIG:Debug>:HORDE_RT_BELLWETHER_RAY_WITNESS=1>")
    endif()
    if(NOT "${HORDE_RT_REGION_PAGE_PROTOTYPE_ROOT}" STREQUAL "" AND BUILD_TESTING)
        add_executable(horde_rt_region_page_preflight_tests tests/RtRegionPagePreflightTests.cpp)
        target_link_libraries(horde_rt_region_page_preflight_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_region_page_preflight_tests COMMAND horde_rt_region_page_preflight_tests)
        set_tests_properties(horde_rt_region_page_preflight_tests PROPERTIES TIMEOUT 10)
    endif()
    horde_rt_attach_staged_primary(horde_rt_probe_core "${CMAKE_CURRENT_SOURCE_DIR}")
    if(BUILD_TESTING)
        add_executable(horde_rt_development_world_scene_adapter_tests tests/DevelopmentWorldSceneAdapterTests.cpp)
        target_link_libraries(horde_rt_development_world_scene_adapter_tests PRIVATE horde_rt_probe_core)
        target_compile_definitions(horde_rt_development_world_scene_adapter_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME horde_rt_development_world_scene_adapter_tests COMMAND horde_rt_development_world_scene_adapter_tests)
        set_tests_properties(horde_rt_development_world_scene_adapter_tests PROPERTIES TIMEOUT 30)
        add_executable(horde_rt_present_completion_tests tests/PresentCompletionTests.cpp)
        target_include_directories(horde_rt_present_completion_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_present_completion_tests PRIVATE Vulkan::Vulkan)
        add_test(NAME horde_rt_present_completion_tests COMMAND horde_rt_present_completion_tests)
        add_executable(horde_rt_present_timing_evidence_tests tests/PresentTimingEvidenceTests.cpp)
        target_include_directories(horde_rt_present_timing_evidence_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_present_timing_evidence_tests PRIVATE Vulkan::Vulkan)
        add_test(NAME horde_rt_present_timing_evidence_tests COMMAND horde_rt_present_timing_evidence_tests)


        add_executable(horde_rt_graphics_preview_frame_adapter_tests tests/GraphicsPreviewFrameAdapterTests.cpp)
        add_executable(horde_rt_entry_menu_scene_tests tests/EntryMenuSceneTests.cpp)
        target_link_libraries(horde_rt_entry_menu_scene_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_entry_menu_scene_tests COMMAND horde_rt_entry_menu_scene_tests)
        target_link_libraries(horde_rt_graphics_preview_frame_adapter_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_graphics_preview_frame_adapter_tests COMMAND horde_rt_graphics_preview_frame_adapter_tests)
    endif()
endif()

if(HORDE_RT_BUILD_VULKAN_TARGETS AND HORDE_RT_BUILD_CAPABILITY_PROBE_EXECUTABLE)
    add_executable(horde_rt_capability_probe
        src/platform/windows/CapabilityProbeMain.cpp
        src/ui/DiagnosticOverlay.cpp
    )

    target_include_directories(horde_rt_capability_probe PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_link_libraries(horde_rt_capability_probe PRIVATE
        horde_rt_probe_core
    )

    set_target_properties(horde_rt_capability_probe PROPERTIES
        OUTPUT_NAME "horde_rt_capability_probe"
    )
endif()

if(WIN32)
    add_library(horde_windows_music STATIC src/platform/windows/WindowsMusicPlayback.cpp)
    target_include_directories(horde_windows_music PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_windows_music PUBLIC horde_gameplay_simulation PRIVATE xaudio2 ole32)
    if(BUILD_TESTING)
        # Requires a real OS audio endpoint; compile in MSVC CI, do not claim a
        # headless CTest is device/playback acceptance.
        add_executable(horde_rt_windows_music_playback_smoke tests/WindowsMusicPlaybackSmoke.cpp)
        target_link_libraries(horde_rt_windows_music_playback_smoke PRIVATE horde_windows_music)
    endif()
endif()

if(WIN32)
    set(HORDE_RT_WINDOWS_RESOURCE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/windows")
    file(MAKE_DIRECTORY "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}")
    # The game and native subtitle fixture share one versioned compatibility
    # manifest. Portable Windows tests also need it without the Vulkan target.
    configure_file(src/platform/windows/HordeLanternRT.manifest.in
        "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}/HordeLanternRT.manifest" @ONLY)
endif()

if(HORDE_RT_BUILD_VULKAN_TARGETS AND HORDE_RT_BUILD_WINDOWS_DIAGNOSTIC_WINDOW AND WIN32)
    configure_file(src/platform/windows/HordeLanternRT.rc.in
        "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}/HordeLanternRT.rc" @ONLY)

    add_executable(horde_rt_diagnostic_window WIN32
        src/platform/windows/DiagnosticWindowMain.cpp
        src/platform/windows/DiagnosticWindow.cpp
        src/platform/windows/WindowsCompassHud.cpp
        src/platform/windows/WindowsAcceptanceProfile.cpp
        src/platform/windows/WindowsGitHubReleaseUpdate.cpp
        src/platform/windows/WindowsPlaytestReport.cpp
        src/platform/windows/WindowsCompatibilityReport.cpp
        src/platform/windows/WindowsRemotePlaytestReport.cpp
        src/platform/windows/WindowsPlaytestScreenshot.cpp
        src/platform/windows/WindowsPlaytestSubmission.cpp
        src/platform/windows/WindowsPlaytestVerification.cpp
        "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}/HordeLanternRT.manifest"
        "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}/HordeLanternRT.rc"
        src/ui/DiagnosticOverlay.cpp
    )

    target_include_directories(horde_rt_diagnostic_window PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_link_libraries(horde_rt_diagnostic_window PRIVATE
        horde_windows_campaign_ui
        horde_rt_probe_core
        horde_windows_music
        horde_rt_report_webview2
        comdlg32
        comctl32
        dwmapi
        bcrypt
        ole32
        windowscodecs
        oleaut32
        shell32
        winhttp
        winmm
    )
    target_compile_definitions(horde_rt_diagnostic_window PRIVATE
        HORDE_RT_DISPLAY_VERSION="${HORDE_RT_DISPLAY_VERSION}"
        HORDE_RT_PACKAGE_VERSION="${HORDE_RT_PACKAGE_VERSION}"
        HORDE_RT_BUILD_ID="${HORDE_RT_BUILD_ID}"
        HORDE_RT_WINDOWS_TEMPORAL=$<OR:$<BOOL:${HORDE_RT_WINDOWS_TEMPORAL}>,$<BOOL:${HORDE_RT_WINDOWS_DLSS}>,$<BOOL:${HORDE_RT_WINDOWS_FSR}>>
        HORDE_RT_WINDOWS_DLSS=$<BOOL:${HORDE_RT_WINDOWS_DLSS}>
        HORDE_RT_WINDOWS_FSR=$<BOOL:${HORDE_RT_WINDOWS_FSR}>
        $<$<CONFIG:Debug>:HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}">
    )
    if(HORDE_RT_WINDOWS_DLSS)
        include(cmake/HordeRtWindowsDlss.cmake)
        horde_rt_attach_private_windows_dlss(horde_rt_diagnostic_window)
    endif()
    if(HORDE_RT_WINDOWS_FSR)
        include(cmake/HordeRtWindowsFsr.cmake)
        horde_rt_attach_private_windows_fsr(horde_rt_diagnostic_window)
    endif()
    if(HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE)
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE
            $<$<CONFIG:Release>:HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE=1>)
    endif()
    if(HORDE_RT_WINDOWS_BELLWETHER_RELEASE)
        if(NOT HORDE_RT_PACKAGE_VERSION STREQUAL "1.8.0")
            message(FATAL_ERROR "The ordinary Bellwether Windows package requires version 1.8.0.")
        endif()
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE
            $<$<CONFIG:Release>:HORDE_RT_WINDOWS_BELLWETHER_RELEASE=1>)
    endif()
    include(cmake/HordeRtReportingIdentityInputs.cmake)
    horde_rt_attach_reporting_identity(horde_rt_diagnostic_window "${CMAKE_CURRENT_SOURCE_DIR}" Windows "${CMAKE_GENERATOR_PLATFORM}")
    if(HORDE_RT_PRIVATE_REVIVAL)
        if(NOT HORDE_RT_WINDOWS_ACCEPTANCE)
            message(FATAL_ERROR "Private revival requires the isolated Windows acceptance application")
        endif()
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE HORDE_RT_PRIVATE_REVIVAL=1)
    endif()
    if(HORDE_RT_FLASK_CANDIDATE)
        if(NOT HORDE_RT_WINDOWS_ACCEPTANCE)
            message(FATAL_ERROR "Flask candidate requires the isolated Windows acceptance application")
        endif()
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE HORDE_RT_FLASK_CANDIDATE=1)
    endif()
    if(HORDE_RT_SHIPPING17_CONTENT)
        if(NOT (HORDE_RT_PACKAGE_VERSION STREQUAL "1.7.0" OR
               ((HORDE_RT_WINDOWS_BELLWETHER_CANDIDATE OR HORDE_RT_WINDOWS_BELLWETHER_RELEASE) AND
                HORDE_RT_PACKAGE_VERSION STREQUAL "1.8.0")) OR
           HORDE_RT_WINDOWS_ACCEPTANCE OR
           HORDE_RT_PRIVATE_REVIVAL OR HORDE_RT_FLASK_CANDIDATE)
            message(FATAL_ERROR "The pinned flask and revival foundation requires its ordinary or isolated package profile.")
        endif()
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE HORDE_RT_SHIPPING17_CONTENT=1)
    endif()
    if(HORDE_RT_WINDOWS_ACCEPTANCE)
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE
            HORDE_RT_WINDOWS_ACCEPTANCE=1 HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    if(HORDE_RT_CHAPTER_MEASUREMENT)
        target_compile_definitions(horde_rt_probe_core PUBLIC HORDE_RT_CHAPTER_MEASUREMENT=1)
        target_compile_definitions(horde_rt_diagnostic_window PRIVATE
            HORDE_RT_CHAPTER_MEASUREMENT=1 HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        target_sources(horde_rt_diagnostic_window PRIVATE
            src/gameplay/validation/MotionEvidenceScenario.cpp src/telemetry/MotionEvidenceLedger.cpp)
    endif()
    horde_rt_attach_raygen_artifacts(horde_rt_diagnostic_window)
    if(NOT HORDE_RT_CHAPTER_MEASUREMENT)
    target_sources(horde_rt_diagnostic_window PRIVATE
        "$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/src/gameplay/validation/MotionEvidenceScenario.cpp>"
        "$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/src/telemetry/MotionEvidenceLedger.cpp>")
    endif()

    set_target_properties(horde_rt_diagnostic_window PROPERTIES
        OUTPUT_NAME "HordeLanternRT"
    )
endif()

if(BUILD_TESTING)
    find_package(Threads REQUIRED)
    target_link_libraries(horde_rt_graphics_settings_tests PRIVATE Threads::Threads)
    target_link_libraries(horde_rt_graphics_scale_min25_tests PRIVATE Threads::Threads)
    target_link_libraries(horde_rt_graphics_scale_min33_tests PRIVATE Threads::Threads)
    target_link_libraries(horde_rt_graphics_scale_legacy50_tests PRIVATE Threads::Threads)
    add_executable(horde_rt_benchmark_summary_report_tests
        tests/BenchmarkSummaryReportTests.cpp
        src/telemetry/BenchmarkSummary.cpp
        src/reporting/BenchmarkSummaryReport.cpp
        src/reporting/PlaytestReport.cpp
        src/gameplay/ShowcaseBenchmark.cpp
        src/telemetry/RtBenchmarkEvidenceRun.cpp
        src/telemetry/RtBenchmarkEvidenceReport.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_benchmark_summary_report_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_benchmark_summary_report_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_benchmark_summary_report_tests COMMAND horde_rt_benchmark_summary_report_tests)
    if(WIN32)
        add_executable(horde_rt_windows_flask_gauge_tests tests/WindowsFlaskGaugeTests.cpp)
        target_include_directories(horde_rt_windows_flask_gauge_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_features(horde_rt_windows_flask_gauge_tests PRIVATE cxx_std_20)
        target_link_libraries(horde_rt_windows_flask_gauge_tests PRIVATE user32 gdi32)
        add_test(NAME horde_rt_windows_flask_gauge_tests COMMAND horde_rt_windows_flask_gauge_tests)
        set_tests_properties(horde_rt_windows_flask_gauge_tests PROPERTIES TIMEOUT 15)
        add_executable(horde_rt_windows_startup_gate_tests tests/WindowsStartupGateTests.cpp)
        target_include_directories(horde_rt_windows_startup_gate_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_startup_gate_tests PRIVATE user32 gdi32)
        add_test(NAME horde_rt_windows_startup_gate_tests COMMAND horde_rt_windows_startup_gate_tests)
        set_tests_properties(horde_rt_windows_startup_gate_tests PROPERTIES TIMEOUT 15)
        add_executable(horde_rt_windows_acceptance_profile_tests
            tests/WindowsAcceptanceProfileTests.cpp src/platform/windows/WindowsAcceptanceProfile.cpp)
        target_include_directories(horde_rt_windows_acceptance_profile_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        add_test(NAME horde_rt_windows_acceptance_profile_tests COMMAND horde_rt_windows_acceptance_profile_tests)
        set_tests_properties(horde_rt_windows_acceptance_profile_tests PROPERTIES TIMEOUT 15)
        # The four reporting fixtures use the same transport flags and source.
        # Compile it once for tests; production/explicit acceptance owners stay separate.
        add_library(horde_windows_report_test_transport STATIC src/platform/windows/WindowsPlaytestSubmission.cpp)
        target_include_directories(horde_windows_report_test_transport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_features(horde_windows_report_test_transport PUBLIC cxx_std_20)
        target_link_libraries(horde_windows_report_test_transport PUBLIC horde_gameplay_simulation winhttp)
        target_sources(horde_rt_benchmark_summary_report_tests PRIVATE tests/WindowsBenchmarkSummaryInteractionTests.cpp)
        target_link_libraries(horde_rt_benchmark_summary_report_tests PRIVATE horde_windows_report_test_transport bcrypt comctl32 gdiplus)
        add_test(NAME horde_rt_windows_benchmark_summary_interaction_tests
            COMMAND horde_rt_benchmark_summary_report_tests --windows-ui "${CMAKE_CURRENT_BINARY_DIR}/Testing/summary-ui-evidence")
        set_tests_properties(horde_rt_windows_benchmark_summary_interaction_tests PROPERTIES TIMEOUT 30)
    endif()
    add_executable(horde_rt_compatibility_report_tests tests/CompatibilityReportTests.cpp)
    target_include_directories(horde_rt_compatibility_report_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_compatibility_report_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_compatibility_report_tests COMMAND horde_rt_compatibility_report_tests)
    set_tests_properties(horde_rt_compatibility_report_tests PROPERTIES TIMEOUT 30)
    add_executable(horde_rt_compatibility_startup_ownership_tests tests/CompatibilityStartupOwnershipTests.cpp)
    target_include_directories(horde_rt_compatibility_startup_ownership_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_compatibility_startup_ownership_tests COMMAND horde_rt_compatibility_startup_ownership_tests)
    add_executable(horde_rt_build_identity_tests tools/build-identity/BuildIdentityTests.cpp)
    target_include_directories(horde_rt_build_identity_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_build_identity_tests COMMAND horde_rt_build_identity_tests)
    add_executable(horde_rt_staged_primary_contract_tests tests/StagedPrimaryContractTests.cpp)
    target_include_directories(horde_rt_staged_primary_contract_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_staged_primary_contract_tests COMMAND horde_rt_staged_primary_contract_tests)
    add_executable(horde_rt_lantern_benchmark_tests
        tests/LanternBenchmarkTests.cpp
        src/gameplay/ShowcaseBenchmark.cpp
        src/telemetry/RtBenchmarkEvidenceReport.cpp
        src/telemetry/RtBenchmarkEvidenceRun.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_lantern_benchmark_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_lantern_benchmark_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_lantern_benchmark_tests COMMAND horde_rt_lantern_benchmark_tests)

    add_executable(horde_rt_benchmark_evidence_report_tests
        tests/RtBenchmarkEvidenceReportTests.cpp
        src/gameplay/ShowcaseBenchmark.cpp
        src/telemetry/RtBenchmarkEvidenceReport.cpp
        src/telemetry/RtBenchmarkEvidenceRun.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_benchmark_evidence_report_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_benchmark_evidence_report_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_benchmark_evidence_report_tests COMMAND horde_rt_benchmark_evidence_report_tests)

    add_executable(horde_rt_windows_benchmark_launch_tests tests/WindowsBenchmarkLaunchTests.cpp)
    target_include_directories(horde_rt_windows_benchmark_launch_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_benchmark_launch_tests COMMAND horde_rt_windows_benchmark_launch_tests)

    add_executable(horde_rt_windows_output_resize_launch_tests tests/WindowsOutputResizeLaunchTests.cpp)
    target_include_directories(horde_rt_windows_output_resize_launch_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_output_resize_launch_tests COMMAND horde_rt_windows_output_resize_launch_tests)
    add_executable(horde_rt_windows_motion_evidence_launch_tests tests/WindowsMotionEvidenceLaunchTests.cpp)
    target_include_directories(horde_rt_windows_motion_evidence_launch_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_motion_evidence_launch_tests COMMAND horde_rt_windows_motion_evidence_launch_tests)
    add_executable(horde_rt_windows_combat_practice_launch_tests tests/WindowsCombatPracticeLaunchTests.cpp)
    target_include_directories(horde_rt_windows_combat_practice_launch_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_combat_practice_launch_tests COMMAND horde_rt_windows_combat_practice_launch_tests)
    add_test(NAME horde_rt_windows_combat_teaching_presentation_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/WindowsCombatTeachingPresentationTests.ps1)
    add_executable(horde_rt_android_motion_evidence_policy_tests tests/AndroidMotionEvidencePolicyTests.cpp)
    target_include_directories(horde_rt_android_motion_evidence_policy_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_android_motion_evidence_policy_tests COMMAND horde_rt_android_motion_evidence_policy_tests)
    add_executable(horde_rt_android_debug_request_admission_tests tests/AndroidDebugRequestAdmissionTests.cpp)
    target_include_directories(horde_rt_android_debug_request_admission_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_android_debug_request_admission_tests COMMAND horde_rt_android_debug_request_admission_tests)
    add_executable(horde_rt_motion_evidence_scenario_tests tests/MotionEvidenceScenarioTests.cpp
        src/gameplay/validation/MotionEvidenceScenario.cpp src/telemetry/MotionEvidenceLedger.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_motion_evidence_scenario_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_motion_evidence_scenario_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_motion_evidence_scenario_tests COMMAND horde_rt_motion_evidence_scenario_tests)

    if(HORDE_RT_BUILD_VULKAN_TARGETS)
        add_executable(horde_rt_world_route_foundation_tests tests/WorldRouteFoundationTests.cpp)
        target_link_libraries(horde_rt_world_route_foundation_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_world_route_foundation_tests COMMAND horde_rt_world_route_foundation_tests)
        add_executable(horde_rt_vertical_support_tests tests/VerticalSupportTests.cpp)
        target_link_libraries(horde_rt_vertical_support_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_vertical_support_tests COMMAND horde_rt_vertical_support_tests)
        add_executable(horde_rt_held_item_vertical_support_rig_tests tests/HeldItemVerticalSupportRigTests.cpp)
        target_link_libraries(horde_rt_held_item_vertical_support_rig_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_held_item_vertical_support_rig_tests
            COMMAND horde_rt_held_item_vertical_support_rig_tests ${CMAKE_CURRENT_SOURCE_DIR})

        add_executable(horde_rt_player_directional_rig_tests tests/PlayerDirectionalRigTests.cpp)
        target_link_libraries(horde_rt_player_directional_rig_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_player_directional_rig_tests
            COMMAND horde_rt_player_directional_rig_tests ${CMAKE_CURRENT_SOURCE_DIR})
        add_executable(horde_rt_player_dodge_rig_tests tests/PlayerDodgeRigTests.cpp)
        target_link_libraries(horde_rt_player_dodge_rig_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_player_dodge_rig_tests COMMAND horde_rt_player_dodge_rig_tests ${CMAKE_CURRENT_SOURCE_DIR})
        add_executable(horde_rt_player_dodge_lifecycle_tests tests/PlayerDodgeLifecycleTests.cpp)
        target_link_libraries(horde_rt_player_dodge_lifecycle_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_player_dodge_lifecycle_tests COMMAND horde_rt_player_dodge_lifecycle_tests ${CMAKE_CURRENT_SOURCE_DIR})
        add_executable(horde_rt_player_crouch_rig_tests tests/PlayerCrouchRigTests.cpp)
        target_link_libraries(horde_rt_player_crouch_rig_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_player_crouch_rig_tests COMMAND horde_rt_player_crouch_rig_tests ${CMAKE_CURRENT_SOURCE_DIR})

        add_executable(horde_rt_player_utility_binding_tests tests/PlayerUtilityBindingTests.cpp)
        target_include_directories(horde_rt_player_utility_binding_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
        target_link_libraries(horde_rt_player_utility_binding_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_player_utility_binding_tests
            COMMAND horde_rt_player_utility_binding_tests ${CMAKE_CURRENT_SOURCE_DIR})
        set_tests_properties(horde_rt_player_utility_binding_tests PROPERTIES TIMEOUT 30)

        add_executable(horde_rt_final_held_torch_clearance_tests tests/FinalHeldTorchClearanceTests.cpp)
        target_link_libraries(horde_rt_final_held_torch_clearance_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_final_held_torch_clearance_tests
            COMMAND horde_rt_final_held_torch_clearance_tests ${CMAKE_CURRENT_SOURCE_DIR})
    endif()

    add_executable(horde_rt_benchmark_evidence_run_tests
        tests/RtBenchmarkEvidenceRunTests.cpp
        src/telemetry/RtBenchmarkEvidenceRun.cpp
        src/telemetry/RtBenchmarkEvidenceReport.cpp
        src/telemetry/RtPerformanceEvidence.cpp
        src/gameplay/ShowcaseBenchmark.cpp)
    target_include_directories(horde_rt_benchmark_evidence_run_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_benchmark_evidence_run_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_benchmark_evidence_run_tests COMMAND horde_rt_benchmark_evidence_run_tests)

    add_executable(horde_rt_evidence_publication_tests
        tests/RtEvidencePublicationTests.cpp
        src/telemetry/RtEvidencePublication.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_evidence_publication_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_evidence_publication_tests COMMAND horde_rt_evidence_publication_tests)

    add_executable(horde_rt_ray_tracing_requirements_tests
        tests/RayTracingRequirementsTests.cpp
        src/vulkan/raytracing/RayTracingRequirements.cpp)
    target_include_directories(horde_rt_ray_tracing_requirements_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_ray_tracing_requirements_tests
        COMMAND horde_rt_ray_tracing_requirements_tests)

    add_executable(horde_rt_performance_evidence_tests
        tests/RtPerformanceEvidenceTests.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_performance_evidence_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_performance_evidence_tests PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_performance_evidence_tests
        COMMAND horde_rt_performance_evidence_tests)

    add_executable(horde_rt_scene_record_observation_tests
        tests/RtSceneRecordObservationTests.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_include_directories(horde_rt_scene_record_observation_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_scene_record_observation_tests
        COMMAND horde_rt_scene_record_observation_tests)

    add_executable(horde_rt_pipeline_variants_tests
        tests/RtPipelineVariantsTests.cpp
        src/vulkan/raytracing/RtPipelineVariants.cpp)
    target_include_directories(horde_rt_pipeline_variants_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_pipeline_variants_tests PRIVATE
        HORDE_RT_SELECTED_INSTRUMENTATION=0 HORDE_RT_SELECTED_DIELECTRIC_QUALITY=0)
    add_test(NAME horde_rt_pipeline_variants_tests COMMAND horde_rt_pipeline_variants_tests)

    add_executable(horde_rt_pipeline_variant_provider_tests
        tests/RtPipelineVariantProviderTests.cpp
        src/vulkan/raytracing/RtPipelineVariants.cpp)
    target_include_directories(horde_rt_pipeline_variant_provider_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_pipeline_variant_provider_tests PRIVATE
        HORDE_RT_SELECTED_INSTRUMENTATION=0 HORDE_RT_SELECTED_DIELECTRIC_QUALITY=0)
    horde_rt_attach_raygen_artifacts(horde_rt_pipeline_variant_provider_tests)
    add_test(NAME horde_rt_pipeline_variant_provider_tests COMMAND horde_rt_pipeline_variant_provider_tests)

    add_executable(horde_rt_pipeline_bundle_contracts_tests
        tests/RtPipelineBundleContractsTests.cpp
        src/vulkan/raytracing/RtPipelineBundleContracts.cpp
        src/vulkan/raytracing/RtPipelineVariants.cpp)
    target_include_directories(horde_rt_pipeline_bundle_contracts_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_pipeline_bundle_contracts_tests PRIVATE
        HORDE_RT_SELECTED_INSTRUMENTATION=0 HORDE_RT_SELECTED_DIELECTRIC_QUALITY=0)
    horde_rt_attach_raygen_artifacts(horde_rt_pipeline_bundle_contracts_tests)
    if(WIN32 AND (HORDE_RT_WINDOWS_DLSS OR HORDE_RT_WINDOWS_FSR))
        horde_rt_attach_reconstruction_guides(horde_rt_pipeline_bundle_contracts_tests "${PROJECT_SOURCE_DIR}" Windows 0 0)
    elseif(WIN32 AND HORDE_RT_WINDOWS_TEMPORAL)
        horde_rt_attach_reconstruction_guides(horde_rt_pipeline_bundle_contracts_tests "${PROJECT_SOURCE_DIR}" WindowsTemporal 0 0)
    endif()
    if(WIN32 AND HORDE_RT_WINDOWS_PATH_TRACING AND TARGET horde_rt_windows_path_trace_shader)
        horde_rt_attach_windows_path_tracing(horde_rt_pipeline_bundle_contracts_tests)
    endif()
    add_test(NAME horde_rt_pipeline_bundle_contracts_tests COMMAND horde_rt_pipeline_bundle_contracts_tests)

    function(horde_rt_add_pipeline_variant_fixture target_name instrumentation quality opaque_hash generic_hash required_key)
        set(provider_target "horde_rtpv_${instrumentation}_${quality}_obj")
        add_library(${provider_target} OBJECT src/vulkan/raytracing/RtPipelineVariantProvider.cpp)
        target_include_directories(${provider_target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_definitions(${provider_target} PRIVATE
            HORDE_RT_SELECTED_INSTRUMENTATION=${instrumentation}
            HORDE_RT_SELECTED_DIELECTRIC_QUALITY=${quality})
        horde_rt_attach_raygen_artifacts(${provider_target})
        add_executable(${target_name}
            tests/RtPipelineVariantFixture.cpp
            src/vulkan/raytracing/RtPipelineBundleContracts.cpp
            src/vulkan/raytracing/RtPipelineVariants.cpp
            $<TARGET_OBJECTS:${provider_target}>)
        target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        add_test(NAME ${target_name} COMMAND ${target_name})
        add_test(NAME ${target_name}_evidence
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtPipelineVariantFixtureEvidence.ps1
                -Fixture $<TARGET_FILE:${target_name}> -ProviderObject $<TARGET_OBJECTS:${provider_target}>
                -OpaqueSha256 ${opaque_hash} -GenericSha256 ${generic_hash}
                -RequiredKey ${required_key})
    endfunction()

    function(horde_rt_catalog_spirv_sha256 variant_key output_variable)
        file(READ "${CMAKE_CURRENT_SOURCE_DIR}/tools/raygen-variant-catalog.json" catalog_text)
        string(JSON variant_count ERROR_VARIABLE catalog_error LENGTH "${catalog_text}" variants)
        if(NOT catalog_error STREQUAL "NOTFOUND")
            message(FATAL_ERROR "Frozen RT catalog JSON is malformed: ${catalog_error}")
        endif()
        math(EXPR last_variant_index "${variant_count} - 1")
        set(match_count 0)
        set(found_hash "")
        foreach(index RANGE 0 ${last_variant_index})
            string(JSON row_key ERROR_VARIABLE row_error GET "${catalog_text}" variants ${index} key)
            if(NOT row_error STREQUAL "NOTFOUND")
                message(FATAL_ERROR "Frozen RT catalog row is malformed: ${row_error}")
            endif()
            if(row_key STREQUAL variant_key)
                math(EXPR match_count "${match_count} + 1")
                string(JSON row_hash ERROR_VARIABLE hash_error GET "${catalog_text}" variants ${index} spirvSha256)
                string(LENGTH "${row_hash}" row_hash_length)
                if(NOT hash_error STREQUAL "NOTFOUND" OR
                   NOT row_hash_length EQUAL 64 OR
                   NOT row_hash MATCHES "^[0-9a-f]+$")
                    message(FATAL_ERROR "Frozen RT catalog hash is malformed: ${variant_key}")
                endif()
                set(found_hash "${row_hash}")
            endif()
        endforeach()
        if(match_count EQUAL 0)
            message(FATAL_ERROR "Frozen RT catalog key is missing: ${variant_key}")
        endif()
        if(match_count GREATER 1)
            message(FATAL_ERROR "Frozen RT catalog key is duplicated: ${variant_key}")
        endif()
        set(${output_variable} "${found_hash}" PARENT_SCOPE)
    endfunction()

    horde_rt_catalog_spirv_sha256(shipping_mobile_opaque_fast shipping_mobile_opaque_hash)
    horde_rt_catalog_spirv_sha256(shipping_mobile_generic_dielectric shipping_mobile_generic_hash)
    horde_rt_catalog_spirv_sha256(shipping_high_opaque_fast shipping_high_opaque_hash)
    horde_rt_catalog_spirv_sha256(shipping_high_generic_dielectric shipping_high_generic_hash)
    horde_rt_catalog_spirv_sha256(diagnostic_mobile_opaque_fast diagnostic_mobile_opaque_hash)
    horde_rt_catalog_spirv_sha256(diagnostic_mobile_generic_dielectric diagnostic_mobile_generic_hash)
    horde_rt_catalog_spirv_sha256(diagnostic_high_opaque_fast diagnostic_high_opaque_hash)
    horde_rt_catalog_spirv_sha256(diagnostic_high_generic_dielectric diagnostic_high_generic_hash)

    horde_rt_add_pipeline_variant_fixture(horde_rt_provider_shipping_mobile_fixture 0 0
        ${shipping_mobile_opaque_hash}
        ${shipping_mobile_generic_hash}
        shipping_mobile_opaque_fast)
    horde_rt_add_pipeline_variant_fixture(horde_rt_provider_shipping_high_fixture 0 1
        ${shipping_high_opaque_hash}
        ${shipping_high_generic_hash}
        shipping_high_opaque_fast)
    horde_rt_add_pipeline_variant_fixture(horde_rt_provider_diagnostic_mobile_fixture 1 0
        ${diagnostic_mobile_opaque_hash}
        ${diagnostic_mobile_generic_hash}
        diagnostic_mobile_opaque_fast)
    horde_rt_add_pipeline_variant_fixture(horde_rt_provider_diagnostic_high_fixture 1 1
        ${diagnostic_high_opaque_hash}
        ${diagnostic_high_generic_hash}
        diagnostic_high_opaque_fast)

    # These consumers use the same Shipping/Mobile policy as the existing
    # fixture object. Reuse that compile; each other policy still has its own
    # compiler-produced object and independent containment evidence.
    target_sources(horde_rt_pipeline_variant_provider_tests PRIVATE
        $<TARGET_OBJECTS:horde_rtpv_0_0_obj>)
    target_sources(horde_rt_pipeline_bundle_contracts_tests PRIVATE
        $<TARGET_OBJECTS:horde_rtpv_0_0_obj>)

    add_executable(horde_rt_github_release_updater_tests
        tests/GitHubReleaseUpdaterTests.cpp
        src/update/GitHubReleaseUpdater.cpp
    )
    target_include_directories(horde_rt_github_release_updater_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_github_release_updater_tests COMMAND horde_rt_github_release_updater_tests)

    add_executable(horde_rt_version_contract_tests tests/VersionContractTests.cpp)
    target_compile_definitions(horde_rt_version_contract_tests PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        HORDE_RT_EXPECTED_VERSION="${HORDE_RT_PACKAGE_VERSION}"
        HORDE_RT_EXPECTED_ANDROID_VERSION_CODE=${HORDE_RT_ANDROID_VERSION_CODE}
    )
    add_test(NAME horde_rt_version_contract_tests COMMAND horde_rt_version_contract_tests)

    add_executable(horde_rt_version_contract_incremental_configure_tests
        tests/VersionContractIncrementalConfigureTests.cpp)
    target_compile_definitions(horde_rt_version_contract_incremental_configure_tests PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    add_test(NAME horde_rt_version_contract_incremental_configure_tests
        COMMAND horde_rt_version_contract_incremental_configure_tests "${CMAKE_COMMAND}")
    set_tests_properties(horde_rt_version_contract_incremental_configure_tests PROPERTIES TIMEOUT 120)

    add_executable(horde_rt_dielectric_math_tests tests/DielectricMathTests.cpp)
    target_include_directories(horde_rt_dielectric_math_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_dielectric_math_tests COMMAND horde_rt_dielectric_math_tests)

    add_executable(horde_rt_opaque_segment_coverage_tests tests/OpaqueSegmentCoverageTests.cpp)
    target_include_directories(horde_rt_opaque_segment_coverage_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_opaque_segment_coverage_tests PRIVATE cxx_std_20)
    add_test(NAME horde_rt_opaque_segment_coverage_tests COMMAND horde_rt_opaque_segment_coverage_tests)
    set_tests_properties(horde_rt_opaque_segment_coverage_tests PROPERTIES TIMEOUT 10)

    add_executable(horde_rt_skinned_node_pose_batch_tests
        tests/SkinnedNodePoseBatchTests.cpp
        src/scene/assets/SkinnedMeshAsset.cpp)
    target_include_directories(horde_rt_skinned_node_pose_batch_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(horde_rt_skinned_node_pose_batch_tests PRIVATE cxx_std_20)
    target_compile_definitions(horde_rt_skinned_node_pose_batch_tests PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_skinned_node_pose_batch_tests
        COMMAND horde_rt_skinned_node_pose_batch_tests)
    set_tests_properties(horde_rt_skinned_node_pose_batch_tests PROPERTIES TIMEOUT 30)

    add_executable(horde_rt_player_animation_tests
        tests/PlayerAnimationTests.cpp
        src/telemetry/RtPerformanceEvidence.cpp
        src/scene/assets/SkinnedMeshAsset.cpp
        src/vulkan/raytracing/PlayerRenderSlot.cpp
    )
    target_include_directories(horde_rt_player_animation_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_player_animation_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_player_animation_tests COMMAND horde_rt_player_animation_tests)

    add_executable(horde_rt_player_dodge_presentation_tests tests/PlayerDodgePresentationTests.cpp)
    target_include_directories(horde_rt_player_dodge_presentation_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_player_dodge_presentation_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_player_dodge_presentation_tests COMMAND horde_rt_player_dodge_presentation_tests)

    add_executable(horde_rt_fire_emitter_tests
        tests/FireEmitterTests.cpp
        src/vulkan/raytracing/FireEmitterBuffer.cpp
    )
    target_include_directories(horde_rt_fire_emitter_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_fire_emitter_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_fire_emitter_tests COMMAND horde_rt_fire_emitter_tests)

    add_executable(horde_rt_held_item_socket_tests tests/HeldItemSocketTests.cpp)
    target_include_directories(horde_rt_held_item_socket_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    )
    target_sources(horde_rt_held_item_socket_tests PRIVATE
        src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp
        src/scene/assets/SkinnedMeshAsset.cpp
        src/telemetry/RtPerformanceEvidence.cpp
        src/vulkan/raytracing/HeldItemRenderSlot.cpp
        src/vulkan/raytracing/PlayerRenderSlot.cpp
        src/vulkan/raytracing/RtStaticMeshSlot.cpp
    )
    target_link_libraries(horde_rt_held_item_socket_tests PRIVATE horde_gameplay_simulation)
    target_compile_definitions(horde_rt_held_item_socket_tests PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    add_test(NAME horde_rt_held_item_socket_tests COMMAND horde_rt_held_item_socket_tests)
    add_test(NAME horde_rt_skeleton_render_pose_contracts
        COMMAND horde_rt_held_item_socket_tests --skeleton-render-pose-contracts)
    add_test(NAME horde_rt_combat_sword_authority_agreement
        COMMAND horde_rt_held_item_socket_tests --combat-sword-authority-agreement)
    set_tests_properties(horde_rt_combat_sword_authority_agreement PROPERTIES TIMEOUT 30)

    # Explicit investigation target: reuse the production socket-fixture dependencies.
    # It is excluded from ordinary builds/tests; direct invocation caps mesh queries at24.
    add_executable(horde_rt_sword_target_contact_region_witness EXCLUDE_FROM_ALL
        tests/SwordTargetContactRegionWitnessTests.cpp)
    get_target_property(contact_region_fixture_sources horde_rt_held_item_socket_tests SOURCES)
    list(REMOVE_ITEM contact_region_fixture_sources tests/HeldItemSocketTests.cpp)
    target_sources(horde_rt_sword_target_contact_region_witness PRIVATE ${contact_region_fixture_sources})
    target_include_directories(horde_rt_sword_target_contact_region_witness PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_link_libraries(horde_rt_sword_target_contact_region_witness PRIVATE horde_gameplay_simulation)
    target_compile_definitions(horde_rt_sword_target_contact_region_witness PRIVATE
        HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(horde_rt_development_static_asset_tests tests/DevelopmentStaticAssetTests.cpp)
    target_include_directories(horde_rt_development_static_asset_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_development_static_asset_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_development_static_asset_tests COMMAND horde_rt_development_static_asset_tests)

    add_executable(horde_rt_scene_abi_tests tests/RtSceneAbiTests.cpp)
    target_include_directories(horde_rt_scene_abi_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_sources(horde_rt_scene_abi_tests PRIVATE
        src/vulkan/raytracing/RtStaticMeshSlot.cpp
        src/vulkan/raytracing/RtTextureArrays.cpp
    )
    add_test(NAME horde_rt_scene_abi_tests COMMAND horde_rt_scene_abi_tests)

    add_executable(horde_rt_tomb_wall_recess_tests tests/TombWallRecessTests.cpp)
    target_include_directories(horde_rt_tomb_wall_recess_tests PRIVATE src)
    add_test(NAME horde_rt_tomb_wall_recess_tests COMMAND horde_rt_tomb_wall_recess_tests)

    add_executable(horde_rt_tomb_dressing_tests tests/TombDressingTests.cpp
        src/scene/TombDressing.cpp src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp src/vulkan/raytracing/RtStaticMeshSlot.cpp)
    target_include_directories(horde_rt_tomb_dressing_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_tomb_dressing_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_tomb_dressing_tests COMMAND horde_rt_tomb_dressing_tests)

    add_executable(horde_rt_world_surface_range_tests tests/WorldSurfaceRangeTests.cpp)
    target_include_directories(horde_rt_world_surface_range_tests PRIVATE src)
    add_test(NAME horde_rt_world_surface_range_tests COMMAND horde_rt_world_surface_range_tests)

    add_executable(horde_rt_graveyard_dressing_tests tests/GraveyardDressingTests.cpp
        src/scene/GraveyardDressing.cpp src/scene/TombDressing.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_graveyard_dressing_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_graveyard_dressing_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_graveyard_dressing_tests COMMAND horde_rt_graveyard_dressing_tests)

    add_executable(horde_rt_forest_understory_tests tests/ForestUnderstoryTests.cpp
        src/scene/ForestUnderstory.cpp src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_forest_understory_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_forest_understory_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_forest_understory_tests COMMAND horde_rt_forest_understory_tests)

    add_executable(horde_rt_forest_rock_dressing_tests tests/ForestRockDressingTests.cpp src/scene/ForestRockDressing.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_forest_rock_dressing_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_forest_rock_dressing_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_forest_rock_dressing_tests COMMAND horde_rt_forest_rock_dressing_tests)

    add_executable(horde_rt_forest_deadwood_tests tests/ForestDeadwoodTests.cpp src/scene/ForestDeadwood.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_forest_deadwood_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_forest_deadwood_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_forest_deadwood_tests COMMAND horde_rt_forest_deadwood_tests)

    add_executable(horde_rt_bellwether_shell_tests tests/BellwetherShellTests.cpp
        src/scene/BellwetherShell.cpp src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp src/scene/assets/StaticMeshAsset.cpp
        src/scene/assets/GltfDocument.cpp)
    target_include_directories(horde_rt_bellwether_shell_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_bellwether_shell_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_bellwether_shell_tests COMMAND horde_rt_bellwether_shell_tests)

    add_executable(horde_rt_bellwether_ground_surface_tests tests/BellwetherGroundSurfaceTests.cpp
        src/scene/BellwetherShell.cpp src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp src/scene/assets/StaticMeshAsset.cpp
        src/scene/assets/GltfDocument.cpp)
    target_include_directories(horde_rt_bellwether_ground_surface_tests PRIVATE src third_party)
    target_compile_definitions(horde_rt_bellwether_ground_surface_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_bellwether_ground_surface_tests COMMAND horde_rt_bellwether_ground_surface_tests)

    add_executable(horde_rt_forest_dressing_tests
        tests/ForestDressingTests.cpp src/scene/ForestDressing.cpp src/scene/ForestSurroundings.cpp src/scene/ForestUnderstory.cpp src/scene/ForestRockDressing.cpp src/scene/ForestDeadwood.cpp src/scene/ForestRoadClue.cpp src/scene/BellwetherShell.cpp src/scene/TombDressing.cpp src/scene/GraveyardDressing.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp
        src/vulkan/raytracing/RtStaticMeshSlot.cpp)
    target_include_directories(horde_rt_forest_dressing_tests PRIVATE src third_party)
    target_link_libraries(horde_rt_forest_dressing_tests PRIVATE horde_gameplay_simulation horde_campaign_persistence)
    target_compile_definitions(horde_rt_forest_dressing_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_forest_dressing_tests COMMAND horde_rt_forest_dressing_tests)
    add_test(NAME horde_rt_flask_rest_basin_tests COMMAND horde_rt_forest_dressing_tests --flask-basins)
    add_test(NAME horde_rt_bellwether_hearth_rest_tests COMMAND horde_rt_forest_dressing_tests --bellwether-hearth-rest)
    set_tests_properties(horde_rt_flask_rest_basin_tests PROPERTIES TIMEOUT 90)
    add_test(NAME horde_rt_f01_north_grove_tests COMMAND horde_rt_forest_dressing_tests --f01-north68)
    set_tests_properties(horde_rt_f01_north_grove_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_forest_surroundings_native_tests COMMAND horde_rt_forest_dressing_tests --surroundings480)
    add_test(NAME horde_rt_bellwether_benchmark_track_tests COMMAND horde_rt_forest_dressing_tests --bellwether-benchmark-track)
    set_tests_properties(horde_rt_bellwether_benchmark_track_tests PROPERTIES TIMEOUT 360)
    set_tests_properties(horde_rt_forest_surroundings_native_tests PROPERTIES TIMEOUT 360)
    add_test(NAME horde_rt_forest_containment_tests COMMAND horde_rt_forest_dressing_tests --containment)
    set_tests_properties(horde_rt_forest_containment_tests PROPERTIES TIMEOUT 180)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME horde_rt_forest_surroundings_source_tests COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ForestSurroundingsSourceTests.py)
    set_tests_properties(horde_rt_forest_surroundings_source_tests PROPERTIES TIMEOUT 60)
    add_test(NAME horde_rt_forest_runtime_roster_tests COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ForestRuntimeRosterTests.py)
    add_test(NAME horde_rt_forest_texture_source_tests COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ForestTextureSourceTests.py)
    add_test(NAME horde_rt_forest_placement_source_tests COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/build-forest-placement-contract.py)
    add_test(NAME horde_rt_forest_root_placement_tests COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/fit-forest-root-placements.py)

    add_executable(horde_rt_static_gltf_asset_tests tests/StaticGltfAssetTests.cpp)
    target_include_directories(horde_rt_static_gltf_asset_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    )
    target_sources(horde_rt_static_gltf_asset_tests PRIVATE
        src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp
        src/vulkan/raytracing/RtStaticMeshSlot.cpp
    )
    target_compile_definitions(horde_rt_static_gltf_asset_tests PRIVATE
        HORDE_RT_STATIC_GLTF_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/static-gltf"
        HORDE_RT_DIELECTRIC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/models/props/runtime/dielectric-fixture"
        HORDE_RT_TOMB_DRESSING_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets/models/world/runtime/tomb-dressing-v01"
    )
    add_test(NAME horde_rt_static_gltf_asset_tests COMMAND horde_rt_static_gltf_asset_tests)
    add_test(NAME horde_rt_static_gltf_intake_missing_argument_tests
        COMMAND horde_rt_static_gltf_asset_tests --inspect-candidate missing.glb)
    add_test(NAME horde_rt_static_gltf_intake_unknown_argument_tests
        COMMAND horde_rt_static_gltf_asset_tests --unknown-intake)
    set_tests_properties(horde_rt_static_gltf_intake_missing_argument_tests
        horde_rt_static_gltf_intake_unknown_argument_tests PROPERTIES WILL_FAIL TRUE)

    add_executable(horde_rt_production_prop_asset_tests tests/ProductionPropAssetTests.cpp)
    target_include_directories(horde_rt_production_prop_asset_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    )
    target_sources(horde_rt_production_prop_asset_tests PRIVATE
        src/scene/assets/AssetManifest.cpp
        src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp
        src/scene/assets/StaticMeshAsset.cpp
    )
    target_compile_definitions(horde_rt_production_prop_asset_tests PRIVATE
        HORDE_RT_PRODUCTION_PROP_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets/models/props/runtime"
    )
    target_link_libraries(horde_rt_production_prop_asset_tests PRIVATE
        horde_gameplay_simulation
    )
    add_test(NAME horde_rt_production_prop_asset_tests COMMAND horde_rt_production_prop_asset_tests)

    add_executable(horde_rt_static_collapse_asset_tests tests/StaticCollapseAssetTests.cpp)
    target_include_directories(horde_rt_static_collapse_asset_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_sources(horde_rt_static_collapse_asset_tests PRIVATE
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp
        src/vulkan/raytracing/RtStaticMeshSlot.cpp)
    target_compile_definitions(horde_rt_static_collapse_asset_tests PRIVATE
        HORDE_RT_SOURCE_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    add_test(NAME horde_rt_static_collapse_asset_tests COMMAND horde_rt_static_collapse_asset_tests)

    if(WIN32)
        find_program(HORDE_RT_PWSH_EXECUTABLE NAMES pwsh)
        find_program(HORDE_RT_WINDOWS_POWERSHELL_EXECUTABLE NAMES powershell.exe powershell)
        if(HORDE_RT_PWSH_EXECUTABLE)
            add_test(NAME horde_rt_validation_storage_tests
                COMMAND ${HORDE_RT_PWSH_EXECUTABLE} -NoProfile -File
                    ${CMAKE_CURRENT_SOURCE_DIR}/tools/tests/Test-ValidationStorage.ps1)
        endif()
        add_test(NAME horde_rt_scene_abi_generator_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtSceneAbiGeneratorTests.ps1)
        add_test(NAME horde_rt_raygen_compiler_strategy_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RaygenCompilerStrategyTests.ps1)
        add_test(NAME horde_rt_raygen_variant_manifest_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RaygenVariantManifestTests.ps1)
        add_test(NAME horde_rt_raygen_variant_artifact_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RaygenVariantArtifactTests.ps1)
        add_test(NAME horde_rt_rayquery_compute_shader_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/ValidateRayQueryComputeShader.ps1)
        # The validator owns a unique external temp directory and cleans it up.
        # In-repository presets must not stage compiler output inside the checkout.
        set_tests_properties(horde_rt_rayquery_compute_shader_tests PROPERTIES TIMEOUT 180)
        add_test(NAME horde_rt_pipeline_policy_fence_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtPipelinePolicyFenceTests.ps1
                -CmakeExecutable ${CMAKE_COMMAND})
        add_test(NAME horde_rt_benchmark_scale_policy_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/BenchmarkScalePolicyTests.ps1
                -CmakeExecutable ${CMAKE_COMMAND})
        add_test(NAME horde_rt_windows_glass_graphics_contract_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/WindowsGlassGraphicsContracts.ps1)
        add_test(NAME horde_rt_windows_benchmark_summary_review_contract_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/WindowsBenchmarkSummaryReviewContracts.ps1)
        add_test(NAME horde_rt_capture_readback_bound_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/CaptureReadbackBoundSourceTests.ps1)
        add_test(NAME horde_rt_pipeline_policy_execution_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtPipelinePolicyExecutionTests.ps1
                -CmakeExecutable ${CMAKE_COMMAND}
                -GradleExecutable ${CMAKE_CURRENT_SOURCE_DIR}/android/gradlew.bat)
        # Byte-provenance admission only: no Vulkan/device is needed here.
        add_test(NAME horde_rt_android_staged_admission_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/tests/Test-AndroidStagedPrimaryAdmission.ps1)
        set_tests_properties(
            horde_rt_pipeline_policy_fence_tests
            horde_rt_pipeline_policy_execution_tests
            PROPERTIES TIMEOUT 300)
        add_test(NAME horde_rt_static_texture_array_tool_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/StaticTextureArrayToolTests.ps1)
        add_test(NAME horde_rt_static_preparation_lod_policy_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/StaticAssetPreparationPolicyTests.ps1 -Mode LodBudget)
        add_test(NAME horde_rt_static_preparation_skip_policy_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/StaticAssetPreparationPolicyTests.ps1 -Mode UnsafeSkip)
        add_test(NAME horde_rt_static_preparation_colliding_lod_policy_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/StaticAssetPreparationPolicyTests.ps1 -Mode CollidingLod)
        add_test(NAME horde_rt_dielectric_topology_tool_tests
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/DielectricTopologyToolTests.ps1)
        set(HORDE_RT_VERSION_CONTRACT_POWERSHELL_EXECUTABLE "${HORDE_RT_POWERSHELL_EXECUTABLE}")
        if(HORDE_RT_PWSH_EXECUTABLE)
            set(HORDE_RT_VERSION_CONTRACT_POWERSHELL_EXECUTABLE "${HORDE_RT_PWSH_EXECUTABLE}")
        endif()
        add_test(NAME horde_rt_version_contract_powershell_tests
            COMMAND ${HORDE_RT_VERSION_CONTRACT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/VersionContractPowerShellTests.ps1)
        add_test(NAME horde_rt_github_release_preflight_tests
            COMMAND ${HORDE_RT_VERSION_CONTRACT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/GitHubReleasePreflightTests.ps1)
        if(HORDE_RT_PWSH_EXECUTABLE AND HORDE_RT_WINDOWS_POWERSHELL_EXECUTABLE)
            add_test(NAME horde_rt_version_contract_windows_powershell_tests
                COMMAND ${HORDE_RT_WINDOWS_POWERSHELL_EXECUTABLE} -NoProfile -File
                    ${CMAKE_CURRENT_SOURCE_DIR}/tests/VersionContractPowerShellTests.ps1)
        endif()
        set_tests_properties(
            horde_rt_scene_abi_generator_tests
            horde_rt_static_texture_array_tool_tests
            horde_rt_static_preparation_lod_policy_tests
            horde_rt_static_preparation_skip_policy_tests
            horde_rt_static_preparation_colliding_lod_policy_tests
            horde_rt_dielectric_topology_tool_tests
            horde_rt_version_contract_powershell_tests
            horde_rt_github_release_preflight_tests
            PROPERTIES TIMEOUT 120)
        # The compiler and manifest checks preprocess/compile raygen modules,
        # so keep their deliberate CI ceiling confined to shader gates.
        set_tests_properties(
            horde_rt_raygen_compiler_strategy_tests
            horde_rt_raygen_variant_manifest_tests
            PROPERTIES TIMEOUT 600)
        # The artifact gate additionally validates the eight matrix outputs,
        # isolated fixture bundles, and two compatibility modules. Retain a
        # finite ceiling above that complete bounded workload only.
        set_tests_properties(horde_rt_raygen_variant_artifact_tests PROPERTIES TIMEOUT 1200)
        if(HORDE_RT_PWSH_EXECUTABLE AND HORDE_RT_WINDOWS_POWERSHELL_EXECUTABLE)
            set_tests_properties(horde_rt_version_contract_windows_powershell_tests PROPERTIES TIMEOUT 120)
        endif()
    endif()

    add_executable(horde_rt_combat_target_observation_tests tests/CombatTargetObservationTests.cpp)
    target_include_directories(horde_rt_combat_target_observation_tests PRIVATE src)
    target_link_libraries(horde_rt_combat_target_observation_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_combat_target_observation_tests COMMAND horde_rt_combat_target_observation_tests)

    add_executable(horde_rt_keeper_mist_fixture_tests tests/KeeperMistFixtureTests.cpp)
    target_include_directories(horde_rt_keeper_mist_fixture_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_keeper_mist_fixture_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_keeper_mist_fixture_tests COMMAND horde_rt_keeper_mist_fixture_tests)

    add_executable(horde_rt_simulation_timing_tests tests/SimulationTimingTests.cpp)
    target_include_directories(horde_rt_simulation_timing_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_simulation_timing_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_simulation_timing_tests COMMAND horde_rt_simulation_timing_tests)

    add_executable(horde_rt_simulation_gameplay_tests tests/SimulationGameplayTests.cpp)
    target_include_directories(horde_rt_simulation_gameplay_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_simulation_gameplay_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_simulation_gameplay_tests COMMAND horde_rt_simulation_gameplay_tests)

    add_executable(horde_rt_water_contact_tests tests/WaterContactTests.cpp)
    target_include_directories(horde_rt_water_contact_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_water_contact_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_water_contact_tests COMMAND horde_rt_water_contact_tests)

    add_executable(horde_rt_dry_footstep_tests tests/DryFootstepTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_dry_footstep_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_link_libraries(horde_rt_dry_footstep_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_dry_footstep_tests COMMAND horde_rt_dry_footstep_tests ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(horde_rt_dry_footstep_tests PROPERTIES TIMEOUT 60)

    add_executable(horde_rt_waterfall_production_route_tests tests/WaterfallProductionRouteTests.cpp)
    target_include_directories(horde_rt_waterfall_production_route_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_waterfall_production_route_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_waterfall_production_route_tests COMMAND horde_rt_waterfall_production_route_tests)
    add_test(NAME horde_rt_waterfall_tutorial_off_route_tests COMMAND horde_rt_waterfall_production_route_tests --tutorial-off)
    add_test(NAME horde_rt_waterfall_legacy_route_tests
        COMMAND horde_rt_waterfall_production_route_tests --legacy-contact-policy)

    add_executable(horde_rt_music_director_tests tests/MusicDirectorTests.cpp)
    target_include_directories(horde_rt_music_director_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_music_director_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_music_director_tests COMMAND horde_rt_music_director_tests)

    add_executable(horde_rt_chapter_music_tests tests/ChapterMusicTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_chapter_music_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_link_libraries(horde_rt_chapter_music_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_chapter_music_tests COMMAND horde_rt_chapter_music_tests ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(horde_rt_chapter_music_tests PROPERTIES TIMEOUT 60)

    add_executable(horde_rt_chapter_local_ambience_tests tests/ChapterLocalAmbienceTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_chapter_local_ambience_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_link_libraries(horde_rt_chapter_local_ambience_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_chapter_local_ambience_tests COMMAND horde_rt_chapter_local_ambience_tests ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(horde_rt_chapter_local_ambience_tests PROPERTIES TIMEOUT 60 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(horde_rt_forest_foliage_ambience_tests tests/ForestFoliageAmbienceTests.cpp)
    target_link_libraries(horde_rt_forest_foliage_ambience_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_forest_foliage_ambience_tests COMMAND horde_rt_forest_foliage_ambience_tests)
    set_tests_properties(horde_rt_forest_foliage_ambience_tests PROPERTIES TIMEOUT 30)

    add_executable(horde_rt_dialogue_ducking_tests tests/DialogueDuckingTests.cpp
        src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp
        src/scene/assets/GltfDocument.cpp src/scene/assets/StaticMeshAsset.cpp)
    target_include_directories(horde_rt_dialogue_ducking_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_link_libraries(horde_rt_dialogue_ducking_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_dialogue_ducking_tests COMMAND horde_rt_dialogue_ducking_tests ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(horde_rt_dialogue_ducking_tests PROPERTIES TIMEOUT 60 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(horde_rt_entry_portal_cap_geometry_tests tests/EntryPortalCapGeometryTests.cpp)
    target_include_directories(horde_rt_entry_portal_cap_geometry_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_entry_portal_cap_geometry_tests COMMAND horde_rt_entry_portal_cap_geometry_tests)
    add_executable(horde_rt_tomb_terrain_exclusion_tests tests/TombTerrainExclusionTests.cpp)
    target_include_directories(horde_rt_tomb_terrain_exclusion_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_tomb_terrain_exclusion_tests COMMAND horde_rt_tomb_terrain_exclusion_tests)

    if(WIN32)
        add_executable(horde_rt_windows_compass_hud_tests
            tests/WindowsCompassHudTests.cpp src/platform/windows/WindowsCompassHud.cpp)
        target_include_directories(horde_rt_windows_compass_hud_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_compass_hud_tests PRIVATE windowscodecs ole32 user32 gdi32)
        add_test(NAME horde_rt_windows_compass_hud_tests COMMAND horde_rt_windows_compass_hud_tests)
        add_executable(horde_rt_windows_subtitle_bitmap_tests tests/WindowsSubtitleBitmapTests.cpp)
        add_executable(horde_rt_windows_compatibility_report_tests tests/WindowsCompatibilityReportTests.cpp
            src/platform/windows/WindowsCompatibilityReport.cpp src/platform/windows/WindowsPlaytestReport.cpp)
        target_include_directories(horde_rt_windows_compatibility_report_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_compatibility_report_tests PRIVATE horde_windows_report_test_transport comdlg32 bcrypt)
        add_test(NAME horde_rt_windows_compatibility_report_tests COMMAND horde_rt_windows_compatibility_report_tests)
        set_tests_properties(horde_rt_windows_compatibility_report_tests PROPERTIES TIMEOUT 30)
        target_include_directories(horde_rt_windows_subtitle_bitmap_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_sources(horde_rt_windows_subtitle_bitmap_tests PRIVATE
            "${HORDE_RT_WINDOWS_RESOURCE_DIRECTORY}/HordeLanternRT.manifest")
        add_test(NAME horde_rt_windows_subtitle_bitmap_tests COMMAND horde_rt_windows_subtitle_bitmap_tests)
    endif()

    add_executable(horde_rt_sfx_volume_tests tests/SfxVolumeTests.cpp)
    target_include_directories(horde_rt_sfx_volume_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_sfx_volume_tests COMMAND horde_rt_sfx_volume_tests)

    add_executable(horde_rt_windows_music_focus_tests tests/WindowsMusicFocusTests.cpp)
    target_include_directories(horde_rt_windows_music_focus_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_windows_music_focus_tests COMMAND horde_rt_windows_music_focus_tests)
    set_tests_properties(horde_rt_windows_music_focus_tests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(horde_rt_music_pcm_stream_tests tests/MusicPcmStreamTests.cpp)
    target_include_directories(horde_rt_music_pcm_stream_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_music_pcm_stream_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_music_pcm_stream_tests COMMAND horde_rt_music_pcm_stream_tests)

    add_executable(horde_rt_music_pcm_wave_tests tests/MusicPcmWaveTests.cpp)
    target_include_directories(horde_rt_music_pcm_wave_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_music_pcm_wave_tests PRIVATE
        HORDE_RT_MUSIC_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    target_link_libraries(horde_rt_music_pcm_wave_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_music_pcm_wave_tests COMMAND horde_rt_music_pcm_wave_tests)
    add_executable(horde_rt_music_pcm_asset_bank_tests tests/MusicPcmAssetBankTests.cpp)
    target_include_directories(horde_rt_music_pcm_asset_bank_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(horde_rt_music_pcm_asset_bank_tests PRIVATE
        HORDE_RT_MUSIC_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    target_link_libraries(horde_rt_music_pcm_asset_bank_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_music_pcm_asset_bank_tests COMMAND horde_rt_music_pcm_asset_bank_tests)
    add_executable(horde_rt_music_playback_session_tests tests/MusicPlaybackSessionTests.cpp)
    target_include_directories(horde_rt_music_playback_session_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_music_playback_session_tests PRIVATE horde_gameplay_simulation Threads::Threads)
    add_test(NAME horde_rt_music_playback_session_tests COMMAND horde_rt_music_playback_session_tests)
    add_executable(horde_rt_surface_session_mailbox_tests tests/SurfaceSessionMailboxTests.cpp)
    target_include_directories(horde_rt_surface_session_mailbox_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_surface_session_mailbox_tests PRIVATE Threads::Threads)
    add_test(NAME horde_rt_surface_session_mailbox_tests COMMAND horde_rt_surface_session_mailbox_tests)
    set_tests_properties(horde_rt_surface_session_mailbox_tests PROPERTIES TIMEOUT 20)
    add_executable(horde_rt_playtest_report_tests tests/PlaytestReportTests.cpp)
    target_include_directories(horde_rt_playtest_report_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_playtest_report_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_playtest_report_tests COMMAND horde_rt_playtest_report_tests)
    add_executable(horde_rt_playtest_submission_tests
        tests/PlaytestSubmissionTests.cpp
        src/telemetry/BenchmarkSummary.cpp
        src/reporting/BenchmarkSummaryReport.cpp
        src/gameplay/ShowcaseBenchmark.cpp
        src/telemetry/RtBenchmarkEvidenceRun.cpp
        src/telemetry/RtBenchmarkEvidenceReport.cpp
        src/telemetry/RtPerformanceEvidence.cpp)
    target_link_libraries(horde_rt_playtest_submission_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_playtest_submission_tests COMMAND horde_rt_playtest_submission_tests)
    if(WIN32)
        add_executable(horde_rt_windows_playtest_screenshot_tests
            tests/WindowsPlaytestScreenshotTests.cpp
            src/platform/windows/WindowsPlaytestScreenshot.cpp)
        target_include_directories(horde_rt_windows_playtest_screenshot_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_playtest_screenshot_tests PRIVATE
            horde_gameplay_simulation windowscodecs ole32 oleaut32)
        add_test(NAME horde_rt_windows_playtest_screenshot_tests
            COMMAND horde_rt_windows_playtest_screenshot_tests)
        set_tests_properties(horde_rt_windows_playtest_screenshot_tests PROPERTIES TIMEOUT 30)

        add_executable(horde_rt_windows_playtest_submission_tests
            tests/WindowsPlaytestSubmissionTests.cpp)
        target_include_directories(horde_rt_windows_playtest_submission_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_playtest_submission_tests PRIVATE
            horde_windows_report_test_transport)
        add_test(NAME horde_rt_windows_playtest_submission_tests
            COMMAND horde_rt_windows_playtest_submission_tests)
        set_tests_properties(horde_rt_windows_playtest_submission_tests PROPERTIES TIMEOUT 60)

        add_executable(horde_rt_windows_playtest_verification_tests
            tests/WindowsPlaytestVerificationTests.cpp
            src/platform/windows/WindowsPlaytestVerification.cpp)
        target_include_directories(horde_rt_windows_playtest_verification_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_playtest_verification_tests PRIVATE
            horde_rt_report_webview2 bcrypt user32)
        add_test(NAME horde_rt_windows_playtest_verification_tests
            COMMAND horde_rt_windows_playtest_verification_tests)
        set_tests_properties(horde_rt_windows_playtest_verification_tests PROPERTIES TIMEOUT 30)

        add_executable(horde_rt_windows_remote_playtest_report_ui_tests
            tests/WindowsRemotePlaytestReportUiTests.cpp
            src/platform/windows/WindowsRemotePlaytestReport.cpp
            src/platform/windows/WindowsPlaytestReport.cpp
            src/platform/windows/WindowsPlaytestScreenshot.cpp
            src/platform/windows/WindowsPlaytestVerification.cpp)
        target_include_directories(horde_rt_windows_remote_playtest_report_ui_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_remote_playtest_report_ui_tests PRIVATE
            horde_windows_report_test_transport horde_rt_report_webview2 comdlg32 comctl32 bcrypt
            windowscodecs oleaut32)
        add_test(NAME horde_rt_windows_remote_playtest_report_ui_tests
            COMMAND horde_rt_windows_remote_playtest_report_ui_tests)
        set_tests_properties(horde_rt_windows_remote_playtest_report_ui_tests PROPERTIES TIMEOUT 45)

        # Explicit owner-approved acceptance tool only. Never built by default,
        # registered with CTest, or linked into the shipping application.
        add_executable(horde_rt_windows_playtest_relay_acceptance EXCLUDE_FROM_ALL
            tests/WindowsPlaytestRelayAcceptance.cpp
            src/platform/windows/WindowsPlaytestSubmission.cpp
            src/platform/windows/WindowsPlaytestVerification.cpp)
        target_include_directories(horde_rt_windows_playtest_relay_acceptance PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_playtest_relay_acceptance PRIVATE
            horde_gameplay_simulation horde_rt_report_webview2 bcrypt winhttp oleaut32)

        add_executable(horde_rt_windows_playtest_report_ui_tests
            tests/WindowsPlaytestReportUiTests.cpp
            src/platform/windows/WindowsPlaytestReport.cpp)
        target_include_directories(horde_rt_windows_playtest_report_ui_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_windows_playtest_report_ui_tests PRIVATE horde_gameplay_simulation comdlg32 bcrypt dbghelp)
        add_test(NAME horde_rt_windows_playtest_report_ui_tests COMMAND horde_rt_windows_playtest_report_ui_tests)
        set_tests_properties(horde_rt_windows_playtest_report_ui_tests PROPERTIES TIMEOUT 30)
    endif()
    add_test(NAME horde_rt_music_asset_admission_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/MusicAssetAdmissionTests.ps1)
    add_test(NAME horde_rt_horde_162_asset_policy_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/Horde162AssetPolicyTests.ps1)
    add_test(NAME horde_rt_android_showcase_witness_policy_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/AndroidShowcaseWitnessPolicyTests.ps1)
    set_tests_properties(horde_rt_android_showcase_witness_policy_tests PROPERTIES TIMEOUT 30)
    add_test(NAME horde_rt_pocket_audio_core_pin_tests
        COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/PocketAudioCorePinTests.ps1
            -CmakeExecutable ${CMAKE_COMMAND})

    add_executable(horde_rt_lantern_reward_tests tests/LanternRewardTests.cpp)
    target_include_directories(horde_rt_lantern_reward_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_lantern_reward_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_lantern_reward_tests COMMAND horde_rt_lantern_reward_tests)

    add_executable(horde_rt_lantern_pendulum_tests tests/LanternPendulumTests.cpp)
    target_include_directories(horde_rt_lantern_pendulum_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_lantern_pendulum_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_lantern_pendulum_tests COMMAND horde_rt_lantern_pendulum_tests)

    add_executable(horde_rt_input_mailbox_stress tests/InputMailboxStress.cpp)
    target_include_directories(horde_rt_input_mailbox_stress PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_input_mailbox_stress COMMAND horde_rt_input_mailbox_stress)

    add_executable(horde_rt_desktop_controller_input_tests tests/DesktopControllerInputTests.cpp)
    if(TARGET horde_rt_probe_core)
        add_executable(horde_rt_forest_bird_ambience_tests tests/ForestBirdAmbienceTests.cpp)
        target_link_libraries(horde_rt_forest_bird_ambience_tests PRIVATE horde_rt_probe_core)
        target_compile_definitions(horde_rt_forest_bird_ambience_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME horde_rt_forest_bird_ambience_tests COMMAND horde_rt_forest_bird_ambience_tests)
        # The ordinary-input production-terrain fixture measures ~47s in Debug,
        # versus ~4s in Release; retain room for unoptimised CI execution.
        set_tests_properties(horde_rt_forest_bird_ambience_tests PROPERTIES TIMEOUT 120)
    endif()
    target_include_directories(horde_rt_desktop_controller_input_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_desktop_controller_input_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_desktop_controller_input_tests COMMAND horde_rt_desktop_controller_input_tests)
    set_tests_properties(horde_rt_desktop_controller_input_tests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(horde_rt_gpu_timestamp_math_tests tests/GpuTimestampMathTests.cpp)
    target_include_directories(horde_rt_gpu_timestamp_math_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_gpu_timestamp_math_tests COMMAND horde_rt_gpu_timestamp_math_tests)

    add_executable(horde_rt_combat_smoke tests/SwordCombatSmoke.cpp)
    target_include_directories(horde_rt_combat_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_combat_smoke COMMAND horde_rt_combat_smoke)

    add_executable(horde_rt_showcase_route_smoke tests/ShowcaseRouteSmoke.cpp)
    target_include_directories(horde_rt_showcase_route_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_showcase_route_smoke COMMAND horde_rt_showcase_route_smoke)

    add_executable(horde_rt_showcase_gameplay_smoke tests/ShowcaseGameplaySmoke.cpp)
    target_include_directories(horde_rt_showcase_gameplay_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(horde_rt_showcase_gameplay_smoke PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_showcase_gameplay_smoke COMMAND horde_rt_showcase_gameplay_smoke)

    # This must use CMake's configured compiler and generator: the shared host
    # lane configures BUILD_TESTING on Linux as well as the Windows Host gate.
    try_compile(HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_COMPILED
        "${CMAKE_BINARY_DIR}/CMakeFiles/torch_failure_terminology_legacy"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/torch_failure_terminology_legacy.cpp"
        CMAKE_FLAGS
            "-DCMAKE_CXX_STANDARD:STRING=20"
            "-DCMAKE_CXX_STANDARD_REQUIRED:BOOL=ON"
            "-DINCLUDE_DIRECTORIES:STRING=${CMAKE_CURRENT_SOURCE_DIR}/src"
        OUTPUT_VARIABLE HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_OUTPUT
    )
    if(HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_COMPILED)
        message(FATAL_ERROR "Legacy torch-failure identifiers unexpectedly compiled.\n${HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_OUTPUT}")
    endif()
    foreach(legacy_identifier IN ITEMS LanternPhase LanternSnapshot LanternSequence lanternStrength)
        string(FIND "${HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_OUTPUT}" "${legacy_identifier}" legacy_identifier_offset)
        if(legacy_identifier_offset EQUAL -1)
            message(FATAL_ERROR "Compiler rejection did not identify legacy identifier ${legacy_identifier}.\n${HORDE_RT_LEGACY_TORCH_FAILURE_IDENTIFIERS_OUTPUT}")
        endif()
    endforeach()
    message(STATUS "Legacy torch-failure identifiers were rejected by the configured ${CMAKE_CXX_COMPILER_ID} compiler.")

    add_executable(horde_rt_spatial_audio_smoke tests/SpatialAudioSmoke.cpp)
    target_include_directories(horde_rt_spatial_audio_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME horde_rt_spatial_audio_smoke COMMAND horde_rt_spatial_audio_smoke)
    set_tests_properties(horde_rt_spatial_audio_smoke PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    if(HORDE_RT_BUILD_VULKAN_TARGETS)
        add_executable(horde_rt_staged_primary_timing_tests
            tests/StagedPrimaryTimingTests.cpp
            src/vulkan/raytracing/experimental/StagedPrimaryTiming.cpp)
        target_include_directories(horde_rt_staged_primary_timing_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src ${Vulkan_INCLUDE_DIRS})
        add_test(NAME horde_rt_staged_primary_timing_tests COMMAND horde_rt_staged_primary_timing_tests)

        # CPU-only fault injection for the explicitly experimental staged owner.
        # Its tiny shader header fixture encodes Shipping/Mobile policy only;
        # this test does not validate SPIR-V or claim Vulkan/image behavior.
        add_executable(horde_rt_staged_primary_resource_tests
            tests/StagedPrimaryResourceTests.cpp
            src/vulkan/raytracing/experimental/StagedPrimaryPass.cpp)
        target_include_directories(horde_rt_staged_primary_resource_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/staged-primary
            ${Vulkan_INCLUDE_DIRS})
        target_compile_definitions(horde_rt_staged_primary_resource_tests PRIVATE
            HORDE_RT_SELECTED_INSTRUMENTATION=0
            HORDE_RT_SELECTED_DIELECTRIC_QUALITY=0)
        add_test(NAME horde_rt_staged_primary_resource_tests
            COMMAND horde_rt_staged_primary_resource_tests)

        add_executable(horde_rt_gpu_frame_timer_collection_tests
            tests/GpuFrameTimerCollectionTests.cpp
            src/vulkan/GpuFrameTimer.cpp)
        target_include_directories(horde_rt_gpu_frame_timer_collection_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${Vulkan_INCLUDE_DIRS})
        add_test(NAME horde_rt_gpu_frame_timer_collection_tests
            COMMAND horde_rt_gpu_frame_timer_collection_tests)

        add_executable(horde_rt_frame_evidence_coordinator_tests
            tests/RtFrameEvidenceCoordinatorTests.cpp
            src/vulkan/raytracing/RtFrameEvidenceCoordinator.cpp
            src/vulkan/GpuFrameTimer.cpp
            src/telemetry/RtPerformanceEvidence.cpp)
        target_include_directories(horde_rt_frame_evidence_coordinator_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${Vulkan_INCLUDE_DIRS})
        target_link_libraries(horde_rt_frame_evidence_coordinator_tests PRIVATE
            Vulkan::Vulkan)
        add_test(NAME horde_rt_frame_evidence_coordinator_tests
            COMMAND horde_rt_frame_evidence_coordinator_tests)

        add_executable(horde_rt_gpu_resources_observation_tests
            tests/RtGpuResourcesObservationTests.cpp
            src/telemetry/RtPerformanceEvidence.cpp
            src/vulkan/raytracing/RtGpuResources.cpp)
        target_include_directories(horde_rt_gpu_resources_observation_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${Vulkan_INCLUDE_DIRS})
        add_test(NAME horde_rt_gpu_resources_observation_tests
            COMMAND horde_rt_gpu_resources_observation_tests)

        add_executable(horde_rt_gpu_buffer_batch_tests
            tests/RtGpuBufferBatchTests.cpp
            src/telemetry/RtPerformanceEvidence.cpp
            src/vulkan/raytracing/RtGpuResources.cpp)
        target_include_directories(horde_rt_gpu_buffer_batch_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src ${Vulkan_INCLUDE_DIRS})
        add_test(NAME horde_rt_gpu_buffer_batch_tests
            COMMAND horde_rt_gpu_buffer_batch_tests)
        add_executable(horde_rt_region_gpu_preparation_tests
            tests/RtRegionGeometryPreparationTests.cpp
            src/telemetry/RtPerformanceEvidence.cpp
            src/vulkan/raytracing/RtGpuResources.cpp
            src/vulkan/raytracing/RtRegionGeometryPreparation.cpp)
        target_include_directories(horde_rt_region_gpu_preparation_tests PRIVATE src ${Vulkan_INCLUDE_DIRS})
        target_link_libraries(horde_rt_region_gpu_preparation_tests PRIVATE Vulkan::Vulkan horde_world_streaming)
        add_test(NAME horde_rt_region_gpu_preparation_tests COMMAND horde_rt_region_gpu_preparation_tests)
        set_tests_properties(horde_rt_region_gpu_preparation_tests PROPERTIES TIMEOUT 10)

        add_executable(horde_rt_region_geometry_source_tests tests/RtRegionGeometrySourceTests.cpp)
        target_include_directories(horde_rt_region_geometry_source_tests PRIVATE src)
        target_link_libraries(horde_rt_region_geometry_source_tests PRIVATE horde_rt_probe_core)
        target_compile_definitions(horde_rt_region_geometry_source_tests PRIVATE
            HORDE_RT_SOURCE_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_test(NAME horde_rt_region_geometry_source_tests COMMAND horde_rt_region_geometry_source_tests)
        set_tests_properties(horde_rt_region_geometry_source_tests PROPERTIES TIMEOUT 10)

        add_executable(horde_rt_gpu_work_lease_tests tests/RtGpuWorkLeaseTests.cpp)
        target_include_directories(horde_rt_gpu_work_lease_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src ${Vulkan_INCLUDE_DIRS})
        target_link_libraries(horde_rt_gpu_work_lease_tests PRIVATE Vulkan::Vulkan)
        add_test(NAME horde_rt_gpu_work_lease_tests COMMAND horde_rt_gpu_work_lease_tests)

        add_executable(horde_rt_pipeline_bundle_lifetime_tests
            tests/RtPipelineBundleLifetimeTests.cpp
            src/vulkan/raytracing/RtPipelineBundle.cpp
            src/vulkan/raytracing/RtPipelineBundleContracts.cpp
            src/vulkan/raytracing/RtPipelineVariants.cpp
            src/vulkan/raytracing/RtPipelineVariantProvider.cpp)
        target_include_directories(horde_rt_pipeline_bundle_lifetime_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_pipeline_bundle_lifetime_tests PRIVATE Vulkan::Vulkan)
        horde_rt_apply_raygen_policy(horde_rt_pipeline_bundle_lifetime_tests Windows)
        horde_rt_attach_raygen_artifacts(horde_rt_pipeline_bundle_lifetime_tests)
        add_test(NAME horde_rt_pipeline_bundle_lifetime_tests COMMAND horde_rt_pipeline_bundle_lifetime_tests)

        add_executable(horde_rt_scene_initialise_preflight_tests
            tests/RtSceneInitialisePreflightTests.cpp)
        target_include_directories(horde_rt_scene_initialise_preflight_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_scene_initialise_preflight_tests PRIVATE
            horde_rt_probe_core)
        target_compile_definitions(horde_rt_scene_initialise_preflight_tests PRIVATE
            HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME horde_rt_scene_initialise_preflight_tests
            COMMAND horde_rt_scene_initialise_preflight_tests)

        add_executable(horde_rt_static_geometry_cutover_tests tests/StaticGeometryCutoverTests.cpp)
        target_link_libraries(horde_rt_static_geometry_cutover_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_static_geometry_cutover_tests COMMAND horde_rt_static_geometry_cutover_tests)
        set_tests_properties(horde_rt_static_geometry_cutover_tests PROPERTIES TIMEOUT 10)

        add_executable(horde_rt_scene_resource_inventory_tests
            tests/RtSceneResourceInventoryTests.cpp)
        target_include_directories(horde_rt_scene_resource_inventory_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_definitions(horde_rt_scene_resource_inventory_tests PRIVATE
            HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        target_link_libraries(horde_rt_scene_resource_inventory_tests PRIVATE
            horde_rt_probe_core)
        add_test(NAME horde_rt_scene_resource_inventory_tests
            COMMAND horde_rt_scene_resource_inventory_tests)

        if(TARGET horde_rt_diagnostic_window)
            if("${HORDE_RT_INSTRUMENTATION_OVERRIDE}" STREQUAL "")
                set(HORDE_RT_WINDOWS_CONTAINMENT_INSTRUMENTATION
                    $<IF:$<CONFIG:Debug>,Diagnostic,Shipping>)
                set(HORDE_RT_WINDOWS_CONTAINMENT_QUALITY High)
            else()
                set(HORDE_RT_WINDOWS_CONTAINMENT_INSTRUMENTATION
                    ${HORDE_RT_INSTRUMENTATION_OVERRIDE})
                set(HORDE_RT_WINDOWS_CONTAINMENT_QUALITY
                    ${HORDE_RT_DIELECTRIC_QUALITY_OVERRIDE})
            endif()
            get_target_property(HORDE_RT_WINDOWS_CONTAINMENT_GUIDES horde_rt_probe_core
                HORDE_RT_RECONSTRUCTION_SHADER_DIRECTORY)
            set(HORDE_RT_WINDOWS_CONTAINMENT_ARGS
                -TargetPath $<TARGET_FILE:horde_rt_diagnostic_window>
                -TargetPlatform Windows
                -Instrumentation ${HORDE_RT_WINDOWS_CONTAINMENT_INSTRUMENTATION}
                -Quality ${HORDE_RT_WINDOWS_CONTAINMENT_QUALITY})
            if(HORDE_RT_WINDOWS_CONTAINMENT_GUIDES)
                list(APPEND HORDE_RT_WINDOWS_CONTAINMENT_ARGS
                    -ReconstructionShaderDirectory "${HORDE_RT_WINDOWS_CONTAINMENT_GUIDES}")
            endif()
            add_test(NAME horde_rt_final_windows_bundle_containment
                COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                    ${CMAKE_CURRENT_SOURCE_DIR}/tools/InspectRtPipelineBundleContainment.ps1
                    ${HORDE_RT_WINDOWS_CONTAINMENT_ARGS})
            add_test(NAME horde_rt_final_windows_bundle_containment_controls
                COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                    ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtPipelineBundleContainmentTests.ps1
                    -Scanner ${CMAKE_CURRENT_SOURCE_DIR}/tools/InspectRtPipelineBundleContainment.ps1
                    ${HORDE_RT_WINDOWS_CONTAINMENT_ARGS}
                    -PowerShellExecutable ${HORDE_RT_POWERSHELL_EXECUTABLE})
            add_test(NAME horde_rt_final_windows_bundle_containment_registration
                COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                    ${CMAKE_CURRENT_SOURCE_DIR}/tests/RtPipelineBundleContainmentRegistrationTests.ps1
                    -CmakeExecutable ${CMAKE_COMMAND}
                    -ConfiguredCtestFile ${CMAKE_BINARY_DIR}/CTestTestfile.cmake
                    -Configuration $<CONFIG>
                    -Instrumentation ${HORDE_RT_WINDOWS_CONTAINMENT_INSTRUMENTATION}
                    -Quality ${HORDE_RT_WINDOWS_CONTAINMENT_QUALITY}
                    -Generator ${CMAKE_GENERATOR}
                    -GeneratorPlatform ${CMAKE_GENERATOR_PLATFORM})
            set_tests_properties(
                horde_rt_final_windows_bundle_containment
                horde_rt_final_windows_bundle_containment_controls
                horde_rt_final_windows_bundle_containment_registration
                PROPERTIES TIMEOUT 300)
        endif()

        add_executable(horde_rt_skinned_arm_reference_tests tests/SkinnedArmReferenceTests.cpp)
        target_include_directories(horde_rt_skinned_arm_reference_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_skinned_arm_reference_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_skinned_arm_reference_tests COMMAND horde_rt_skinned_arm_reference_tests)

        add_executable(horde_rt_skinned_character_smoke tests/SkinnedCharacterModelSmoke.cpp)
        target_include_directories(horde_rt_skinned_character_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_skinned_character_smoke PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_skinned_character_smoke COMMAND horde_rt_skinned_character_smoke)
        set_tests_properties(horde_rt_skinned_character_smoke PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME horde_rt_player_skinned_semantic_fixtures
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/PlayerSkinnedSemanticFixtures.ps1
                -TestExecutable $<TARGET_FILE:horde_rt_skinned_character_smoke>)
        add_test(NAME horde_rt_player_viewmodel_admission
            COMMAND horde_rt_skinned_character_smoke
                --validate-viewmodel-admission
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/models/player/viewmodel/runtime/asset.manifest.json
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/models/player/runtime/gothic-traveller-lod0.runtime.glb)
        set_tests_properties(horde_rt_player_viewmodel_admission PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME horde_rt_player_viewmodel_pose_fixtures
            COMMAND ${HORDE_RT_POWERSHELL_EXECUTABLE} -NoProfile -File
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/PlayerViewmodelPoseFixtures.ps1
                -TestExecutable $<TARGET_FILE:horde_rt_skinned_character_smoke>)

        add_executable(horde_rt_character_render_slot_smoke tests/CharacterRenderSlotSmoke.cpp)
        # Compile the actual bounded GLSL arithmetic in the host fixture rather
        # than requiring an obsolete spelling or duplicating its implementation.
        set(_horde_test_hit_decode "${CMAKE_CURRENT_SOURCE_DIR}/shaders/raytracing/include/rt_hit_decode.glsl")
        set(_horde_test_water "${CMAKE_CURRENT_SOURCE_DIR}/shaders/raytracing/include/rt_dielectric_common.glsl")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_horde_test_hit_decode}" "${_horde_test_water}")
        file(READ "${_horde_test_hit_decode}" _horde_test_hit_source)
        string(FIND "${_horde_test_hit_source}" "vec3 normalForSurfaceCode(uint code)" _horde_test_normal_begin)
        string(FIND "${_horde_test_hit_source}" "const float kWaterStreamBottomY" _horde_test_normal_end)
        if(_horde_test_normal_begin LESS 0 OR _horde_test_normal_end LESS_EQUAL _horde_test_normal_begin)
            message(FATAL_ERROR "Normal ABI host fixture cannot find the production decoder")
        endif()
        math(EXPR _horde_test_normal_length "${_horde_test_normal_end}-${_horde_test_normal_begin}")
        string(SUBSTRING "${_horde_test_hit_source}" ${_horde_test_normal_begin} ${_horde_test_normal_length} HORDE_TEST_NORMAL_FUNCTION)
        file(READ "${_horde_test_water}" _horde_test_water_source)
        string(REGEX MATCH "transmittedHit[.]t [+]=[^;]*;" HORDE_TEST_WATER_DISTANCE "${_horde_test_water_source}")
        if(HORDE_TEST_WATER_DISTANCE STREQUAL "")
            message(FATAL_ERROR "Water path host fixture cannot find the production accumulation")
        endif()
        configure_file(tests/CompiledShaderContracts.h.in generated/tests/CompiledShaderContracts.h @ONLY)
        target_include_directories(horde_rt_character_render_slot_smoke PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/generated/tests)
        target_link_libraries(horde_rt_character_render_slot_smoke PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_character_render_slot_smoke COMMAND horde_rt_character_render_slot_smoke)
        set_tests_properties(horde_rt_character_render_slot_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

        add_executable(horde_rt_player_skinning_benchmark tests/PlayerSkinningBenchmark.cpp)
        target_include_directories(horde_rt_player_skinning_benchmark PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_player_skinning_benchmark PRIVATE horde_rt_probe_core)

        add_executable(horde_rt_developer_overlay_smoke
            tests/DeveloperOverlaySmoke.cpp
            src/ui/DiagnosticOverlay.cpp
        )
        target_include_directories(horde_rt_developer_overlay_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_developer_overlay_smoke PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_developer_overlay_smoke COMMAND horde_rt_developer_overlay_smoke)

        add_executable(horde_rt_showcase_benchmark_smoke tests/ShowcaseBenchmarkSmoke.cpp)
        target_include_directories(horde_rt_showcase_benchmark_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_showcase_benchmark_smoke PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_showcase_benchmark_smoke COMMAND horde_rt_showcase_benchmark_smoke)

        add_executable(horde_rt_driver_capability_report_tests tests/DriverCapabilityReportTests.cpp)
        target_include_directories(horde_rt_driver_capability_report_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(horde_rt_driver_capability_report_tests PRIVATE horde_rt_probe_core)
        add_test(NAME horde_rt_driver_capability_report_tests COMMAND horde_rt_driver_capability_report_tests)
    endif()
endif()

if(HORDE_RT_BUILD_VULKAN_TARGETS)
    message(STATUS "Horde Lantern RT: Vulkan capability probe and Windows diagnostic targets are available; Android builds from android/.")
else()
    message(STATUS "Horde Lantern RT: configuring shared host gameplay tests without Vulkan targets.")
endif()

if(BUILD_TESTING)
    add_executable(horde_rt_rescue_traversal_tests tests/RescueTraversalTests.cpp)
    target_link_libraries(horde_rt_rescue_traversal_tests PRIVATE horde_gameplay_simulation)
    add_test(NAME horde_rt_rescue_traversal_tests COMMAND horde_rt_rescue_traversal_tests)
    add_executable(horde_rt_rescue_blockout_import_tests tests/RescueBlockoutImportTests.cpp)
    target_include_directories(horde_rt_rescue_blockout_import_tests PRIVATE src third_party)
    target_sources(horde_rt_rescue_blockout_import_tests PRIVATE
        src/scene/assets/StaticMeshAsset.cpp src/scene/assets/AssetManifest.cpp src/scene/assets/AssetValidation.cpp src/scene/assets/GltfDocument.cpp)
    target_compile_definitions(horde_rt_rescue_blockout_import_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_rescue_blockout_import_tests COMMAND horde_rt_rescue_blockout_import_tests)
endif()

if(BUILD_TESTING AND TARGET horde_rt_probe_core)
    add_executable(horde_rt_rescue_journey_integration_tests tests/RescueJourneyIntegrationTests.cpp
        src/gameplay/validation/MotionEvidenceScenario.cpp)
    target_link_libraries(horde_rt_rescue_journey_integration_tests PRIVATE horde_rt_probe_core)
    target_compile_definitions(horde_rt_rescue_journey_integration_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_rescue_journey_integration_tests COMMAND horde_rt_rescue_journey_integration_tests)
    add_test(NAME horde_rt_chapter_terrain_journey_tests COMMAND horde_rt_rescue_journey_integration_tests --authored-terrain)
    add_executable(horde_rt_kit_source_intake_tests tests/KitSourceIntakeTests.cpp)
    add_executable(horde_rt_skin_work_benchmark tests/SkinWorkBenchmark.cpp)
    add_executable(horde_rt_actor_pose_worker_tests tests/ActorPoseWorkerTests.cpp)
    target_link_libraries(horde_rt_actor_pose_worker_tests PRIVATE horde_rt_probe_core Threads::Threads)
    target_compile_definitions(horde_rt_actor_pose_worker_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_actor_pose_worker_tests COMMAND horde_rt_actor_pose_worker_tests)
    set_tests_properties(horde_rt_actor_pose_worker_tests PROPERTIES TIMEOUT 30)
    target_link_libraries(horde_rt_skin_work_benchmark PRIVATE horde_rt_probe_core)
    target_compile_definitions(horde_rt_skin_work_benchmark PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(horde_rt_kit_source_intake_tests PRIVATE horde_rt_probe_core)
    target_compile_definitions(horde_rt_kit_source_intake_tests PRIVATE
        HORDE_KIT_SOURCE_CANDIDATE="${CMAKE_CURRENT_SOURCE_DIR}/assets/models/characters/source/kit-warden-v1/briarhold-warden-1k.glb"
        HORDE_KIT_RUNTIME_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/assets/models/characters/runtime/kit-warden-v1"
        HORDE_SKINNED_PBR_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/skinned-pbr/tangent-frames.glb")
    add_test(NAME horde_rt_kit_source_intake_tests COMMAND horde_rt_kit_source_intake_tests)
endif()

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME horde_rt_region_page_build_policy_tests COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_region_page_build_policy.py ${CMAKE_COMMAND})
        set_tests_properties(horde_rt_region_page_build_policy_tests PROPERTIES TIMEOUT 30)
        add_test(NAME horde_rt_chapter_host_phase_analysis_tests COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_chapter_host_phases.py)
        set_tests_properties(horde_rt_chapter_host_phase_analysis_tests PROPERTIES TIMEOUT 10)
        add_test(NAME horde_rt_corridor_detail_certificate_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_corridor_detail_certificate.py)
        set_tests_properties(horde_rt_corridor_detail_certificate_tests PROPERTIES TIMEOUT 10)
        add_test(NAME horde_rt_rescue_source_admission_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/RescueBlockoutSourceAdmissionTests.py)
        add_test(NAME horde_rt_water_contact_audio_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_water_contact_audio.py)
        add_test(NAME horde_rt_chapter_local_audio_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_chapter_local_audio.py)
        add_test(NAME horde_rt_keeper_death_audio_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_keeper_death_audio.py)
        add_test(NAME horde_rt_kit_audio_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_kit_audio.py)
        add_test(NAME horde_rt_chapter_texture_alias_payload_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_chapter_texture_aliases.py)
    endif()
endif()

if(BUILD_TESTING AND TARGET horde_rt_probe_core)
    add_executable(horde_rt_rescue_rig_attachment_tests tests/RescueRigAttachmentTests.cpp)
    target_link_libraries(horde_rt_rescue_rig_attachment_tests PRIVATE horde_rt_probe_core)
    target_compile_definitions(horde_rt_rescue_rig_attachment_tests PRIVATE HORDE_RT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME horde_rt_rescue_rig_attachment_tests COMMAND horde_rt_rescue_rig_attachment_tests)
    add_test(NAME horde_rt_rescue_adversarial_regression_tests COMMAND horde_rt_rescue_rig_attachment_tests --adversarial-regression)
    set_tests_properties(horde_rt_rescue_adversarial_regression_tests PROPERTIES TIMEOUT 180)
    set_tests_properties(horde_rt_rescue_rig_attachment_tests PROPERTIES TIMEOUT 180)
endif()
