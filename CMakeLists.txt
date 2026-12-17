# File: CMakeLists.txt
# Brief: Target-scoped CMake build configuration for c-fs.
cmake_minimum_required(VERSION 3.18...4.0)

project(c-fs VERSION 0.1.0 LANGUAGES C)

if(NOT DEFINED PROJECT_IS_TOP_LEVEL)
    string(COMPARE EQUAL "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}" PROJECT_IS_TOP_LEVEL)
endif()

# Public build options
option(CFS_HEADER_ONLY "Use c-fs as a header-only INTERFACE library" OFF)
option(CFS_LTO "Enable Link-Time Optimization (IPO/LTO)" OFF)

set(_cfs_default_install ${PROJECT_IS_TOP_LEVEL})
if(DEFINED C_FS_INSTALL)
    set(_cfs_default_install "${C_FS_INSTALL}")
elseif(CMAKE_SYSTEM_NAME STREQUAL "DOS")
    set(_cfs_default_install OFF)
endif()
option(CFS_INSTALL "Generate install and CMake package export rules for c-fs" ${_cfs_default_install})
unset(_cfs_default_install)

set(_cfs_default_shared OFF)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "DOS" AND BUILD_SHARED_LIBS)
    set(_cfs_default_shared ON)
endif()
option(CFS_BUILD_SHARED "Build c-fs as a shared library" ${_cfs_default_shared})
unset(_cfs_default_shared)

set(_cfs_default_static ON)
if(CFS_BUILD_SHARED)
    set(_cfs_default_static OFF)
endif()
option(CFS_BUILD_STATIC "Build c-fs as a static library" ${_cfs_default_static})
unset(_cfs_default_static)

if(CMAKE_SYSTEM_NAME STREQUAL "DOS")
    set(CFS_BUILD_SHARED OFF)
    set(CFS_BUILD_STATIC ON)
endif()

if(NOT CFS_HEADER_ONLY AND NOT CFS_BUILD_SHARED AND NOT CFS_BUILD_STATIC)
    message(FATAL_ERROR "At least one of CFS_BUILD_STATIC, CFS_BUILD_SHARED, or CFS_HEADER_ONLY must be ON.")
endif()

set(CFS_CHARSET "Unicode" CACHE STRING "Charset to use: Unicode, ANSI, or MBCS")
set_property(CACHE CFS_CHARSET PROPERTY STRINGS "Unicode" "ANSI" "MBCS")

set(CFS_THREADING "Multi-threaded" CACHE STRING "Threading: Multi-threaded or Single-threaded")
set_property(CACHE CFS_THREADING PROPERTY STRINGS "Multi-threaded" "Single-threaded")

set(CFS_MSVC_RTC "" CACHE STRING "MSVC Runtime Checks: RTC1, RTCs, RTCu, RTCc, or OFF")
set_property(CACHE CFS_MSVC_RTC PROPERTY STRINGS "" "RTC1" "RTCs" "RTCu" "RTCc" "OFF")

set(CFS_CRT_LINKAGE "Shared" CACHE STRING "MSVC CRT Linkage: Shared or Static")
set_property(CACHE CFS_CRT_LINKAGE PROPERTY STRINGS "Shared" "Static")

if(PROJECT_IS_TOP_LEVEL)
    option(CFS_COVERAGE "Enable code coverage instrumentation" OFF)
    option(CFS_BUILD_TESTING "Build the c-fs test suite" OFF)
endif()

# Internal build-only INTERFACE target encapsulating compiler flags, link flags, and target metadata
add_library(cfs_build_flags INTERFACE)

