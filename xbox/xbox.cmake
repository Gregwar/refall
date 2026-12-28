# The Xbox build (UWP, x64, for a console in developer mode), included by the main CMakeLists.txt when REFALL_XBOX is
# on; see README.md. OpenGL goes through Mesa over Direct3D 12.

# Mesa, GLFW and libuwp built for UWP, by worleydl (MIT, zlib; Microsoft's dxil.dll): downloaded at a fixed commit,
# never in this repository.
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
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/xbox/fix_mesa.py
                        ${UWP}/bin/libgallium_wgl.dll ${CMAKE_BINARY_DIR}/libgallium_wgl.dll
                RESULT_VARIABLE FIXED)
if(FIXED)
  message(FATAL_ERROR "Mesa could not be fixed")
endif()

add_compile_definitions(REFALL_XBOX NOMINMAX _CRT_SECURE_NO_WARNINGS)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/EHsc> $<$<COMPILE_LANGUAGE:CXX>:/FI${CMAKE_SOURCE_DIR}/xbox/compat.hpp>)

add_library(glfw INTERFACE)
target_include_directories(glfw INTERFACE ${UWP}/include)
target_link_libraries(glfw INTERFACE ${UWP}/lib/libglfw3dll.lib)

# The package: the program, those DLLs, the menu's music, the gamepads' mappings, the logos.
function(refall_xbox_package target)
  set(DLLS ${UWP}/bin/dxil.dll ${CMAKE_BINARY_DIR}/libgallium_wgl.dll ${UWP}/bin/glfw3.dll ${UWP}/bin/libuwp.dll
           ${UWP}/bin/opengl32.dll ${UWP}/bin/z-1.dll)
  set(DATA ${CMAKE_SOURCE_DIR}/data/menu_music.mp3 ${CMAKE_SOURCE_DIR}/third_party/gamecontrollerdb.txt)
  set_source_files_properties(${DLLS} ${DATA} PROPERTIES
    VS_COPY_TO_OUT_DIR Always VS_DEPLOYMENT_CONTENT TRUE VS_DEPLOYMENT_LOCATION ".")
  file(GLOB LOGOS ${CMAKE_SOURCE_DIR}/xbox/assets/*.png)
  set_source_files_properties(${LOGOS} PROPERTIES VS_DEPLOYMENT_CONTENT TRUE VS_DEPLOYMENT_LOCATION "assets")
  set(REFALL_XBOX_VERSION "0.1.0.0" CACHE STRING "The package's version (it must grow for an update)")
  configure_file(${CMAKE_SOURCE_DIR}/xbox/Package.appxmanifest.in ${CMAKE_BINARY_DIR}/Package.appxmanifest @ONLY)
  target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/xbox/start.cpp ${CMAKE_SOURCE_DIR}/xbox/pipelines.cpp ${DLLS} ${DATA} ${LOGOS}
                 ${CMAKE_BINARY_DIR}/Package.appxmanifest)
  set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
  target_link_libraries(${target} PRIVATE ${UWP}/lib/libuwp.lib WindowsApp.lib d3d12.lib)
endfunction()
