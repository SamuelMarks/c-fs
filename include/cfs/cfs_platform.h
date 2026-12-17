/**
 * \file cfs_platform.h
 * \brief Platform detection, visibility macros, core types, error codes, and
 * memory allocators.
 */
#ifndef CFS_PLATFORM_H
#define CFS_PLATFORM_H

/* clang-format off */
#include <stddef.h>
#include "cfs/log.h"
#include "cfs/no_discard.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Phase 3: Platform & Compiler Detection Macros */

/* 22-25. OS Detection */
#if defined(_WIN32) || defined(_WIN64)
/** @brief Indicates a Microsoft Windows target platform. */
#define CFS_OS_WINDOWS
#elif defined(__EMSCRIPTEN__)
/** @brief Indicates an Emscripten WebAssembly target platform. */
#define CFS_OS_EMSCRIPTEN
#elif defined(__linux__)
/** @brief Indicates a Linux target platform. */
#define CFS_OS_LINUX
#elif defined(__APPLE__) && defined(__MACH__)
/** @brief Indicates an Apple macOS/Darwin target platform. */
#define CFS_OS_MACOS
#elif defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) ||   \
    defined(__bsdi__) || defined(__DragonFly__)
/** @brief Indicates a BSD target platform. */
#define CFS_OS_BSD
#elif (defined(__WATCOMC__) && defined(__DOS__)) || defined(__MSDOS__) ||      \
    defined(_MSDOS) || defined(__DOS__)
/** @brief Indicates an MS-DOS / Watcom target platform. */
#define CFS_OS_DOS
#else
/* Unknown OS fallback (assume POSIX by default if needed) */
#endif

/* 29-30. Environment Detection */
#if defined(__MINGW32__) || defined(__MINGW64__)
/** @brief Indicates a MinGW toolchain environment. */
#define CFS_ENV_MINGW
#elif defined(__CYGWIN__)
/** @brief Indicates a Cygwin toolchain environment. */
#define CFS_ENV_CYGWIN
#endif

/* 26-28. Compiler Detection */
#if defined(_MSC_VER)
/** @brief Indicates the Microsoft Visual C++ compiler version. */
#define CFS_COMPILER_MSVC _MSC_VER
#elif defined(__clang__)
/** @brief Indicates the Clang major compiler version. */
#define CFS_COMPILER_CLANG __clang_major__
#elif defined(__GNUC__) || defined(__GNUG__)
/** @brief Indicates the GCC major compiler version. */
#define CFS_COMPILER_GCC __GNUC__
#else
/* Unknown Compiler */
#endif
/* Phase 4: Distribution Modes Scaffolding */

/* 31. Implement CFS_API macro */
#if defined(CFS_OS_WINDOWS) || defined(__CYGWIN__)
#if defined(CFS_BUILD_SHARED)
#if defined(CFS_EXPORTS)
/** @brief Symbol export visibility annotation for shared builds. */
#define CFS_API __declspec(dllexport)
#else
/** @brief Symbol import visibility annotation for shared builds. */
#define CFS_API __declspec(dllimport)
#endif
#else
/** @brief Symbol visibility annotation for static builds. */
#define CFS_API
#endif
#else
#if defined(CFS_BUILD_SHARED) && defined(__GNUC__) && __GNUC__ >= 4
/** @brief Symbol export visibility annotation for ELF/Mach-O shared builds. */
#define CFS_API __attribute__((visibility("default")))
#else
/** @brief Default symbol visibility annotation. */
#define CFS_API
#endif
#endif

/* 32. Implement CFS_INLINE macro */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
/** @brief Cross-platform inline function specifier. */
#define CFS_INLINE inline
#elif defined(__GNUC__)
/** @brief Cross-platform inline function specifier. */
#define CFS_INLINE __inline__
#elif defined(_MSC_VER)
/** @brief Cross-platform inline function specifier. */
#define CFS_INLINE __inline
#else
/** @brief Cross-platform inline function specifier fallback for C89. */
#define CFS_INLINE static
#endif

/* 37. Thread-local storage macros */
#if defined(CFS_MULTITHREADED)
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L &&                \
    !defined(__STDC_NO_THREADS__)
