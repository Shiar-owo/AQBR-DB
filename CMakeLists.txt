cmake_minimum_required(VERSION 3.20)
project(AqbrDB VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include_directories(include)

add_subdirectory(src/core)
add_subdirectory(src/io)
add_subdirectory(src/cache)
add_subdirectory(src/tree)
add_subdirectory(src/exec)
add_subdirectory(src/sql)

add_executable(aqbrdb_cli src/cli/aqbrdb_cli.cpp)
target_include_directories(aqbrdb_cli PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_cli PRIVATE aqbrdb_sql aqbrdb_exec aqbrdb_tree aqbrdb_cache aqbrdb_io)

add_executable(aqbrdb_demo src/demo/aqbrdb_demo.cpp)
target_include_directories(aqbrdb_demo PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_demo PRIVATE aqbrdb_exec aqbrdb_tree aqbrdb_cache aqbrdb_io)

add_executable(aqbrdb_bench_scan_vs_index src/bench/bench_scan_vs_index.cpp)
target_include_directories(aqbrdb_bench_scan_vs_index PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_bench_scan_vs_index PRIVATE aqbrdb_exec aqbrdb_tree aqbrdb_cache aqbrdb_io)

add_executable(aqbrdb_bench_buffer src/bench/bench_buffer_hit_rate.cpp)
target_include_directories(aqbrdb_bench_buffer PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_bench_buffer PRIVATE aqbrdb_cache aqbrdb_io)

add_executable(aqbrdb_bench_aqbr src/bench/bench_aqbr.cpp)
target_include_directories(aqbrdb_bench_aqbr PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_bench_aqbr PRIVATE aqbrdb_cache aqbrdb_io)

enable_testing()
add_subdirectory(tests)
