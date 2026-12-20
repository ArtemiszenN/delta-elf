cmake_minimum_required(VERSION 3.18)
project(delta_elf LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(FetchContent)

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_STANDALONES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(bsdiff
    GIT_REPOSITORY https://github.com/zhuyie/bsdiff.git
    GIT_TAG 9f9d1ae5de0fdcf4e45eb2f78d7083e5b1ddfaa1
    GIT_SUBMODULES ""
)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/bsdiff/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_BSDIFF "${CMAKE_CURRENT_SOURCE_DIR}/.deps/bsdiff")
endif()
FetchContent_MakeAvailable(bsdiff)

add_library(deltaelf STATIC
    src/delta.cpp
    src/output.cpp
    src/compress.cpp
    src/extract.cpp
    src/verify.cpp
)
target_compile_features(deltaelf PUBLIC cxx_std_17)
target_include_directories(deltaelf PUBLIC src PRIVATE "${bsdiff_SOURCE_DIR}/include")
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
target_link_libraries(deltaelf PRIVATE bsdiff bzip2 OpenSSL::Crypto)

foreach(tool compress extract verify)
    add_executable(delf-${tool} src/cli/${tool}.cpp)
    target_link_libraries(delf-${tool} PRIVATE deltaelf)
endforeach()
