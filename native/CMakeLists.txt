cmake_minimum_required(VERSION 3.31)
project(eacp_flow VERSION 0.1.0 LANGUAGES C CXX)

if (NOT APPLE)
    message(FATAL_ERROR "flow-eacp is built and tested on macOS only so far.")
endif ()

enable_language(OBJCXX)
set(CMAKE_XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME NO)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The commit these bindings were written against and tested with.
set(EACP_COMMIT 7833ecc8d7e4192bfe648241ccdd052af0a37bcd)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CPM)

CPMAddPackage(
        NAME eacp
        GITHUB_REPOSITORY eyalamirmusic/eacp
        GIT_TAG ${EACP_COMMIT}
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "EACP_ENABLE_TESTS OFF"
            "EACP_ENABLE_EXAMPLES OFF")

add_library(eacp_flow SHARED
        src/App.cpp
        src/Component.cpp
        src/Gpu.cpp
        src/Graphics.cpp
        src/Image.cpp
        src/Input.cpp
        src/Menu.cpp
        src/Net.cpp
        src/Support.cpp
        src/Web.cpp
        src/Widgets.cpp
        src/Window.cpp)

target_include_directories(eacp_flow PRIVATE include src)
target_compile_options(eacp_flow PRIVATE -Wall -Wextra)
target_link_libraries(eacp_flow PRIVATE
        eacp-ui eacp-svg eacp-network eacp-webview)

# Only the eacp_ functions leave the library. The install name is the path it
# was built at, so a program finds it from any working directory.
set_target_properties(eacp_flow PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
        BUILD_WITH_INSTALL_NAME_DIR ON
        INSTALL_NAME_DIR "${CMAKE_BINARY_DIR}/lib")
