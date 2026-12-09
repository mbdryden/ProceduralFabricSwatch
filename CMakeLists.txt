cmake_minimum_required(VERSION 3.20)
project(ProceduralFabricSwatch LANGUAGES CXX)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 CONFIG QUIET)

add_executable(ply_preview ply_preview.cpp)
target_compile_features(ply_preview PRIVATE cxx_std_17)
target_link_libraries(ply_preview PRIVATE OpenGL::GL)

if(TARGET glfw)
    target_link_libraries(ply_preview PRIVATE glfw)
elseif(WIN32)
    set(GLFW_ROOT "" CACHE PATH "Path to the extracted GLFW Windows binaries")
    set(GLFW_LIB_DIR "${GLFW_ROOT}/lib-vc2026" CACHE PATH "GLFW library directory")
    if(NOT EXISTS "${GLFW_ROOT}/include/GLFW/glfw3.h"
       OR NOT EXISTS "${GLFW_LIB_DIR}/glfw3dll.lib"
       OR NOT EXISTS "${GLFW_LIB_DIR}/glfw3.dll")
        message(FATAL_ERROR "Install GLFW or set GLFW_ROOT and GLFW_LIB_DIR to its extracted Windows binaries.")
    endif()
    target_include_directories(ply_preview PRIVATE "${GLFW_ROOT}/include")
    target_compile_definitions(ply_preview PRIVATE GLFW_DLL)
    target_link_libraries(ply_preview PRIVATE "${GLFW_LIB_DIR}/glfw3dll.lib")
    add_custom_command(TARGET ply_preview POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${GLFW_LIB_DIR}/glfw3.dll" "$<TARGET_FILE_DIR:ply_preview>"
        VERBATIM)
else()
    message(FATAL_ERROR "Install the GLFW development package or set glfw3_DIR.")
endif()
