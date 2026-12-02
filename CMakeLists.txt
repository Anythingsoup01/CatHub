# CatHub: installs CatEngine versions and opens projects with them. Its own program: it doesn't
# use the engine. Builds on Linux and Windows.
cmake_minimum_required(VERSION 3.24)
project(CatHub LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

# GLFW and yaml-cpp: the system's when it has them, else fetched.
find_package(glfw3 3.3 QUIET)
if(NOT glfw3_FOUND)
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw GIT_TAG 3.4 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(glfw)
endif()
find_package(yaml-cpp 0.7 QUIET)
if(NOT yaml-cpp_FOUND)
  set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(yaml-cpp GIT_REPOSITORY https://github.com/jbeder/yaml-cpp GIT_TAG 0.8.0 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(yaml-cpp)
endif()
find_package(OpenGL REQUIRED)

# Dear ImGui (GLFW + OpenGL 3) and nativefiledialog-extended: always fetched.
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui GIT_TAG v1.91.9 GIT_SHALLOW ON)
FetchContent_MakeAvailable(imgui)
add_library(CatHubImGui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(CatHubImGui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(CatHubImGui PUBLIC glfw OpenGL::GL)

set(NFD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(nfd GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended GIT_TAG v1.2.1 GIT_SHALLOW ON)
FetchContent_MakeAvailable(nfd)

add_executable(CatHub WIN32
  src/CatHub/Main.cpp
  src/CatHub/Paths.cpp
  src/CatHub/Process.cpp
  src/CatHub/Hub.cpp
  src/CatHub/Engines.cpp
  src/CatHub/Projects.cpp
  src/CatHub/HubUI.cpp
  src/CatHub/Theme.cpp
)
target_include_directories(CatHub PRIVATE src)
target_link_libraries(CatHub PRIVATE CatHubImGui yaml-cpp nfd)
if(MSVC)
  target_compile_options(CatHub PRIVATE /utf-8 /W4)
  set_target_properties(CatHub PROPERTIES LINK_FLAGS "/ENTRY:mainCRTStartup")
else()
  target_compile_options(CatHub PRIVATE -Wall -Wextra)
endif()