function(_cfs_setup_build_environment)
    foreach(_cli_var IN ITEMS
        CDD_CHARSET CDD_THREADING CDD_MSVC_RTC CDD_DEPS
        C_FS_CHARSET C_FS_THREADING C_FS_MSVC_RTC C_FS_CRT_LINKAGE C_FS_LTO C_FS_INSTALL C_FS_COVERAGE
        CFS_UNICODE CFS_BUILD_TESTS C_FS_BUILD_TESTS
        C_FS_BUILD_TESTING CFS_TESTING C_FS_TESTING c_fs_TESTING)
        if(DEFINED ${_cli_var})
            set(_cfs_cli_ack "${${_cli_var}}")
        endif()
    endforeach()

    macro(_cfs_resolve_var out_var fallback)
        set(${out_var} "${fallback}")
        foreach(_cand IN ITEMS ${ARGN})
            if(DEFINED ${_cand})
                if(NOT "${${_cand}}" STREQUAL "")
                    set(${out_var} "${${_cand}}")
                    break()
                endif()
            endif()
        endforeach()
    endmacro()

    _cfs_resolve_var(_charset_override "" CDD_CHARSET C_FS_CHARSET)
    _cfs_resolve_var(_unicode_override "" CFS_UNICODE)
    if(NOT _charset_override STREQUAL "")
        set(_charset "${_charset_override}")
    elseif(NOT _unicode_override STREQUAL "")
        if(_unicode_override)
            set(_charset "Unicode")
        else()
            set(_charset "ANSI")
        endif()
    else()
        set(_charset "${CFS_CHARSET}")
    endif()

    _cfs_resolve_var(_threading "${CFS_THREADING}" CDD_THREADING C_FS_THREADING)
    _cfs_resolve_var(_rtc "${CFS_MSVC_RTC}" CDD_MSVC_RTC C_FS_MSVC_RTC)
    _cfs_resolve_var(_crt "${CFS_CRT_LINKAGE}" C_FS_CRT_LINKAGE)

    string(TOUPPER "${_charset}" _charset_upper)
    string(TOUPPER "${_threading}" _threading_upper)
    string(TOUPPER "${_crt}" _crt_upper)

    set(_use_unicode FALSE)
    set(_use_mbcs FALSE)
    if(_charset_upper MATCHES "^(UNICODE|ON|TRUE|1)$")
        set(_use_unicode TRUE)
    elseif(_charset_upper MATCHES "^_?MBCS$")
        set(_use_mbcs TRUE)
    endif()

    set(_use_multithread FALSE)
    if(_threading_upper MATCHES "^(MULTI-THREADED|MULTITHREADED|MULTI|ON|TRUE|1)$")
        set(_use_multithread TRUE)
    endif()

    if(_use_multithread AND NOT WIN32 AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "DOS")
        set(THREADS_PREFER_PTHREAD_FLAG ON)
        find_package(Threads REQUIRED)
    endif()

    set(_enable_testing FALSE)
    if(PROJECT_IS_TOP_LEVEL AND (BUILD_TESTING OR CFS_BUILD_TESTING OR C_FS_BUILD_TESTING
       OR CFS_TESTING OR C_FS_TESTING OR c_fs_TESTING OR CFS_BUILD_TESTS OR C_FS_BUILD_TESTS))
        set(_enable_testing TRUE)
    endif()

    # Distinguish MSVC ABI driver (cl.exe / clang-cl) vs GNU-like driver (gcc / clang / AppleClang) vs OpenWatcom
    set(_is_msvc_frontend FALSE)
    set(_is_gnu_frontend FALSE)
    if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        set(_is_msvc_frontend TRUE)
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        set(_is_gnu_frontend TRUE)
    endif()

    set(_msvc_runtime "")
    set(_msvc_debug_format "")
    set(_msvc_rtc_mode FALSE)
    set(_msvc_rtc_prop "")
    set(_rtc_active FALSE)

    if(_is_msvc_frontend)
        if(MSVC_VERSION LESS 1400)
            message(WARNING "MSVC version earlier than 2005 is not officially supported.")
        endif()

        target_compile_options(cfs_build_flags INTERFACE "/W4" "/WX")

        _cfs_resolve_var(_user_crt "" CMAKE_MSVC_RUNTIME_LIBRARY)
        if(_user_crt STREQUAL "" AND (PROJECT_IS_TOP_LEVEL OR DEFINED C_FS_CRT_LINKAGE OR NOT _crt_upper STREQUAL "SHARED"))
            if(_crt_upper MATCHES "^(STATIC|MT)$")
                set(_msvc_runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>")
            else()
                set(_msvc_runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
            endif()
        endif()

        _cfs_resolve_var(_user_dbg "" CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
        if(POLICY CMP0141 AND PROJECT_IS_TOP_LEVEL AND _user_dbg STREQUAL "")
            set(_msvc_debug_format "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
        endif()

        _cfs_resolve_var(_cmp0184_default "" CMAKE_MSVC_RUNTIME_CHECKS_DEFAULT)
        string(TOUPPER "${_rtc}" _rtc_upper)
        if(_rtc_upper STREQUAL "OFF")
            if(NOT _cmp0184_default STREQUAL "")
                set(_msvc_rtc_mode TRUE)
            endif()
        elseif(NOT _rtc STREQUAL "")
            set(_rtc_active TRUE)
            string(REGEX REPLACE "^/" "" _rtc_clean "${_rtc}")
            if(_rtc_clean MATCHES "^(1|RTC1|RTCsu)$")
                set(_rtc_flag "/RTC1")
                set(_msvc_rtc_prop "StackFrameErrorCheck;UninitializedVariable")
            elseif(_rtc_clean MATCHES "^(s|RTCs)$")
                set(_rtc_flag "/RTCs")
                set(_msvc_rtc_prop "StackFrameErrorCheck")
            elseif(_rtc_clean MATCHES "^(u|RTCu)$")
                set(_rtc_flag "/RTCu")
                set(_msvc_rtc_prop "UninitializedVariable")
            elseif(_rtc_clean MATCHES "^(c|RTCc)$")
                set(_rtc_flag "/RTCc")
                set(_msvc_rtc_prop "PossibleDataLoss")
            else()
                set(_rtc_flag "/${_rtc_clean}")
            endif()

            target_compile_options(cfs_build_flags INTERFACE "/Od" "/Ob0")
            if(NOT _cmp0184_default STREQUAL "" AND NOT _msvc_rtc_prop STREQUAL "")
                set(_msvc_rtc_mode TRUE)
            else()
                target_compile_options(cfs_build_flags INTERFACE "${_rtc_flag}")
            endif()
        endif()
    elseif(_is_gnu_frontend)
        if(NOT "c_std_90" IN_LIST CMAKE_C_COMPILE_FEATURES)
            target_compile_options(cfs_build_flags INTERFACE "$<$<COMPILE_LANGUAGE:C>:-ansi>")
        endif()
        target_compile_options(cfs_build_flags INTERFACE
            -pedantic -Wall -Wextra -Werror
            -Wconversion -Wsign-conversion -Wcast-align
            -Wpointer-arith -Wcast-qual -Wshadow
            "$<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes;-Wmissing-prototypes;-Wold-style-definition;-Wdeclaration-after-statement>"
        )
        if(APPLE)
            target_compile_definitions(cfs_build_flags INTERFACE _DARWIN_C_SOURCE)
        elseif(UNIX OR CYGWIN OR EMSCRIPTEN)
            target_compile_definitions(cfs_build_flags INTERFACE _DEFAULT_SOURCE _GNU_SOURCE)
        endif()
    elseif(CMAKE_C_COMPILER_ID MATCHES "Watcom")
        target_compile_options(cfs_build_flags INTERFACE "-wx" "-we" "-d0")
        if(CMAKE_SYSTEM_NAME STREQUAL "DOS")
            target_link_options(cfs_build_flags INTERFACE "SHELL:option symfile")
        endif()
    endif()

    set(_ipo_supported FALSE)
    if((CFS_LTO OR C_FS_LTO OR CMAKE_INTERPROCEDURAL_OPTIMIZATION)
       AND NOT _rtc_active
       AND NOT (APPLE AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
       AND NOT CMAKE_C_COMPILER_ID MATCHES "Watcom"
       AND NOT CMAKE_SYSTEM_NAME STREQUAL "DOS")
        include(CheckIPOSupported)
        check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_error)
        if(NOT _ipo_supported)
            message(WARNING "IPO/LTO is not supported: ${_ipo_error}")
        endif()
    endif()
    if(_ipo_supported)
        target_compile_definitions(cfs_build_flags INTERFACE CFS_ENABLE_LTO)
    endif()

    set(_global_cov FALSE)
    if("${CMAKE_C_FLAGS};${CMAKE_C_FLAGS_DEBUG}" MATCHES "(--coverage|-fprofile-arcs|-ftest-coverage)")
        set(_global_cov TRUE)
    endif()
    if(PROJECT_IS_TOP_LEVEL AND _is_gnu_frontend AND (CFS_COVERAGE OR C_FS_COVERAGE OR _global_cov))
        include(CheckCCompilerFlag)
        check_c_compiler_flag("-fprofile-update=atomic" _has_profile_atomic)
        add_library(cfs_coverage_flags INTERFACE)
        target_compile_options(cfs_coverage_flags INTERFACE
            "--coverage"
            "$<$<BOOL:${_has_profile_atomic}>:-fprofile-update=atomic>"
        )
        target_link_options(cfs_coverage_flags INTERFACE "--coverage")
        set_target_properties(cfs_coverage_flags PROPERTIES _cfs_global_cov "${_global_cov}")
    endif()

    set_target_properties(cfs_build_flags PROPERTIES
        _cfs_unicode "${_use_unicode}"
        _cfs_mbcs "${_use_mbcs}"
        _cfs_multithread "${_use_multithread}"
        _cfs_enable_testing "${_enable_testing}"
        _cfs_msvc_runtime "${_msvc_runtime}"
        _cfs_msvc_debug_format "${_msvc_debug_format}"
        _cfs_msvc_rtc_mode "${_msvc_rtc_mode}"
        _cfs_msvc_rtc "${_msvc_rtc_prop}"
        _cfs_ipo "${_ipo_supported}"
    )
endfunction()
_cfs_setup_build_environment()

# Target-scoped helper functions
function(cfs_apply_target_defaults target_name)
    if(PROJECT_IS_TOP_LEVEL)
        set_target_properties(${target_name} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
            ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        )
    endif()

    if("c_std_90" IN_LIST CMAKE_C_COMPILE_FEATURES)
        set_target_properties(${target_name} PROPERTIES
            C_STANDARD 90
            C_STANDARD_REQUIRED ON
            C_EXTENSIONS OFF
        )
    endif()

    get_target_property(_msvc_runtime cfs_build_flags _cfs_msvc_runtime)
    if(_msvc_runtime)
        set_property(TARGET ${target_name} PROPERTY MSVC_RUNTIME_LIBRARY "${_msvc_runtime}")
    endif()

    get_target_property(_msvc_debug_format cfs_build_flags _cfs_msvc_debug_format)
    if(_msvc_debug_format)
        set_property(TARGET ${target_name} PROPERTY MSVC_DEBUG_INFORMATION_FORMAT "${_msvc_debug_format}")
    endif()

    get_target_property(_msvc_rtc_mode cfs_build_flags _cfs_msvc_rtc_mode)
    if(_msvc_rtc_mode)
        get_target_property(_msvc_rtc cfs_build_flags _cfs_msvc_rtc)
        if(NOT _msvc_rtc)
            set(_msvc_rtc "")
        endif()
        set_property(TARGET ${target_name} PROPERTY MSVC_RUNTIME_CHECKS "${_msvc_rtc}")
    endif()

    get_target_property(_ipo cfs_build_flags _cfs_ipo)
    set_property(TARGET ${target_name} PROPERTY INTERPROCEDURAL_OPTIMIZATION ${_ipo})

    target_link_libraries(${target_name} PRIVATE $<BUILD_INTERFACE:cfs_build_flags>)
endfunction()

function(cfs_configure_library target_name)
    get_target_property(_target_type ${target_name} TYPE)
    if(_target_type STREQUAL "INTERFACE_LIBRARY")
        set(_pub INTERFACE)
        set(_priv INTERFACE)
    else()
        set(_pub PUBLIC)
        set(_priv PRIVATE)
        cfs_apply_target_defaults(${target_name})
    endif()

    target_include_directories(${target_name} ${_pub}
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
    )
    if(NOT _target_type STREQUAL "INTERFACE_LIBRARY")
        target_include_directories(${target_name} PRIVATE
            "${PROJECT_SOURCE_DIR}/src"
        )
    endif()

    if(_target_type STREQUAL "SHARED_LIBRARY")
        target_compile_definitions(${target_name}
            PRIVATE CFS_EXPORTS
            PUBLIC CFS_BUILD_SHARED
        )
        set_target_properties(${target_name} PROPERTIES
            C_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON
            VERSION ${PROJECT_VERSION}
            SOVERSION ${PROJECT_VERSION_MAJOR}
        )
    endif()

    if(MINGW)
        target_compile_definitions(${target_name} ${_pub} __USE_MINGW_ANSI_STDIO=1)
    endif()

    get_target_property(_use_unicode cfs_build_flags _cfs_unicode)
    get_target_property(_use_mbcs cfs_build_flags _cfs_mbcs)
    if(_use_unicode)
        target_compile_definitions(${target_name} ${_pub} CFS_UNICODE)
    elseif(WIN32 AND _use_mbcs)
        target_compile_definitions(${target_name} ${_priv} _MBCS)
    endif()

    get_target_property(_use_multithread cfs_build_flags _cfs_multithread)
    if(_use_multithread)
        target_compile_definitions(${target_name} ${_pub} CFS_MULTITHREADED)
        if(EMSCRIPTEN)
            target_compile_options(${target_name} ${_pub} "-pthread")
            target_link_options(${target_name} ${_pub} "-pthread")
        endif()
        if(TARGET Threads::Threads)
            target_link_libraries(${target_name} ${_priv} Threads::Threads)
        endif()
    endif()
endfunction()

set(CFS_SOURCES
    "${PROJECT_SOURCE_DIR}/src/cfs.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_path.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_path_lex.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_fs_status.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_fs_ops.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_dir.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_runtime.c"
    "${PROJECT_SOURCE_DIR}/src/cfs_ipc.c"
)

function(cfs_add_compiled_library target_name)
    if(CFS_BUILD_SHARED)
        add_library(${target_name} SHARED ${CFS_SOURCES})
    else()
        add_library(${target_name} STATIC ${CFS_SOURCES})
    endif()
    cfs_configure_library(${target_name})
endfunction()

# Primary library target
if(CFS_HEADER_ONLY)
    add_library(cfs INTERFACE)
    cfs_configure_library(cfs)
else()
    cfs_add_compiled_library(cfs)

    if(TARGET cfs_coverage_flags)
        get_target_property(_enable_testing cfs_build_flags _cfs_enable_testing)
        get_target_property(_global_cov cfs_coverage_flags _cfs_global_cov)
        if(_enable_testing)
            if(_global_cov)
                target_link_options(cfs PUBLIC $<BUILD_INTERFACE:$<TARGET_PROPERTY:cfs_coverage_flags,INTERFACE_LINK_OPTIONS>>)
                if(UNIX AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
                    target_compile_options(cfs PRIVATE "-fprofile-note=/dev/null" "-fprofile-dir=/tmp")
                endif()
            endif()
        else()
            target_link_libraries(cfs PUBLIC $<BUILD_INTERFACE:cfs_coverage_flags>)
        endif()
    endif()
endif()

if(NOT TARGET cfs::cfs)
    add_library(cfs::cfs ALIAS cfs)
endif()

# Install & CMake package config export rules
function(_cfs_install_package)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    set(_config_dest "${CMAKE_INSTALL_LIBDIR}/cmake/cfs")
    set(_CFS_NEEDS_THREADS_DEPENDENCY FALSE)
    if(TARGET Threads::Threads AND (CFS_HEADER_ONLY OR NOT CFS_BUILD_SHARED))
        set(_CFS_NEEDS_THREADS_DEPENDENCY TRUE)
    endif()

    install(TARGETS cfs
        EXPORT cfs-targets
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    install(EXPORT cfs-targets
        FILE cfs-targets.cmake
        NAMESPACE cfs::
        DESTINATION "${_config_dest}"
    )

    configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/cfsConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/cfsConfig.cmake"
        INSTALL_DESTINATION "${_config_dest}"
    )

    set(_arch_opt "")
    if(CFS_HEADER_ONLY)
        set(_arch_opt ARCH_INDEPENDENT)
    endif()
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/cfsConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
        ${_arch_opt}
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/cfsConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/cfsConfigVersion.cmake"
        DESTINATION "${_config_dest}"
    )
endfunction()

if(CFS_INSTALL)
    _cfs_install_package()
endif()

# Top-level test suite
get_target_property(_cfs_do_test cfs_build_flags _cfs_enable_testing)
if(_cfs_do_test)
    if(NOT DEFINED BUILD_TESTING)
        set(BUILD_TESTING ON)
    endif()
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
unset(_cfs_do_test)
