cmake_minimum_required(VERSION 3.20)
project(FateInjectorTest LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

# Output everything into one folder, so it's easy to locate the DLL/EXE.
set(TEST_OUT_DIR "${CMAKE_BINARY_DIR}/out")
file(MAKE_DIRECTORY "${TEST_OUT_DIR}")

add_executable(TestHost host/main.cpp)
set_target_properties(TestHost PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${TEST_OUT_DIR}"
    # Ensure we build a console app (avoid WinMain/GUI subsystem issues).
    LINK_FLAGS "-Wl,--subsystem,console"
)

add_library(FateInjectorTestDLL SHARED dll/main.cpp)
set_target_properties(FateInjectorTestDLL PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${TEST_OUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${TEST_OUT_DIR}"
)

