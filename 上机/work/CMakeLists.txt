cmake_minimum_required(VERSION 3.16)
project(BackroomsLiminal LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build bundled GLFW 3.4 statically
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw)

add_executable(backrooms
    src/main.cpp
    src/MazeGenerator.cpp
    src/SceneBuilder.cpp
    src/Physics.cpp
    src/ProceduralTextures.cpp
    src/Minimap.cpp
    src/HudRenderer.cpp
    third_party/glad/src/glad.c
)

target_include_directories(backrooms PRIVATE
    include
    third_party/glad/include
    third_party/glm
)

target_link_libraries(backrooms PRIVATE glfw)

if(WIN32)
    target_link_libraries(backrooms PRIVATE opengl32 gdi32 user32 shell32)
elseif(APPLE)
    target_link_libraries(backrooms PRIVATE "-framework OpenGL")
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(backrooms PRIVATE OpenGL::GL dl pthread)
endif()

# Copy shaders alongside binary so executable runs from build dir or project root
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:backrooms>/shaders"
)
