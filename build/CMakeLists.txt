cmake_minimum_required(VERSION 3.10)
project(CppBlockingPatterns)

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译选项
if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
endif()

# 查找线程库
find_package(Threads REQUIRED)

# 创建可执行文件
add_executable(blocking_patterns blocking_patterns.cpp)

# 链接线程库
target_link_libraries(blocking_patterns Threads::Threads)

# 设置输出目录
set_target_properties(blocking_patterns PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 添加编译定义（可选）
target_compile_definitions(blocking_patterns PRIVATE
    _GLIBCXX_USE_CXX11_ABI=1
)

# 安装规则
install(TARGETS blocking_patterns
    RUNTIME DESTINATION bin
)