cmake_minimum_required(VERSION 3.16)
project(CRTCRecorder)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform detection
if(WIN32)
    message(STATUS "Configuring for Windows")

    # Define Windows version (Windows 7+)
    add_definitions(-D_WIN32_WINNT=0x0601 -DWINVER=0x0601)

    # Minimize headers
    add_definitions(-DWIN32_LEAN_AND_MEAN -DNOMINMAX)

    # Disable MSVC-specific warnings (not needed for MinGW)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
else()
    message(STATUS "Configuring for Linux/Unix")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
endif()

# Use pkg-config to find GStreamer
find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED gstreamer-1.0 gstreamer-video-1.0)

# Include and link directories from pkg-config
include_directories(${GST_INCLUDE_DIRS})
link_directories(${GST_LIBRARY_DIRS})
add_definitions(${GST_CFLAGS_OTHER})

# Add your source file(s)
add_executable(CRTCRecorder main.cpp)

# Link with GStreamer and platform-specific libraries
target_link_libraries(CRTCRecorder ${GST_LIBRARIES})

if(WIN32)
    # Windows system libraries
    target_link_libraries(CRTCRecorder
            ws2_32
            winmm
            ole32
            oleaut32
            uuid
            strmiids
    )
elseif(UNIX AND NOT APPLE)
    # Linux pthread support
    target_link_libraries(CRTCRecorder pthread)
endif()

# Output build info
message(STATUS "GStreamer found: ${GST_FOUND}")
message(STATUS "GStreamer libraries: ${GST_LIBRARIES}")
message(STATUS "GStreamer include dirs: ${GST_INCLUDE_DIRS}")
