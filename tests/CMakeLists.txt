add_test(NAME cli_help COMMAND MsaGen-cli --help)
set_tests_properties(cli_help PROPERTIES PASS_REGULAR_EXPRESSION "--comparison-report")
add_test(NAME cli_version COMMAND MsaGen-cli --version)
set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "^MsaGen CLI ${MSA_VERSION}[\r\n]+$")

add_executable(msa_regression regression.cpp)
target_link_libraries(msa_regression PRIVATE msa_core)
if(MSVC)
  target_compile_options(msa_regression PRIVATE /utf-8 /EHsc /W4 /fp:strict)
endif()
foreach(group IN ITEMS statistics config files precision io_boundaries)
  add_test(NAME ${group} COMMAND msa_regression ${group})
  set_tests_properties(${group} PROPERTIES TIMEOUT 90)
endforeach()

find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME cli_workflows COMMAND "${Python3_EXECUTABLE}" -X utf8
           "${CMAKE_CURRENT_SOURCE_DIR}/cli.py" $<TARGET_FILE:MsaGen-cli> -v)
  set_tests_properties(cli_workflows PROPERTIES TIMEOUT 180)
endif()

if(MSA_BUILD_GUI)
  add_executable(msa_desktop_checks desktop.cpp
    "${PROJECT_BINARY_DIR}/generated/app-icon.rc"
    "${PROJECT_BINARY_DIR}/generated/embedded-font.rc")
  msa_link_desktop(msa_desktop_checks)
  foreach(group IN ITEMS desktop_workflow desktop_layout desktop_interaction desktop_reuse desktop_empty
                         desktop_motion desktop_render)
    add_test(NAME ${group} COMMAND msa_desktop_checks ${group})
    set_tests_properties(${group} PROPERTIES TIMEOUT 180)
  endforeach()
endif()