/** @brief Thread-local storage qualifier. */
#define CFS_THREAD_LOCAL _Thread_local
#elif defined(CFS_COMPILER_MSVC)
/** @brief Thread-local storage qualifier. */
#define CFS_THREAD_LOCAL __declspec(thread)
#elif defined(CFS_COMPILER_GCC) || defined(CFS_COMPILER_CLANG)
/** @brief Thread-local storage qualifier. */
#define CFS_THREAD_LOCAL __thread
#else
/** @brief Thread-local storage qualifier fallback. */
#define CFS_THREAD_LOCAL
#endif
#else
/** @brief Single-threaded storage qualifier fallback. */
#define CFS_THREAD_LOCAL
#endif

/* 39. LTO Attribute Macros */
#if defined(CFS_ENABLE_LTO) &&                                                 \
    (defined(CFS_COMPILER_GCC) || defined(CFS_COMPILER_CLANG))
/** @brief Marks symbols externally visible under link-time optimization. */
#define CFS_EXTERNALLY_VISIBLE __attribute__((externally_visible))
#else
/** @brief Fallback LTO external visibility macro. */
#define CFS_EXTERNALLY_VISIBLE
#endif

/* Phase 5: Memory & Core Types */

#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
/** @brief Native path character type (`wchar_t` on Windows Unicode). */
typedef wchar_t cfs_char_t;
/** @brief Character literal wrapper matching `cfs_char_t`. */
#define CFS_CHAR(c) L##c
/** @brief String literal wrapper matching `cfs_char_t`. */
#define CFS_STR(s) L##s
#else
/** @brief Native path character type (`char` on POSIX and ANSI builds). */
typedef char cfs_char_t;
/** @brief Character literal wrapper matching `cfs_char_t`. */
#define CFS_CHAR(c) c
/** @brief String literal wrapper matching `cfs_char_t`. */
#define CFS_STR(s) s
#endif

/** @brief Boolean type strictly mapping to C89 integers. */
typedef int cfs_bool;
/** @brief Boolean true constant. */
#define cfs_true 1
/** @brief Boolean false constant. */
#define cfs_false 0

/** @brief Size type mapping to standard `size_t`. */
typedef size_t cfs_size_t;

/* 49. Define system-specific maximum path length macros */
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
#ifndef CFS_MAX_PATH
/** @brief Platform default maximum path buffer length. */
#define CFS_MAX_PATH 260
#endif
#else
#ifndef CFS_MAX_PATH
/** @brief Platform default maximum path buffer length. */
#define CFS_MAX_PATH 4096
#endif
#endif

/* Format Specifiers Abstractions */
#if defined(_MSC_VER)
/** @brief Signed 64-bit integer printf format specifier. */
#define CFS_NUM_FORMAT "%I64d"
/** @brief Unsigned 64-bit integer printf format specifier. */
#define CFS_UNUM_FORMAT "%I64u"
#elif defined(__LP64__) || defined(_LP64)
/** @brief Signed 64-bit integer printf format specifier on LP64 C89. */
#define CFS_NUM_FORMAT "%ld"
/** @brief Unsigned 64-bit integer printf format specifier on LP64 C89. */
#define CFS_UNUM_FORMAT "%lu"
#elif defined(__GNUC__) || defined(__clang__)
/** @brief Signed 64-bit integer printf format specifier on LLP64/ILP32. */
#define CFS_NUM_FORMAT "%lld"
/** @brief Unsigned 64-bit integer printf format specifier on LLP64/ILP32. */
#define CFS_UNUM_FORMAT "%llu"
#else
/** @brief Signed integer printf format specifier on C89 targets. */
#define CFS_NUM_FORMAT "%ld"
/** @brief Unsigned integer printf format specifier on C89 targets. */
#define CFS_UNUM_FORMAT "%lu"
#endif

