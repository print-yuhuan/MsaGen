cmake_minimum_required(VERSION 3.24)
project(MsaGen VERSION 1.0 LANGUAGES C CXX)
set(MSA_VERSION "v${PROJECT_VERSION}")

option(MSA_BUILD_GUI "Build the Windows desktop application" ${WIN32})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
find_package(Threads REQUIRED)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS LICENSE dependencies.lock.json)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" MSA_PROJECT_LICENSE_TEXT)
configure_file(src/msa/license_text.hpp.in generated/msa/license_text.hpp @ONLY)
configure_file(src/msa/version.hpp.in generated/msa/version.hpp @ONLY)

set(MSA_APP_ICON_SVG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app-icon.svg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MSA_APP_ICON_SVG}")
file(READ "${MSA_APP_ICON_SVG}" MSA_APP_ICON_SOURCE)
file(STRINGS "${MSA_APP_ICON_SVG}" MSA_BRAND_BACKGROUND REGEX "id=\"brand-background\"")
string(REGEX MATCH "fill=\"(#[0-9A-Fa-f]+)\"" MSA_BRAND_FILL "${MSA_BRAND_BACKGROUND}")
set(MSA_BRAND_BLUE "${CMAKE_MATCH_1}")
string(LENGTH "${MSA_BRAND_BLUE}" MSA_BRAND_COLOR_LENGTH)
if(NOT MSA_BRAND_FILL OR NOT MSA_BRAND_COLOR_LENGTH EQUAL 7)
  message(FATAL_ERROR "The SVG brand-background must have a six-digit RGB fill")
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/msa/brand.hpp" CONTENT [=[
#pragma once
namespace msa {
inline constexpr char brand_blue[] = "@MSA_BRAND_BLUE@";
inline constexpr char app_icon_svg[] = R"msaIcon(@MSA_APP_ICON_SOURCE@)msaIcon";
}
]=] @ONLY)

add_library(msa_core STATIC
  src/msa/config.cpp src/msa/config_path.cpp src/msa/numeric.cpp src/msa/reading_grid.cpp
  src/msa/anova.cpp src/msa/analysis_options.cpp
  src/msa/confidence.cpp src/msa/search.cpp src/msa/io.cpp src/msa/task.cpp
  src/msa/filename.cpp src/msa/csv_export.cpp src/msa/csv_read.cpp src/msa/csv_encoding.cpp
  src/msa/sha256.cpp src/msa/import.cpp src/msa/batch.cpp src/msa/study.cpp src/msa/xlsx.cpp src/msa/xlsx_package.cpp
  src/msa/charts.cpp src/msa/chart_svg.cpp src/msa/comparison_model.cpp
  src/msa/comparison_report.cpp src/msa/report_pdf.cpp)
