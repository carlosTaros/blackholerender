cmake_minimum_required(VERSION 3.10)

# 项目名称和版本
project(BlackHoleRenderer VERSION 1.0 LANGUAGES C CXX)

# 设置 C++ 标准为 C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置包含目录
# 包含 GLFW, GLAD, GLM 等头文件
include_directories(${CMAKE_SOURCE_DIR}/include)

# 设置库文件目录
# 包含 glfw3.lib 等库文件
link_directories(${CMAKE_SOURCE_DIR}/lib)

# 查找所有源文件
# 包含 src 目录下的所有 .cpp 和 .c 文件
file(GLOB SOURCES "src/*.cpp" "src/*.c")

# 创建可执行文件
add_executable(BlackHoleRenderer ${SOURCES})

# 链接库
if(WIN32)
    # Windows 平台链接配置
    # 链接 glfw3.lib (位于 lib 目录)
    # 链接 opengl32.lib (系统 OpenGL 库)
    # 链接 gdi32.lib, user32.lib, shell32.lib (GLFW 依赖的系统库)
    target_link_libraries(BlackHoleRenderer glfw3 opengl32 gdi32 user32 shell32)
else()
    # 非 Windows 平台配置 (作为参考)
    find_package(OpenGL REQUIRED)
    find_package(glfw3 REQUIRED)
    target_link_libraries(BlackHoleRenderer OpenGL::GL glfw)
endif()

# 输出配置信息
message(STATUS "Project: ${PROJECT_NAME}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Sources: ${SOURCES}")
