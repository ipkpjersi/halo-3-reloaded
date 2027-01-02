# Use the same title hooks as the standalone desktop build.
file(GLOB android_extras CONFIGURE_DEPENDS "${HALO3_PORT}/probe/extra/*.cpp")
target_sources(halo3_sdk PRIVATE ${android_extras})
target_compile_options(halo3_sdk PRIVATE -iquote "${HALO3_PORT}/sdk")

# NDK r28c ships Clang 19, before C23 #embed support. Preserve every byte
# (including embedded zeroes) and only rebuild the units that use the asset.
function(halo3_android_embed unit asset)
  set(input "${HALO3_PORT}/data/${asset}")
  set(output "${CMAKE_CURRENT_BINARY_DIR}/embedded/${asset}.inc")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
  file(READ "${input}" bytes HEX)
  string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
  file(CONFIGURE OUTPUT "${output}" CONTENT "${bytes}\n" @ONLY)
  set_property(SOURCE "${HALO3_PORT}/sdk/${unit}" APPEND PROPERTY
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/embedded")
endfunction()
halo3_android_embed(online/service_record_files.c service_record/index.html)
halo3_android_embed(runtime/hd_font.c fonts/halo3.otf)
halo3_android_embed(runtime/hd_font.c fonts/halo3_tvnord.otf)
halo3_android_embed(d3d/vulkan_device.cpp pipeline_seed.bin)
halo3_android_embed(d3d/vulkan_device.cpp pipeline_maps_android.bin)
halo3_android_embed(d3d/vulkan_device.cpp pipeline_seed_d3d12.bin)

find_program(HALO3_ANDROID_PYTHON NAMES python3 python NO_CMAKE_FIND_ROOT_PATH REQUIRED)
set(halo3_game_compiler "${HALO3_PORT}/build/android/game_compiler.py")
set(halo3_game_launcher "${HALO3_ANDROID_PYTHON}" -I -B "${halo3_game_compiler}" "${HALO3_ANDROID_GAME_CLANG}")
set_property(SOURCE ${halo3_sources} ${halo3_sdk_sources} ${android_extras} APPEND PROPERTY
  OBJECT_DEPENDS "${halo3_game_compiler}" "${HALO3_PORT}/build/arm64_fp.py")
set_target_properties(halo3_game halo3_sdk PROPERTIES POSITION_INDEPENDENT_CODE OFF
  C_COMPILER_LAUNCHER "${halo3_game_launcher}" CXX_COMPILER_LAUNCHER "${halo3_game_launcher}")
set(halo3_object_list "")
foreach(group IN ITEMS game runtime data gpu sdk)
  string(APPEND halo3_object_list "$<JOIN:$<TARGET_OBJECTS:halo3_${group}>,\n>\n")
endforeach()
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/android-objects.txt" CONTENT "${halo3_object_list}")
add_custom_target(halo3 ALL
  COMMAND bash "${HALO3_PORT}/build/android/link.sh" "${CMAKE_BINARY_DIR}"
    "${CMAKE_CXX_COMPILER}" "${CMAKE_CXX_COMPILER_TARGET}" "${CMAKE_SYSROOT}"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/libhalo3.so"
  DEPENDS halo3_game halo3_runtime halo3_data halo3_gpu halo3_sdk
  USES_TERMINAL VERBATIM
  COMMENT "Linking the Android NativeActivity library")
string(REGEX MATCH "[0-9]+$" halo3_android_api "${CMAKE_CXX_COMPILER_TARGET}")
if(NOT halo3_android_api OR halo3_android_api LESS 28)
  message(FATAL_ERROR "The Android host requires API 28 or newer")
endif()
# A short-lived native process keeps the desktop translator's arenas and failure
# paths out of the launcher. Android installs executable code from lib/<abi>/lib*.so.
file(GLOB android_shader_sources CONFIGURE_DEPENDS
  "${HALO3_PORT}/tools/shaderpack/*.cpp" "${HALO3_PORT}/tools/xenos_spirv/*.cpp")
set_property(SOURCE "${HALO3_PORT}/tools/shaderpack/main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS TOOL_LIBRARY)
add_executable(halo3_shaderpack "${HALO3_PORT}/packaging/android/shaderpack.cpp" ${android_shader_sources})
set_target_properties(halo3_shaderpack PROPERTIES OUTPUT_NAME libshaderpack SUFFIX .so)
target_compile_features(halo3_shaderpack PRIVATE cxx_std_17)
target_compile_options(halo3_shaderpack PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra
  -Wno-unused-function -Wno-unused-parameter)
target_link_options(halo3_shaderpack PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(halo3_shaderpack PRIVATE vulkan z m)

set(android_packager bash "${HALO3_PORT}/packaging/android/package.sh")
set(android_package_args "${CMAKE_BINARY_DIR}" "${halo3_android_api}" "${CMAKE_STRIP}")
add_custom_target(halo3_apk
  COMMAND ${android_packager} ${android_package_args}
  BYPRODUCTS "${CMAKE_BINARY_DIR}/halo3-debug.apk"
  DEPENDS halo3 halo3_shaderpack USES_TERMINAL VERBATIM
  COMMENT "Packaging the Android ARM64 APK")
add_custom_target(halo3_release_apk
  COMMAND ${android_packager} --release ${android_package_args}
  BYPRODUCTS "${CMAKE_BINARY_DIR}/Halo3-Reloaded-Android-arm64.apk" "${CMAKE_BINARY_DIR}/Halo3-Reloaded-Android-arm64.apk.sha256"
  DEPENDS halo3 halo3_shaderpack USES_TERMINAL VERBATIM
  COMMENT "Packaging the signed Android ARM64 release")
