# MIT License
#
# Copyright (c) 2020 Nathan Dunkelberger
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# Author(s): Nathan Dunkelberger (n8dunk@gmail.com)

cmake_minimum_required(VERSION 3.14)

# Compatibility with older third-party CMakeLists.txt files (CMake 4.x).
if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING
        "Minimum CMake policy version for legacy dependencies")
endif()

# Preserve the existing FetchContent_Populate + patch workflow.
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

# create project
project(BSP VERSION 0.1.1 LANGUAGES CXX)

# defines conventional GNU isntallation directories
include(GNUInstallDirs)

# set compiler flags
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -Wall -O3") # all warnings
elseif(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} /W3 /MP") # warning level 4
    # Suppress known-clean warnings from 3rd-party dependencies and MSVC STL
    add_compile_options(
        /wd4996  # deprecated stdlib (fmt checked_array_iterator, nanovg fopen/strncpy)
        /wd4244  # double→float (nanosvg, mahi-util Functions.inl)
        /wd4267  # size_t→int (mahi-gui imgui_custom)
        /wd4305  # double→T truncation (mahi-util Functions.inl)
        /wd4005  # APIENTRY macro redefinition (Windows SDK × GLFW)
        /wd4715  # not all paths return (mahi-gui Native.cpp)
    )
endif()

# Use fetch content to get libraries that meii is dependent on
include(FetchContent)

# MAHI GUI
# MAHI GUI
FetchContent_Declare(mahi-gui
    GIT_REPOSITORY https://github.com/mahilab/mahi-gui.git)

FetchContent_GetProperties(mahi-gui)

if(NOT mahi-gui_POPULATED)

    FetchContent_Populate(mahi-gui)

    # Check if the patch has already been applied
    execute_process(
        COMMAND git apply --reverse --check
            "${CMAKE_SOURCE_DIR}/patches/mahi-gui-cstdint.patch"
        WORKING_DIRECTORY ${mahi-gui_SOURCE_DIR}
        RESULT_VARIABLE _gui_patch_applied
        OUTPUT_QUIET
        ERROR_QUIET
    )

    if(_gui_patch_applied EQUAL 0)

        message(STATUS "mahi-gui cstdint patch already applied")

    else()

        execute_process(
            COMMAND git apply
                "${CMAKE_SOURCE_DIR}/patches/mahi-gui-cstdint.patch"
            WORKING_DIRECTORY ${mahi-gui_SOURCE_DIR}
            RESULT_VARIABLE _gui_patch_result
        )

        if(NOT _gui_patch_result EQUAL 0)
            message(FATAL_ERROR "Unable to apply mahi-gui cstdint patch")
        endif()

        message(STATUS "mahi-gui cstdint patch applied successfully")

    endif()

    add_subdirectory(
        ${mahi-gui_SOURCE_DIR}
        ${mahi-gui_BINARY_DIR}
    )

endif()

# MAHI COM
FetchContent_Declare(mahi-com 
                    GIT_REPOSITORY https://github.com/nathandunk/mahi-com.git
                    GIT_TAG origin/mac-serial)
FetchContent_GetProperties(mahi-com)
if(NOT mahi-com_POPULATED)
    FetchContent_Populate(mahi-com)
    execute_process(COMMAND git apply ${CMAKE_SOURCE_DIR}/patches/mahi-com-wait-comm-event.patch
                    WORKING_DIRECTORY ${mahi-com_SOURCE_DIR}
                    RESULT_VARIABLE _patch_result
                    OUTPUT_QUIET ERROR_QUIET)
    if(NOT _patch_result EQUAL 0)
        message(WARNING "mahi-com patch could not be applied (already applied?): ${_patch_result}")
    endif()
    add_subdirectory(${mahi-com_SOURCE_DIR} ${mahi-com_BINARY_DIR})
endif()

set(SRC_BSP 
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/Utility.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/BSP.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/Plot.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/Widget.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/DataManager.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/DataPanel.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/EditableCombo.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/EditableComboLogic.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/SerialManager.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/PlotMonitor.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/SerialMonitor.cpp
    ${CMAKE_SOURCE_DIR}/src/BetterSerialPlotter/Serialization.cpp
)

include_directories(include)

# Platform-specific executable and icon.
if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE BSP_Logo.icns)
    set(APP_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon/BSP_Logo.icns)
    add_executable(BetterSerialPlotter MACOSX_BUNDLE
        src/main.cpp ${SRC_BSP} ${APP_ICON})
    set_target_properties(BetterSerialPlotter PROPERTIES RESOURCE ${APP_ICON})
elseif(WIN32)
    add_executable(BetterSerialPlotter WIN32
        src/main.cpp ${SRC_BSP} icon/BSP_icon.rc)
else()
    add_executable(BetterSerialPlotter src/main.cpp ${SRC_BSP})
endif()

target_link_libraries(BetterSerialPlotter PRIVATE mahi::gui mahi::com)

if(WIN32)
    target_link_libraries(BetterSerialPlotter PRIVATE setupapi)
    set(_matlab_default ON)
    set(_matlab_root_default "C:/Program Files/MATLAB/R2026a")
else()
    set(_matlab_default OFF)
    set(_matlab_root_default "/usr/local/MATLAB/R2026a")
endif()

option(BSP_ENABLE_MATLAB "Enable the MATLAB C++ Engine interface" ${_matlab_default})
set(MATLAB_ROOT "${_matlab_root_default}" CACHE PATH "MATLAB installation directory")

if(BSP_ENABLE_MATLAB)
    if(WIN32)
        set(_matlab_lib_dir "${MATLAB_ROOT}/extern/lib/win64/microsoft")
        set(_matlab_engine "${_matlab_lib_dir}/libMatlabEngine.lib")
        set(_matlab_data "${_matlab_lib_dir}/libMatlabDataArray.lib")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(_matlab_lib_dir "${MATLAB_ROOT}/extern/bin/glnxa64")
        set(_matlab_engine "${_matlab_lib_dir}/libMatlabEngine.so")
        set(_matlab_data "${_matlab_lib_dir}/libMatlabDataArray.so")
    else()
        message(FATAL_ERROR "MATLAB integration is configured only for Windows and Linux.")
    endif()

    foreach(_required_file IN ITEMS
        "${MATLAB_ROOT}/extern/include/MatlabEngine.hpp"
        "${MATLAB_ROOT}/extern/include/MatlabDataArray.hpp"
        "${_matlab_engine}" "${_matlab_data}")
        if(NOT EXISTS "${_required_file}")
            message(FATAL_ERROR "MATLAB file not found: ${_required_file}. Set MATLAB_ROOT or disable BSP_ENABLE_MATLAB.")
        endif()
    endforeach()

    target_compile_definitions(BetterSerialPlotter PRIVATE BSP_ENABLE_MATLAB=1)
    target_include_directories(BetterSerialPlotter PRIVATE "${MATLAB_ROOT}/extern/include")
    target_link_libraries(BetterSerialPlotter PRIVATE "${_matlab_engine}" "${_matlab_data}")
endif()

message(STATUS "BSP MATLAB support: ${BSP_ENABLE_MATLAB}")

# add_subdirectory(test)
