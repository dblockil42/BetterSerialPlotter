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

cmake_minimum_required(VERSION 3.13.0)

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
FetchContent_Declare(mahi-gui GIT_REPOSITORY https://github.com/mahilab/mahi-gui.git)
FetchContent_MakeAvailable(mahi-gui)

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

set(MACOSX_BUNDLE_ICON_FILE BSP_Logo.icns)

set(APP_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon/BSP_Logo.icns)
# set_source_files_properties(APP_ICON PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

if (APPLE)
    add_executable(BetterSerialPlotter MACOSX_BUNDLE src/main.cpp ${SRC_BSP} ${APP_ICON})
    set_target_properties(BetterSerialPlotter PROPERTIES
                          RESOURCE ${APP_ICON})
else()
    add_executable(BetterSerialPlotter WIN32 src/main.cpp ${SRC_BSP} icon/BSP_icon.rc)
endif()

# MATLAB Engine API for C++
set(MATLAB_ROOT "C:/Program Files/MATLAB/R2026a")

target_include_directories(BetterSerialPlotter PRIVATE
    "${MATLAB_ROOT}/extern/include"
)

target_link_directories(BetterSerialPlotter PRIVATE
    "${MATLAB_ROOT}/extern/lib/win64/microsoft"
)

# target_link_libraries(BetterSerialPlotter mahi::gui mahi::com setupapi)
target_link_libraries(
    BetterSerialPlotter
    mahi::gui
    mahi::com
    setupapi
    libMatlabEngine
    libMatlabDataArray
)

# add_subdirectory(test)