#if defined(_MSC_VER)
/** @brief Unsigned maximum-width integer matching `std::uintmax_t`. */
typedef unsigned __int64 cfs_uintmax_t;
/** @brief File modification timestamp integer type. */
typedef __int64 cfs_file_time_type;
#elif defined(__LP64__) || defined(_LP64)
/** @brief Unsigned maximum-width integer matching `std::uintmax_t`. */
typedef unsigned long cfs_uintmax_t;
/** @brief File modification timestamp integer type. */
typedef long cfs_file_time_type;
#elif defined(__GNUC__) || defined(__clang__)
/** @brief Unsigned maximum-width integer matching `std::uintmax_t`. */
__extension__ typedef unsigned long long cfs_uintmax_t;
/** @brief File modification timestamp integer type. */
__extension__ typedef long long cfs_file_time_type;
#else
/** @brief Unsigned maximum-width integer matching `std::uintmax_t`. */
typedef unsigned long cfs_uintmax_t;
/** @brief File modification timestamp integer type. */
typedef long cfs_file_time_type;
#endif

/** \brief POSIX-compatible error code enumeration for c-fs operations. */
typedef enum CFS_NO_DISCARD_TYPE cfs_errc {
  /** \brief Represents the cfs_errc_success enumerator or field data. */
  cfs_errc_success = 0,
  /** \brief Represents the cfs_errc_address_family_not_supported enumerator or
     field data. */
  cfs_errc_address_family_not_supported,
  /** \brief Represents the cfs_errc_address_in_use enumerator or field data. */
  cfs_errc_address_in_use,
  /** \brief Represents the cfs_errc_address_not_available enumerator or field
     data. */
  cfs_errc_address_not_available,
  /** \brief Represents the cfs_errc_already_connected enumerator or field data.
   */
  cfs_errc_already_connected,
  /** \brief Represents the cfs_errc_argument_list_too_long enumerator or field
     data. */
  cfs_errc_argument_list_too_long,
  /** \brief Represents the cfs_errc_argument_out_of_domain enumerator or field
     data. */
  cfs_errc_argument_out_of_domain,
  /** \brief Represents the cfs_errc_bad_address enumerator or field data. */
  cfs_errc_bad_address,
  /** \brief Represents the cfs_errc_bad_file_descriptor enumerator or field
     data. */
  cfs_errc_bad_file_descriptor,
  /** \brief Represents the cfs_errc_bad_message enumerator or field data. */
  cfs_errc_bad_message,
  /** \brief Represents the cfs_errc_broken_pipe enumerator or field data. */
  cfs_errc_broken_pipe,
  /** \brief Represents the cfs_errc_connection_aborted enumerator or field
     data. */
  cfs_errc_connection_aborted,
  /** \brief Represents the cfs_errc_connection_already_in_progress enumerator
     or field data. */
  cfs_errc_connection_already_in_progress,
  /** \brief Represents the cfs_errc_connection_refused enumerator or field
     data. */
  cfs_errc_connection_refused,
  /** \brief Represents the cfs_errc_connection_reset enumerator or field data.
   */
  cfs_errc_connection_reset,
  /** \brief Represents the cfs_errc_cross_device_link enumerator or field data.
   */
  cfs_errc_cross_device_link,
  /** \brief Represents the cfs_errc_destination_address_required enumerator or
     field data. */
  cfs_errc_destination_address_required,
  /** \brief Represents the cfs_errc_device_or_resource_busy enumerator or field
     data. */
  cfs_errc_device_or_resource_busy,
  /** \brief Represents the cfs_errc_directory_not_empty enumerator or field
     data. */
  cfs_errc_directory_not_empty,
  /** \brief Represents the cfs_errc_executable_format_error enumerator or field
     data. */
  cfs_errc_executable_format_error,
  /** \brief Represents the cfs_errc_file_exists enumerator or field data. */
  cfs_errc_file_exists,
  /** \brief Represents the cfs_errc_file_too_large enumerator or field data. */
  cfs_errc_file_too_large,
  /** \brief Represents the cfs_errc_filename_too_long enumerator or field data.
   */
  cfs_errc_filename_too_long,
  /** \brief Represents the cfs_errc_function_not_supported enumerator or field
     data. */
  cfs_errc_function_not_supported,
  /** \brief Represents the cfs_errc_host_unreachable enumerator or field data.
   */
  cfs_errc_host_unreachable,
  /** \brief Represents the cfs_errc_identifier_removed enumerator or field
     data. */
  cfs_errc_identifier_removed,
  /** \brief Represents the cfs_errc_illegal_byte_sequence enumerator or field
     data. */
  cfs_errc_illegal_byte_sequence,
  /** \brief Represents the cfs_errc_inappropriate_io_control_operation
     enumerator or field data. */
  cfs_errc_inappropriate_io_control_operation,
  /** \brief Represents the cfs_errc_interrupted enumerator or field data. */
  cfs_errc_interrupted,
  /** \brief Represents the cfs_errc_invalid_argument enumerator or field data.
   */
  cfs_errc_invalid_argument,
  /** \brief Represents the cfs_errc_invalid_seek enumerator or field data. */
  cfs_errc_invalid_seek,
  /** \brief Represents the cfs_errc_io_error enumerator or field data. */
  cfs_errc_io_error,
  /** \brief Represents the cfs_errc_is_a_directory enumerator or field data. */
  cfs_errc_is_a_directory,
  /** \brief Represents the cfs_errc_message_size enumerator or field data. */
  cfs_errc_message_size,
  /** \brief Represents the cfs_errc_network_down enumerator or field data. */
  cfs_errc_network_down,
  /** \brief Represents the cfs_errc_network_reset enumerator or field data. */
  cfs_errc_network_reset,
  /** \brief Represents the cfs_errc_network_unreachable enumerator or field
     data. */
  cfs_errc_network_unreachable,
  /** \brief Represents the cfs_errc_no_buffer_space enumerator or field data.
   */
  cfs_errc_no_buffer_space,
  /** \brief Represents the cfs_errc_no_child_process enumerator or field data.
   */
  cfs_errc_no_child_process,
  /** \brief Represents the cfs_errc_no_link enumerator or field data. */
  cfs_errc_no_link,
  /** \brief Represents the cfs_errc_no_lock_available enumerator or field data.
   */
  cfs_errc_no_lock_available,
  /** \brief Represents the cfs_errc_no_message_available enumerator or field
     data. */
  cfs_errc_no_message_available,
  /** \brief Represents the cfs_errc_no_message enumerator or field data. */
  cfs_errc_no_message,
  /** \brief Represents the cfs_errc_no_protocol_option enumerator or field
     data. */
  cfs_errc_no_protocol_option,
  /** \brief Represents the cfs_errc_no_space_on_device enumerator or field
     data. */
  cfs_errc_no_space_on_device,
  /** \brief Represents the cfs_errc_no_stream_resources enumerator or field
     data. */
  cfs_errc_no_stream_resources,
  /** \brief Represents the cfs_errc_no_such_device_or_address enumerator or
     field data. */
  cfs_errc_no_such_device_or_address,
  /** \brief Represents the cfs_errc_no_such_device enumerator or field data. */
  cfs_errc_no_such_device,
  /** \brief Represents the cfs_errc_no_such_file_or_directory enumerator or
     field data. */
  cfs_errc_no_such_file_or_directory,
  /** \brief Represents the cfs_errc_no_such_process enumerator or field data.
   */
  cfs_errc_no_such_process,
  /** \brief Represents the cfs_errc_not_a_directory enumerator or field data.
   */
  cfs_errc_not_a_directory,
  /** \brief Represents the cfs_errc_not_a_socket enumerator or field data. */
  cfs_errc_not_a_socket,
  /** \brief Represents the cfs_errc_not_a_stream enumerator or field data. */
  cfs_errc_not_a_stream,
  /** \brief Represents the cfs_errc_not_connected enumerator or field data. */
  cfs_errc_not_connected,
  /** \brief Represents the cfs_errc_not_enough_memory enumerator or field data.
   */
  cfs_errc_not_enough_memory,
  /** \brief Represents the cfs_errc_not_supported enumerator or field data. */
  cfs_errc_not_supported,
  /** \brief Represents the cfs_errc_operation_canceled enumerator or field
     data. */
  cfs_errc_operation_canceled,
  /** \brief Represents the cfs_errc_operation_in_progress enumerator or field
     data. */
  cfs_errc_operation_in_progress,
  /** \brief Represents the cfs_errc_operation_not_permitted enumerator or field
     data. */
  cfs_errc_operation_not_permitted,
  /** \brief Represents the cfs_errc_operation_not_supported enumerator or field
     data. */
  cfs_errc_operation_not_supported,
  /** \brief Represents the cfs_errc_operation_would_block enumerator or field
     data. */
  cfs_errc_operation_would_block,
  /** \brief Represents the cfs_errc_owner_dead enumerator or field data. */
  cfs_errc_owner_dead,
  /** \brief Represents the cfs_errc_permission_denied enumerator or field data.
   */
  cfs_errc_permission_denied,
  /** \brief Represents the cfs_errc_protocol_error enumerator or field data. */
  cfs_errc_protocol_error,
  /** \brief Represents the cfs_errc_protocol_not_supported enumerator or field
     data. */
  cfs_errc_protocol_not_supported,
  /** \brief Represents the cfs_errc_read_only_file_system enumerator or field
     data. */
  cfs_errc_read_only_file_system,
  /** \brief Represents the cfs_errc_resource_deadlock_would_occur enumerator or
     field data. */
  cfs_errc_resource_deadlock_would_occur,
  /** \brief Represents the cfs_errc_resource_unavailable_try_again enumerator
     or field data. */
  cfs_errc_resource_unavailable_try_again,
  /** \brief Represents the cfs_errc_result_out_of_range enumerator or field
     data. */
  cfs_errc_result_out_of_range,
  /** \brief Represents the cfs_errc_state_not_recoverable enumerator or field
     data. */
  cfs_errc_state_not_recoverable,
  /** \brief Represents the cfs_errc_stream_timeout enumerator or field data. */
  cfs_errc_stream_timeout,
  /** \brief Represents the cfs_errc_text_file_busy enumerator or field data. */
  cfs_errc_text_file_busy,
  /** \brief Represents the cfs_errc_timed_out enumerator or field data. */
  cfs_errc_timed_out,
  /** \brief Represents the cfs_errc_too_many_files_open_in_system enumerator or
     field data. */
  cfs_errc_too_many_files_open_in_system,
  /** \brief Represents the cfs_errc_too_many_files_open enumerator or field
     data. */
  cfs_errc_too_many_files_open,
  /** \brief Represents the cfs_errc_too_many_links enumerator or field data. */
  cfs_errc_too_many_links,
  /** \brief Represents the cfs_errc_too_many_symbolic_link_levels enumerator or
     field data. */
  cfs_errc_too_many_symbolic_link_levels,
  /** \brief Represents the cfs_errc_value_too_large enumerator or field data.
   */
  cfs_errc_value_too_large,
  /** \brief Represents the cfs_errc_wrong_protocol_type enumerator or field
     data. */
  cfs_errc_wrong_protocol_type,
  /** \brief Unknown error. */ cfs_errc_unknown_error
} cfs_errc CFS_NO_DISCARD_TYPEDEF;

