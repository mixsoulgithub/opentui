cmake_minimum_required(VERSION 3.10)
project(opentui VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 包含目录
include_directories(include)

# 源文件
set(SOURCES_CHESS
    src/chess.cpp
)

set(SOURCES_MATRIX
    src/matrix.cpp
)

set(SOURCES_ELEVATOR
    src/elevator.cpp
)

# 可执行文件
add_executable(chess ${SOURCES_CHESS})
add_executable(matrix ${SOURCES_MATRIX})
add_executable(elevator ${SOURCES_ELEVATOR})

# 编译选项
target_compile_options(chess PRIVATE -Wall -Wextra)
target_compile_options(matrix PRIVATE -Wall -Wextra)
target_compile_options(elevator PRIVATE -g -Wall -Wextra)