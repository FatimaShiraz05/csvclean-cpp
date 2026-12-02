cmake_minimum_required(VERSION 3.16)
project(csvclean LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4 /WX /utf-8)
else()
  add_compile_options(-Wall -Wextra -Werror)
endif()

add_executable(csvclean src/main.cpp)
add_executable(csvclean_tests tests/tests.cpp)

enable_testing()
add_test(NAME unit COMMAND csvclean_tests)
add_test(NAME sample COMMAND csvclean ${CMAKE_SOURCE_DIR}/examples/customers.csv --key email --required email
         --out ${CMAKE_BINARY_DIR}/clean.csv --removed ${CMAKE_BINARY_DIR}/removed.csv --force)
set_tests_properties(sample PROPERTIES PASS_REGULAR_EXPRESSION "Kept:        5.*Duplicates:  2.*Blank:       1.*Rejected:    2")
