# The Urbz: Sims in the City (original Xbox, USA or Europe), statically recompiled

cmake_minimum_required(VERSION 3.25)
project(urbz LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# the SDK: sdk/ here, a checkout beside this repository, else downloaded
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBERecomp/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBERecomp)
else()
    include(FetchContent)
    FetchContent_Declare(xbe_sdk GIT_REPOSITORY https://github.com/TGP482/XboxXBERecomp.git GIT_TAG main)
    FetchContent_MakeAvailable(xbe_sdk)
    set(SDK ${xbe_sdk_SOURCE_DIR})
endif()
# host-tools preset: xbe_recomp and xbe_symbols alone, built for this machine. A cross build
# (windows-cross) runs xbe_recomp during the build and takes it from there (XBE_HOST_TOOLS_DIR).
option(XBE_HOST_TOOLS_ONLY "build only the SDK's host tools, not the game" OFF)
if(XBE_HOST_TOOLS_ONLY)
    include(${SDK}/cmake/XbeTools.cmake)
    return()
endif()
include(${SDK}/cmake/XbeRecomp.cmake)

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

# Which release is being built: USA (config/game.toml) or Europe (config/game-eu.toml). The two
# XBEs are the same game, but every guest address the host code uses differs between them
# (src/game/region.h), so an executable is made from exactly one of them. URBZ_REGION picks it;
# left empty it is the release whose default.xbe is in assets/, told apart by its SHA-1.
set(URBZ_SHA1_USA 5712b6a3e2eaaacfcae228cf6154ade499a0033c)
set(URBZ_SHA1_EU ef9f7455a0858f73dd7fd50f73d19d8970d9d950)
set(URBZ_REGION "" CACHE STRING "release to build: USA or EU (empty: the one in assets/default.xbe)")
set_property(CACHE URBZ_REGION PROPERTY STRINGS "" USA EU)
set(URBZ_BUILD_REGION ${URBZ_REGION})
if(NOT URBZ_BUILD_REGION)
    set(URBZ_BUILD_REGION USA)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/default.xbe)
        file(SHA1 ${CMAKE_CURRENT_SOURCE_DIR}/assets/default.xbe URBZ_ASSET_SHA1)
        if(URBZ_ASSET_SHA1 STREQUAL URBZ_SHA1_EU)
            set(URBZ_BUILD_REGION EU)
        elseif(NOT URBZ_ASSET_SHA1 STREQUAL URBZ_SHA1_USA)
            message(WARNING "assets/default.xbe (SHA-1 ${URBZ_ASSET_SHA1}) is neither the USA nor the European "
                "release this port supports; building for USA")
        endif()
    endif()
endif()
string(TOUPPER "${URBZ_BUILD_REGION}" URBZ_BUILD_REGION)
# a forced region stays in the cache: refuse it once the other release's disc is in assets/
if(URBZ_REGION AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/default.xbe)
    file(SHA1 ${CMAKE_CURRENT_SOURCE_DIR}/assets/default.xbe URBZ_ASSET_SHA1)
    if((URBZ_BUILD_REGION STREQUAL "USA" AND URBZ_ASSET_SHA1 STREQUAL URBZ_SHA1_EU) OR
       (URBZ_BUILD_REGION STREQUAL "EU" AND URBZ_ASSET_SHA1 STREQUAL URBZ_SHA1_USA))
        message(FATAL_ERROR "URBZ_REGION=${URBZ_REGION}, but assets/default.xbe is the other release "
            "(SHA-1 ${URBZ_ASSET_SHA1}): clear it with -DURBZ_REGION= or set the matching region")
    endif()
endif()
if(URBZ_BUILD_REGION STREQUAL "USA")
    set(GAME_CONFIG game.toml)
elseif(URBZ_BUILD_REGION STREQUAL "EU")
    set(GAME_CONFIG game-eu.toml)
else()
    message(FATAL_ERROR "URBZ_REGION=${URBZ_REGION}: expected USA or EU")
endif()
message(STATUS "The Urbz: building the ${URBZ_BUILD_REGION} release from config/${GAME_CONFIG}")
# read back by build.sh and build.bat to pick the config; the packages are named from
# urbz_exe_region.txt below, which follows the exe instead of the configure
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/urbz_region.txt "${URBZ_BUILD_REGION}\n")

# partitions as xbe_symbols wrote them into the config
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/${GAME_CONFIG})
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/${GAME_CONFIG})
    file(STRINGS config/${GAME_CONFIG} GAME_PARTITIONS REGEX "^partitions *=")
    string(REGEX MATCH "[0-9]+" GAME_PARTITIONS "${GAME_PARTITIONS}")
endif()
# no config yet: build.bat writes it with xbe_symbols, the change reconfigures
if(NOT GAME_PARTITIONS)
    set(GAME_PARTITIONS 8)
endif()

# target name = GAME_EXE in build.bat and release.bat, xbe = GAME_XBE
add_xbe_image(Urbz default.xbe ${GAME_CONFIG} ${GAME_PARTITIONS} game)
target_compile_definitions(Urbz PRIVATE URBZ_REGION_${URBZ_BUILD_REGION}=1)
# The release the exe on disk was linked for, read by release.sh and release.bat to name the
# package. Rewritten only once the exe is newer, so a rebuild that fails after the XBE in assets
# changed leaves it naming the old exe's release, never the new configure's.
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/urbz_exe_region.txt
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/urbz_region.txt
            ${CMAKE_CURRENT_BINARY_DIR}/urbz_exe_region.txt
    DEPENDS Urbz $<TARGET_FILE:Urbz>
    VERBATIM)
add_custom_target(urbz_exe_region ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/urbz_exe_region.txt)
