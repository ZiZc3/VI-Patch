# vi-radio.elf (radio player) and its SceShellUI speaker service, built inside an OnionHEN source tree.
#
# docker/Dockerfile puts this file at <OnionHEN>/source/vi_radio/CMakeLists.txt; docker/build.sh --radio builds it as
# Release (-O3 -DNDEBUG) with -DVI_PATCH_RADIO_DIR=<VI-Patch>/src/radio. Flags as OnionHEN's own executables (sections
# plus --gc-sections). With OnionHEN 570dc82 and the link order below both ELFs come out byte for byte as committed.
cmake_minimum_required(VERSION 3.20)
project(vi_radio C)
onion_module_prologue(C_STANDARD 11)
onion_output_dirs()

if(NOT DEFINED VI_PATCH_RADIO_DIR)
	message(FATAL_ERROR "VI_PATCH_RADIO_DIR (VI-Patch src/radio) is required")
endif()
set(CMAKE_C_FLAGS "${ONION_PS5_TARGET_FLAGS_MARCH} -fPIC -fPIE -Wall -ffunction-sections -fdata-sections")

set(VR_SVC_ELF_PATH "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/vi_radio_svc.elf")

# Speaker service: injected into SceShellUI by Inject_Toolbox (libNineS), embedded into the player with .incbin.
add_executable(vi_radio_svc "${VI_PATCH_RADIO_DIR}/svc/vi_radio_svc.c")
set_target_properties(vi_radio_svc PROPERTIES OUTPUT_NAME "vi_radio_svc.elf")
target_link_options(vi_radio_svc PRIVATE "-Wl,--gc-sections" "-Wl,--icf=safe")
target_link_libraries(vi_radio_svc PRIVATE kernel_sys)
onion_strip_debug(vi_radio_svc)

# Player.
add_executable(vi_radio
	"${VI_PATCH_RADIO_DIR}/player/vi_radio.c"
	"${VI_PATCH_RADIO_DIR}/player/decoders.c"
	"${VI_PATCH_RADIO_DIR}/svc/vr_inject.c")
set_target_properties(vi_radio PROPERTIES OUTPUT_NAME "vi-radio.elf")
target_link_options(vi_radio PRIVATE "-Wl,--gc-sections" "-Wl,--icf=safe")
target_compile_definitions(vi_radio PRIVATE VR_SVC_ELF="${VR_SVC_ELF_PATH}")
set_source_files_properties("${VI_PATCH_RADIO_DIR}/svc/vr_inject.c" PROPERTIES OBJECT_DEPENDS "${VR_SVC_ELF_PATH}")
add_dependencies(vi_radio vi_radio_svc)
target_include_directories(vi_radio PRIVATE
	"${PROJECT_ROOT}/libonion_proc/include"
	"${PROJECT_ROOT}/libonion_platform/include")
# This order (it decides where each library's code lands) reproduces the committed vi-radio.elf byte for byte.
target_link_libraries(vi_radio PRIVATE NineS onion_proc onion_platform onion_elfldr kernel_sys)
onion_strip_debug(vi_radio)
