cmake_minimum_required(VERSION 3.16)

project(LiminalBackrooms VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(third_party/glfw)

add_executable(LiminalBackrooms
    src/main.cpp
    third_party/glad/src/glad.c
)

target_include_directories(LiminalBackrooms PRIVATE
    include
    third_party/glad/include
    third_party
    third_party/glm
)

target_compile_definitions(LiminalBackrooms PRIVATE GLFW_INCLUDE_NONE)
target_link_libraries(LiminalBackrooms PRIVATE glfw opengl32)

if(MINGW)
    target_compile_options(LiminalBackrooms PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>
    )
endif()

add_custom_command(TARGET LiminalBackrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/shaders"
            "$<TARGET_FILE_DIR:LiminalBackrooms>/shaders"
    COMMENT "Copying external GLSL shader files"
)

set_target_properties(LiminalBackrooms PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

