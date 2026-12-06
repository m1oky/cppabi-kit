cmake_minimum_required(VERSION 3.16)

project(cppabi-kit VERSION 1.0.0 LANGUAGES CXX)

option(CPPABI_BUILD_TESTS "Build cppabi-kit unit tests" ON)
option(CPPABI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

add_library(cppabi-kit STATIC
    src/layout.cpp
    src/calling_conv.cpp
    src/itanium_mangler.cpp
    src/msvc_mangler.cpp
)
add_library(cppabi::kit ALIAS cppabi-kit)

target_compile_features(cppabi-kit PUBLIC cxx_std_20)
set_target_properties(cppabi-kit PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(cppabi-kit
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(MSVC)
    target_compile_options(cppabi-kit PRIVATE /W4 $<$<BOOL:${CPPABI_WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(cppabi-kit PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<BOOL:${CPPABI_WARNINGS_AS_ERRORS}>:-Werror>
    )
endif()

if(CPPABI_BUILD_TESTS)
    enable_testing()
    add_executable(cppabi_tests tests/test_abi.cpp)
    target_link_libraries(cppabi_tests PRIVATE cppabi-kit)
    set_target_properties(cppabi_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    if(MSVC)
        target_compile_options(cppabi_tests PRIVATE /W4 $<$<BOOL:${CPPABI_WARNINGS_AS_ERRORS}>:/WX>)
    else()
        target_compile_options(cppabi_tests PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            $<$<BOOL:${CPPABI_WARNINGS_AS_ERRORS}>:-Werror>
        )
    endif()
    add_test(NAME cppabi_tests COMMAND cppabi_tests)
endif()
