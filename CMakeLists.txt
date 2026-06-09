cmake_minimum_required(VERSION 3.10)
project(ExercicioSkybox)

set(CMAKE_CXX_STANDARD 17)

find_package(OpenGL REQUIRED)
find_package(glfw3  REQUIRED)

add_executable(ExercicioSkybox
    main.cpp
    Camera.cpp
)

target_include_directories(ExercicioSkybox PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(ExercicioSkybox
    OpenGL::GL
    glfw
    ${CMAKE_DL_LIBS}
)