/** \brief Global Out-Of-Memory Error Fallback Hook type. */
typedef void (*cfs_oom_handler_t)(void);

/**
 * \brief Registers a global callback hook to trigger when dynamic memory
 * allocation fails.
 *
 * \param handler Pointer to the handler function, or NULL to clear.
 */
CFS_API void cfs_set_oom_handler(cfs_oom_handler_t handler);
/**
 * \brief Allocates memory using the internal allocator or fallback OS
 * mechanism.
 *
 * \param size Number of bytes to allocate.
 * \param out Pointer to store the result of the malloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_malloc(cfs_size_t size, void **out);
/**
 * \brief Frees previously allocated memory.
 *
 * \param ptr Pointer to the memory block to deallocate.
 */
CFS_API void cfs_free(void *ptr);
/**
 * \brief Reallocates an existing memory block to a new size.
 *
 * \param ptr Argument representing the target resource.
 * \param new_size The new requested size in bytes.
 * \param out Pointer to store the result of the realloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_realloc(void *ptr, cfs_size_t new_size,
                                            void **out);
/**
 * \brief Allocates zero-initialized memory for an array of elements.
 *
 * \param num Number of elements to allocate.
 * \param size Argument representing the target resource.
 * \param out Pointer to store the result of the calloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_calloc(cfs_size_t num, cfs_size_t size,
                                           void **out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_PLATFORM_H */
