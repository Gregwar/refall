# The Xbox test's package (UWP, x64), built on Windows: see README.md.
cmake_minimum_required(VERSION 3.16)
set(CMAKE_SYSTEM_NAME WindowsStore)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_VS_WINDOWS_TARGET_PLATFORM_MIN_VERSION 10.0.17763.0) # (else the SDK's own, newer than the console's system)
project(RefallXbox C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Mesa (OpenGL over Direct3D 12), GLFW and libuwp built for UWP, by worleydl (MIT, zlib; Microsoft's dxil.dll):
# downloaded at a fixed commit, never in this repository.
include(FetchContent)
FetchContent_Declare(uwpdep
  GIT_REPOSITORY https://github.com/worleydl/uwp-dep.git
  GIT_TAG 1dae2bbb63c9d4cc68e3b8924ed4a93f17df8982)
FetchContent_GetProperties(uwpdep)
if(NOT uwpdep_POPULATED)
  FetchContent_Populate(uwpdep)
endif()
set(UWP ${uwpdep_SOURCE_DIR}/x64)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/fix_mesa.py
                        ${UWP}/bin/libgallium_wgl.dll ${CMAKE_CURRENT_BINARY_DIR}/libgallium_wgl.dll
                RESULT_VARIABLE FIXED)
if(FIXED)
  message(FATAL_ERROR "Mesa could not be fixed")
endif()

set(DLLS ${UWP}/bin/dxil.dll ${CMAKE_CURRENT_BINARY_DIR}/libgallium_wgl.dll ${UWP}/bin/glfw3.dll ${UWP}/bin/libuwp.dll
         ${UWP}/bin/opengl32.dll ${UWP}/bin/z-1.dll)
set_source_files_properties(${DLLS} PROPERTIES VS_COPY_TO_OUT_DIR Always VS_DEPLOYMENT_CONTENT TRUE VS_DEPLOYMENT_LOCATION ".")
file(GLOB LOGOS ${CMAKE_CURRENT_SOURCE_DIR}/assets/*.png)
set_source_files_properties(${LOGOS} PROPERTIES VS_DEPLOYMENT_CONTENT TRUE VS_DEPLOYMENT_LOCATION "assets")

set(REFALL_XBOX_VERSION "0.1.0.0" CACHE STRING "The package's version (it must grow for an update)")
configure_file(Package.appxmanifest.in ${CMAKE_CURRENT_BINARY_DIR}/Package.appxmanifest @ONLY)

add_executable(refall WIN32 main.cpp ../third_party/glad/src/gl.c ${DLLS} ${LOGOS}
               ${CMAKE_CURRENT_BINARY_DIR}/Package.appxmanifest)
target_compile_definitions(refall PRIVATE REFALL_XBOX NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(refall PRIVATE /utf-8 $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
target_include_directories(refall PRIVATE ../third_party/glad/include ${UWP}/include)
target_link_libraries(refall PRIVATE ${UWP}/lib/libuwp.lib ${UWP}/lib/libglfw3dll.lib WindowsApp.lib)