target_include_directories(msa_core PUBLIC src third_party "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(msa_core PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(msa_core PRIVATE xmllite shlwapi)
  target_link_libraries(msa_core PRIVATE bcrypt advapi32 shell32 ole32 uuid)
else()
  find_package(LibArchive REQUIRED)
  find_package(LibXml2 REQUIRED)
  find_package(Iconv REQUIRED)
  target_link_libraries(msa_core PRIVATE LibArchive::LibArchive LibXml2::LibXml2 Iconv::Iconv)
  find_package(OpenSSL REQUIRED COMPONENTS Crypto)
  target_link_libraries(msa_core PRIVATE OpenSSL::Crypto)
endif()
if(MSVC)
  target_compile_options(msa_core PRIVATE /utf-8 /EHsc /W4 /fp:strict)
else()
  target_compile_options(msa_core PRIVATE -Wall -Wextra -fno-fast-math -ffp-contract=off)
endif()

add_executable(MsaGen-cli src/cli.cpp)
target_link_libraries(MsaGen-cli PRIVATE msa_core)
if(MSVC)
  target_compile_options(MsaGen-cli PRIVATE /utf-8 /EHsc /W4)
endif()
if(WIN32)
  enable_language(RC)
  set(MSA_APP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app-icon.ico")
  # Include the icon digest in the generated RC so MSBuild tracks the binary input.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MSA_APP_ICON_FILE}")
  file(SHA256 "${MSA_APP_ICON_FILE}" MSA_ICON_SHA256)
  configure_file(resources/app-icon.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/app-icon.rc" @ONLY)
  target_sources(MsaGen-cli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/app-icon.rc")
endif()
install(TARGETS MsaGen-cli RUNTIME DESTINATION .)

if(MSA_BUILD_GUI)
  if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The MsaGen desktop application requires MSVC for Windows x64")
  endif()
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/dependencies.lock.json" dependencies)
  string(JSON MSA_EUI_VERSION GET "${dependencies}" gui version)
  add_subdirectory(third_party/EUI-NEO EXCLUDE_FROM_ALL)

  configure_file(resources/app.manifest generated/app.manifest @ONLY)
  set(MSA_UI_FONT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/NotoSansCJKsc-Regular.otf")
  set(MSA_UI_FONT_RESOURCE_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/msa-font.bin")
  configure_file(resources/embedded-font.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded-font.rc" @ONLY)
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/generated/embedded-font.rc"
    PROPERTIES OBJECT_DEPENDS "${MSA_UI_FONT_RESOURCE_FILE}")
  add_executable(msa_font_packer src/tools/pack_font.cpp)
  target_link_libraries(msa_font_packer PRIVATE eui_zlib)
  target_compile_options(msa_font_packer PRIVATE /utf-8 /EHsc /W4)
  add_custom_command(OUTPUT "${MSA_UI_FONT_RESOURCE_FILE}"
    COMMAND msa_font_packer "${MSA_UI_FONT_FILE}" "${MSA_UI_FONT_RESOURCE_FILE}"
    DEPENDS msa_font_packer "${MSA_UI_FONT_FILE}"
    VERBATIM)
  add_custom_target(msa_embedded_font DEPENDS "${MSA_UI_FONT_RESOURCE_FILE}")
  add_library(msa_font_resource STATIC src/platform/embedded_font.cpp)
  target_include_directories(msa_font_resource PUBLIC src)
  target_link_libraries(msa_font_resource PUBLIC eui_zlib Threads::Threads)
  target_compile_options(msa_font_resource PRIVATE /utf-8 /EHsc /W4)
  add_library(msa_chart_export STATIC src/platform/chart_export.cpp)
  target_link_libraries(msa_chart_export PUBLIC msa_core msa_font_resource PRIVATE gdiplus ole32 freetype)
  target_compile_options(msa_chart_export PRIVATE /utf-8 /EHsc /W4)

  add_executable(MsaGen WIN32 src/gui.cpp third_party/EUI-NEO/core/app/glfw_app_main.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/app-icon.rc"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded-font.rc")
  function(msa_link_desktop target)
    add_dependencies(${target} msa_embedded_font)
    target_compile_definitions(${target} PRIVATE MSA_EUI_VERSION="${MSA_EUI_VERSION}")
    target_compile_options(${target} PRIVATE /utf-8 /EHsc /W4 /bigobj)
    target_link_libraries(${target} PRIVATE msa_core msa_font_resource msa_chart_export eui_neo
      ole32 comdlg32 comctl32 shell32 shcore dwmapi)
  endfunction()
  msa_link_desktop(MsaGen)
  target_link_options(MsaGen PRIVATE /ENTRY:mainCRTStartup /MANIFEST:EMBED
    "/MANIFESTINPUT:${CMAKE_CURRENT_BINARY_DIR}/generated/app.manifest")
  install(TARGETS MsaGen RUNTIME DESTINATION .)

  set(MSA_PACKAGE_OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/outputs" CACHE PATH "Portable package directory")
  add_custom_target(portable
    COMMAND "${CMAKE_COMMAND}"
      "-DBUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}" "-DOUTPUT_ROOT=${MSA_PACKAGE_OUTPUT}"
      "-DCONFIG=$<CONFIG>" "-DVERSION=${MSA_VERSION}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/portable.cmake"
    DEPENDS MsaGen MsaGen-cli
    VERBATIM)
endif()

install(FILES README.md LICENSE NOTICE THIRD_PARTY_NOTICES.md DESTINATION .)
install(FILES docs/guide.md docs/fields.md docs/cli.md docs/build.md docs/release.md DESTINATION docs)
install(FILES docs/images/review.png docs/images/measurements.png docs/images/comparison.png
        DESTINATION docs/images)
install(DIRECTORY licenses DESTINATION .)
install(FILES LICENSE DESTINATION licenses RENAME MsaGen-LICENSE.txt)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
