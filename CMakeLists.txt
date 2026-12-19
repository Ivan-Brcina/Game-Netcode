cmake_minimum_required(VERSION 3.21)
project(GameNetcode LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The Makefile always built with -O2; default to Release when no preset sets a type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---- Third-party dependencies ----
find_package(glm CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

# ---- Code shared by client and server ----
add_library(cubes_common STATIC
  src/Net/myPacket.cpp
  src/Net/mySerialization.cpp
  src/Net/mySocket.cpp
  src/Net/myStream.cpp
  src/Utils/logger.cpp
  src/Cubes/cubeGame.cpp
  src/Cubes/cubePlayer.cpp
)
target_include_directories(cubes_common PUBLIC include)
target_link_libraries(cubes_common PUBLIC glm::glm)

if(WIN32)
  # Winsock, plus defines that stop windows.h from clashing with winsock2.h and std::min/max
  target_link_libraries(cubes_common PUBLIC ws2_32)
  target_compile_definitions(cubes_common PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

# ---- Client (window + rendering) ----
add_executable(cubeClient
  src/Cubes/cubeClient.cpp
  src/Rendering/cubeRenderer.cpp
  src/Rendering/mesh.cpp
  src/Rendering/shaders.cpp
  src/Rendering/gl.c
)
# lets <glad/gl.h> and <KHR/khrplatform.h> resolve from include/Rendering
target_include_directories(cubeClient PRIVATE include/Rendering)
target_link_libraries(cubeClient PRIVATE cubes_common glfw OpenGL::GL ${CMAKE_DL_LIBS})

# Put the shaders next to the executable after every build
add_custom_command(TARGET cubeClient POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/src/Rendering/shader.vert
    ${CMAKE_SOURCE_DIR}/src/Rendering/shader.frag
    $<TARGET_FILE_DIR:cubeClient>
)

# ---- Server ----
add_executable(cubesServer src/Cubes/cubesServer.cpp)
target_link_libraries(cubesServer PRIVATE cubes_common)
target_include_directories(cubesServer PRIVATE include/nlohmann)

# ---- Warnings (C++ only, so glad's gl.c stays quiet) ----
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(t cubes_common cubeClient cubesServer)
    target_compile_options(${t} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
  endforeach()
endif()