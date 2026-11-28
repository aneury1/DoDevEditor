cmake_minimum_required(VERSION 3.21)
project(HelloWorld LANGUAGES CXX)
# Pin the default even when the compiler defaults to C++20 or newer.
# Explicit -DCMAKE_CXX_STANDARD=20/23 overrides remain supported.
if(NOT DEFINED CMAKE_CXX_STANDARD)
 set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT TARGET DoDev::SDK)
 find_package(DoDevSDK 2 REQUIRED CONFIG)
endif()
add_library(helloworld SHARED HelloWorld.cpp)
target_link_libraries(helloworld PRIVATE DoDev::SDK)
set_target_properties(helloworld PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES PREFIX "")
include("${DoDevSDK_DEPENDENCY_MODULE}")
set(folder "${CMAKE_CURRENT_BINARY_DIR}/plugin")
set_target_properties(helloworld PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${folder}/$<0:>" RUNTIME_OUTPUT_DIRECTORY "${folder}/$<0:>")
file(MAKE_DIRECTORY "${folder}")
configure_file(plugin.json "${folder}/plugin.json" COPYONLY)
install(TARGETS helloworld LIBRARY DESTINATION plugins-v2/helloworld RUNTIME DESTINATION plugins-v2/helloworld)
install(FILES plugin.json DESTINATION plugins-v2/helloworld)
if(DEFINED DODEV_PLUGIN_STAGE)
 add_custom_command(TARGET helloworld POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${DODEV_PLUGIN_STAGE}/helloworld"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:helloworld>" "${DODEV_PLUGIN_STAGE}/helloworld/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/plugin.json" "${DODEV_PLUGIN_STAGE}/helloworld/plugin.json")
endif()

dodev_stage_runtime(helloworld plugins-v2/helloworld)
