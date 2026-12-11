
cmake_minimum_required(VERSION 3.20)
project(fateInjector VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)

# Для совместимости с вложенным wxWidgets CMake под CMake 4.x
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(wxBUILD_SHARED OFF CACHE BOOL "OFF for static library!" FORCE) # force wxWidgets to use static library
mark_as_advanced(wxBUILD_SHARED)

set(fate_cpu "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
if (NOT fate_cpu)
    set(fate_cpu "${CMAKE_SYSTEM_PROCESSOR}")
endif ()
string(TOLOWER "${fate_cpu}" fate_cpu)
if (fate_cpu MATCHES "^(arm64|aarch64)$")
    set(fate_arch ARM64)
elseif (fate_cpu MATCHES "^(arm|armv7|arm32)$")
    set(fate_arch ARM32)
elseif (CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(fate_arch x86)
else ()
    set(fate_arch x64)
endif ()

if (fate_arch STREQUAL "x86")
    # Set these before adding either the app or the bundled wxWidgets targets.
    add_compile_definitions(WINVER=0x0601 _WIN32_WINNT=0x0601)
endif ()

add_executable(fateInjector WIN32)
set_target_properties(fateInjector PROPERTIES OUTPUT_NAME "fateInjector_${fate_arch}")
if (fate_arch STREQUAL "x86")
    # Keep the caller's console while retaining the application's wx WinMain.
    set_property(TARGET fateInjector PROPERTY WIN32_EXECUTABLE FALSE)
endif ()
add_subdirectory(src)

if (MSVC)
    # Win32 (x86) stays asInvoker so CLI can run from the same console and inject
    # a same-user Win32Craft process. UWP/ARM still asks for admin (SeDebug).
    if (fate_arch STREQUAL "x86")
        set_target_properties(fateInjector PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,6.01 /ENTRY:WinMainCRTStartup /level='asInvoker' /uiAccess='false'")
    else ()
        set_target_properties(fateInjector PROPERTIES LINK_FLAGS "/level='requireAdministrator' /uiAccess='false'")
    endif ()
elseif (MINGW)
    # Bundle the compiler's C++ runtime with the executable.
    target_link_options(fateInjector PRIVATE -static)
    if (fate_arch STREQUAL "x86")
        target_link_options(fateInjector PRIVATE
            -Wl,--entry,_WinMainCRTStartup
            -Wl,--major-os-version,6,--minor-os-version,1
            -Wl,--major-subsystem-version,6,--minor-subsystem-version,1)
    endif ()
endif ()

# Отключаем встроенный libtiff в wxWidgets: для ARM32 он сейчас конфликтует с типами int64/uint64
set(wxUSE_LIBTIFF OFF CACHE BOOL "Disable built-in libtiff (not needed for this app)" FORCE)

add_subdirectory(wxWidgets-3.2.0)

target_link_libraries(fateInjector wx::net wx::core wx::base)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})

