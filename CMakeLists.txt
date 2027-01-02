# Copyright (c) 2023 Dmitry Ponomarev
# Distributed under the MPL v2.0 License, available in the file LICENSE.
# Author: Dmitry Ponomarev <ponomarevda96@gmail.com>

cmake_minimum_required(VERSION 3.15.3)
project(libdcnode VERSION 0.6.0 LANGUAGES C CXX)

#
# 1. Generate DSDL
#
set(DSDL_IN_DIRS 
    "${CMAKE_CURRENT_LIST_DIR}/Libs/DSDL/uavcan"
    "${CMAKE_CURRENT_LIST_DIR}/Libs/DSDL/ardupilot"
)
set(DSDL_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/libdcnode/serialization")
set(DSDL_COMPILER "${CMAKE_CURRENT_LIST_DIR}/Libs/dronecan_dsdlc/dronecan_dsdlc.py")
include(${CMAKE_CURRENT_LIST_DIR}/cmake/generate_dsdl.cmake)

#
# 2. Create library
#
file(GLOB SERIALIZATION_SOURCES CONFIGURE_DEPENDS
  "${DSDL_OUT_DIR}/src/*.c"
)
add_library(${PROJECT_NAME} STATIC
    ${CMAKE_CURRENT_LIST_DIR}/Libs/libcanard_v0/canard.c
    ${CMAKE_CURRENT_LIST_DIR}/src/dronecan.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/logger.cpp
    ${SERIALIZATION_SOURCES}
)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})



target_include_directories(libdcnode PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/Libs
    ${DSDL_OUT_DIR}/include
)

if(NOT DEFINED DRONECAN_BITRATE)
    set(DRONECAN_BITRATE 1000000 CACHE STRING
        "Classic CAN bitrate in bits per second")
endif()
if(NOT DRONECAN_BITRATE MATCHES "^[1-9][0-9]*$" OR DRONECAN_BITRATE GREATER 1000000)
    message(FATAL_ERROR "DRONECAN_BITRATE must be in 1..1000000")
endif()
target_compile_definitions(libdcnode PRIVATE DRONECAN_BITRATE=${DRONECAN_BITRATE})

target_compile_definitions(libdcnode PUBLIC
    DRONECAN_CXX_WRAPPERS=1
)


set_source_files_properties(${SERIALIZATION_SOURCES}
    PROPERTIES
        LANGUAGE C
        COMPILE_FLAGS "-Wno-switch-default -fno-strict-aliasing -Wno-undef"
)
target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-address-of-packed-member>
)

option(LIBDCNODE_BUILD_TESTS "Build libdcnode host tests" OFF)
if(LIBDCNODE_BUILD_TESTS)
    enable_testing()
    add_executable(libdcnode_pub_sub_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/pub_sub_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/Libs/libcanard_v0/canard.c
        ${DSDL_OUT_DIR}/src/uavcan.protocol.Panic.c
    )
    target_include_directories(libdcnode_pub_sub_test PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/include
        ${CMAKE_CURRENT_LIST_DIR}/Libs
        ${DSDL_OUT_DIR}/include
    )
    target_compile_definitions(libdcnode_pub_sub_test PRIVATE
        DRONECAN_CXX_WRAPPERS=1
    )
    target_compile_options(libdcnode_pub_sub_test PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror>
    )
    add_test(NAME libdcnode_pub_sub_test COMMAND libdcnode_pub_sub_test)

    add_executable(libdcnode_getset_string_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/getset_string_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/Libs/libcanard_v0/canard.c
    )
    target_include_directories(libdcnode_getset_string_test PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/include
        ${CMAKE_CURRENT_LIST_DIR}/Libs
    )
    target_compile_options(libdcnode_getset_string_test PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror>
    )
    add_test(NAME libdcnode_getset_string_test COMMAND libdcnode_getset_string_test)
endif()
