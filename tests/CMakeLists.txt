# File: tests/CMakeLists.txt
# Brief: Target-scoped CMake build configuration for c-fs tests.

include(FetchContent)
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_GREATEST
   AND EXISTS "${PROJECT_SOURCE_DIR}/../greatest/greatest.h")
    message(STATUS "Fetching greatest from local directory")
    FetchContent_Declare(
        greatest
        SOURCE_DIR "${PROJECT_SOURCE_DIR}/../greatest"
    )
else()
    FetchContent_Declare(
        greatest
        URL https://raw.githubusercontent.com/SamuelMarks/greatest/master/greatest.h
        DOWNLOAD_NO_EXTRACT TRUE
    )
endif()
FetchContent_MakeAvailable(greatest)

add_library(cfs_greatest INTERFACE)
target_include_directories(cfs_greatest SYSTEM INTERFACE "${greatest_SOURCE_DIR}")

function(cfs_add_test_executable target_name)
    add_executable(${target_name} ${ARGN})
    cfs_apply_target_defaults(${target_name})
    target_include_directories(${target_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    if(CFS_HEADER_ONLY)
        target_sources(${target_name} PRIVATE ${CFS_SOURCES})
        target_include_directories(${target_name} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    endif()

    if(EMSCRIPTEN)
        target_link_options(${target_name} PRIVATE
            "-sASYNCIFY"
            "-sINITIAL_MEMORY=67108864"
            "-sNODERAWFS=1"
        )
    endif()

    add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

cfs_add_test_executable(cfs_test
    test_main.c
    test_core_ops.c
    test_oom_edge.c
    test_fs_parity.c
    test_dir_async.c
    test_interop_predef.c
    test_interop_before.c
    test_interop_after.c
)
target_compile_definitions(cfs_test PRIVATE CFS_ENABLE_FAULT_INJECTION)
target_link_libraries(cfs_test PRIVATE cfs_greatest)

cfs_add_test_executable(cfs_cleanup_test
    test_cleanup.c
)
target_compile_definitions(cfs_cleanup_test PRIVATE CFS_ENABLE_FAULT_INJECTION)
target_link_libraries(cfs_cleanup_test PRIVATE cfs_greatest)

if(CFS_HEADER_ONLY)
    target_link_libraries(cfs_test PRIVATE cfs::cfs)
    target_link_libraries(cfs_cleanup_test PRIVATE cfs::cfs)
    if(TARGET cfs_coverage_flags)
        target_link_libraries(cfs_test PRIVATE cfs_coverage_flags)
        target_link_libraries(cfs_cleanup_test PRIVATE cfs_coverage_flags)
    endif()
else()
    # Dedicated fault-injected library target (named without "test" so Valgrind
    # discovery ignores shared .so/.dylib/.dll files) rather than mutating `cfs`.
    cfs_add_compiled_library(cfs_fi)
    target_compile_definitions(cfs_fi PRIVATE CFS_ENABLE_FAULT_INJECTION)
    if(TARGET cfs_coverage_flags)
        target_compile_options(cfs_fi PRIVATE $<TARGET_PROPERTY:cfs_coverage_flags,INTERFACE_COMPILE_OPTIONS>)
        target_link_options(cfs_fi PUBLIC $<TARGET_PROPERTY:cfs_coverage_flags,INTERFACE_LINK_OPTIONS>)
    endif()
    target_link_libraries(cfs_test PRIVATE cfs_fi)
    target_link_libraries(cfs_cleanup_test PRIVATE cfs_fi)
endif()

if(TARGET cfs_coverage_flags)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/clean_gcda.cmake"
        "file(GLOB_RECURSE _gcda \"${CMAKE_BINARY_DIR}/*.gcda\")\n"
        "if(_gcda)\n"
        "    file(REMOVE \${_gcda})\n"
        "endif()\n"
    )
    add_custom_command(TARGET cfs_test POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_BINARY_DIR}/clean_gcda.cmake"
        VERBATIM
    )
    add_custom_command(TARGET cfs_cleanup_test POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_BINARY_DIR}/clean_gcda.cmake"
        VERBATIM
    )
endif()

# Optional C++ header interoperability test (verifies <sal.h>, extern "C" safety,
# and linking against the unmodified production `cfs::cfs` target)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "DOS")
    if(NOT CMAKE_CXX_COMPILER)
        include(CheckLanguage)
        check_language(CXX)
    endif()
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
        if(CMAKE_CXX_COMPILER_ID STREQUAL CMAKE_C_COMPILER_ID)
            cfs_add_test_executable(cfs_cxx_interop_test test_interop_cxx.cpp)
            target_link_libraries(cfs_cxx_interop_test PRIVATE cfs::cfs)

            if(CFS_HEADER_ONLY AND TARGET cfs_coverage_flags)
                get_target_property(_cfs_global_cov cfs_coverage_flags _cfs_global_cov)
                if(_cfs_global_cov)
                    target_link_options(cfs_cxx_interop_test PRIVATE $<TARGET_PROPERTY:cfs_coverage_flags,INTERFACE_LINK_OPTIONS>)
                    if(UNIX AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
                        target_compile_options(cfs_cxx_interop_test PRIVATE "-fprofile-note=/dev/null" "-fprofile-dir=/tmp")
                    endif()
                endif()
                unset(_cfs_global_cov)
            endif()
        endif()
    endif()
endif()
