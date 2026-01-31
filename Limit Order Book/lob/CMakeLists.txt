cmake_minimum_required(VERSION 3.14)
project(lob LANGUAGES CXX)
enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LOB_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(LOB_SRCS
  src/order_book.cpp
  src/matching_engine.cpp
)

# Static library (core LOB + matching engine)
add_library(lob STATIC ${LOB_SRCS})
target_include_directories(lob PUBLIC ${LOB_INCLUDE_DIR})
target_compile_options(lob PRIVATE -Wall -Wextra)

# CLI executable
add_executable(lob_cli cli/main.cpp)
target_link_libraries(lob_cli PRIVATE lob)
target_include_directories(lob_cli PRIVATE ${LOB_INCLUDE_DIR})

# Unit tests
add_executable(lob_test tests/test_order_book.cpp)
target_link_libraries(lob_test PRIVATE lob)
target_include_directories(lob_test PRIVATE ${LOB_INCLUDE_DIR})
add_test(NAME lob_test COMMAND $<TARGET_FILE:lob_test>)

# Optional: HTTP server + web frontend. Needs cpp-httplib: either put third_party/httplib.h
# (single header from https://github.com/yhirose/cpp-httplib) or use FetchContent (network).
option(LOB_BUILD_SERVER "Build HTTP server for web UI" OFF)
if(LOB_BUILD_SERVER)
  set(HTTPLIB_DIR "")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/httplib.h")
    set(HTTPLIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
  else()
    include(FetchContent)
    FetchContent_Declare(httplib
      GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
      GIT_TAG v0.14.3
    )
    FetchContent_GetProperties(httplib)
    if(NOT httplib_POPULATED)
      FetchContent_Populate(httplib)
    endif()
    set(HTTPLIB_DIR ${httplib_SOURCE_DIR})
  endif()
  add_executable(lob_server server/main.cpp)
  target_link_libraries(lob_server PRIVATE lob)
  target_include_directories(lob_server PRIVATE ${LOB_INCLUDE_DIR} ${HTTPLIB_DIR})
  set_target_properties(lob_server PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
endif()
