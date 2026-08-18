cmake_minimum_required(VERSION 3.20)
project(deepseek-chess LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
  add_compile_options(/W4 /O2 /EHsc)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -O3)
endif()

add_library(chess STATIC
  src/attacks.cpp
  src/position.cpp
  src/movegen.cpp
  src/perft.cpp
)
target_include_directories(chess PUBLIC src)

add_executable(perft src/main.cpp)
target_include_directories(perft PRIVATE tests)
target_link_libraries(perft PRIVATE chess)

add_library(search src/search.cpp src/tt.cpp)
target_include_directories(search PUBLIC src)
target_link_libraries(search PRIVATE chess)

add_executable(deepseek src/uci.cpp)
target_include_directories(deepseek PRIVATE src)
target_link_libraries(deepseek PRIVATE search)

enable_testing()
add_test(NAME perft_suite COMMAND perft --quick)

add_executable(crosscheck tests/crosscheck.cpp tests/ref_impl.cpp)
target_include_directories(crosscheck PRIVATE src tests)
target_link_libraries(crosscheck PRIVATE chess)
add_test(NAME crosscheck COMMAND crosscheck)
