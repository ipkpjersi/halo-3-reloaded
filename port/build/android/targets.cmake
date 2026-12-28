# Use the same title hooks as the standalone desktop build.
file(GLOB android_extras CONFIGURE_DEPENDS "${HALO3_PORT}/probe/extra/*.cpp")
target_sources(halo3_sdk PRIVATE ${android_extras})
target_compile_options(halo3_sdk PRIVATE -iquote "${HALO3_PORT}/sdk")

set(halo3_game_launcher bash "${HALO3_PORT}/build/game-compiler.sh" "${HALO3_ANDROID_GAME_CLANG}")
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
set(android_packager bash "${HALO3_PORT}/packaging/android/package.sh")
set(android_package_args "${CMAKE_BINARY_DIR}" "${halo3_android_api}" "${CMAKE_STRIP}")
add_custom_target(halo3_apk
  COMMAND ${android_packager} ${android_package_args}
  BYPRODUCTS "${CMAKE_BINARY_DIR}/halo3-debug.apk"
  DEPENDS halo3 USES_TERMINAL VERBATIM
  COMMENT "Packaging the Android ARM64 APK")
add_custom_target(halo3_release_apk
  COMMAND ${android_packager} --release ${android_package_args}
  BYPRODUCTS "${CMAKE_BINARY_DIR}/Halo3-Reloaded-Android-arm64.apk" "${CMAKE_BINARY_DIR}/Halo3-Reloaded-Android-arm64.apk.sha256"
  DEPENDS halo3 USES_TERMINAL VERBATIM
  COMMENT "Packaging the signed Android ARM64 release")
