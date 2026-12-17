/**
 * \file cfs_string_error.h
 * \brief Safe CRT macros, string utilities, charset conversions, and OS error
 * codes.
 */
#ifndef CFS_STRING_ERROR_H
#define CFS_STRING_ERROR_H

/* clang-format off */
#include "cfs/cfs_platform.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Phase 6: String Handling & Charsets */

/** \brief 51-54. Native string handling abstractions */
/**
 * \brief Computes the length of a string safely.
 *
 * \param str The null-terminated string to evaluate.
 * \param out Pointer to store the result of the strlen operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strlen(const cfs_char_t *str,
                                           cfs_size_t *out);
/**
 * \brief Copies a string into a destination buffer safely.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \param out Pointer to store the result of the strcpy operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcpy(cfs_char_t *dest,
                                           const cfs_char_t *src,
                                           cfs_char_t **out);
/**
 * \brief Copies up to n characters of a string into a destination buffer.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \param n The maximum number of characters to copy.
 * \param out Pointer to store the result of the strncpy operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strncpy(cfs_char_t *dest,
                                            const cfs_char_t *src, cfs_size_t n,
                                            cfs_char_t **out);
/**
 * \brief Concatenates two strings safely.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \param out Pointer to store the result of the strcat operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcat(cfs_char_t *dest,
                                           const cfs_char_t *src,
                                           cfs_char_t **out);
/**
 * \brief Compares two strings lexicographically.
 *
 * \param lhs The left-hand side string for comparison.
 * \param rhs The right-hand side string for comparison.
 * \param out Pointer to store the result of the strcmp operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcmp(const cfs_char_t *lhs,
                                           const cfs_char_t *rhs, int *out);
/**
 * \brief Compares up to a specified count of characters of two strings
 * lexicographically.
 *
 * \param lhs Argument representing the target resource.
 * \param rhs Argument representing the target resource.
 * \param count The maximum number of characters to compare.
 * \param out Pointer to store the result of the strncmp operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strncmp(const cfs_char_t *lhs,
                                            const cfs_char_t *rhs,
                                            cfs_size_t count, int *out);

/* 55-59. Charset & Conversion logic */
#if defined(_MSC_VER)
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
/** \brief Safe string copy macro using MSVC Safe CRT or C89 fallback. */
#define CFS_STRCPY_SAFE(dst, dst_sz, src) wcscpy_s((dst), (dst_sz), (src))
/** \brief Safe bounded string copy macro using MSVC Safe CRT or C89 fallback.
 */
#define CFS_STRNCPY_SAFE(dst, dst_sz, src, n)                                  \
  wcsncpy_s((dst), (dst_sz), (src), (n))
#else
/** \brief Safe string copy macro using MSVC Safe CRT or C89 fallback. */
#define CFS_STRCPY_SAFE(dst, dst_sz, src) strcpy_s((dst), (dst_sz), (src))
/** \brief Safe bounded string copy macro using MSVC Safe CRT or C89 fallback.
 */
#define CFS_STRNCPY_SAFE(dst, dst_sz, src, n)                                  \
  strncpy_s((dst), (dst_sz), (src), (n))
#endif
#elif defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
/** \brief Safe string copy macro using MSVC Safe CRT or C89 fallback. */
#define CFS_STRCPY_SAFE(dst, dst_sz, src)                                      \
  wcscpy((dst) + ((size_t)(dst_sz) * (size_t)0), (src))
/** \brief Safe bounded string copy macro using MSVC Safe CRT or C89 fallback.
 */
#define CFS_STRNCPY_SAFE(dst, dst_sz, src, n)                                  \
  wcsncpy((dst) + ((size_t)(dst_sz) * (size_t)0), (src), (n))
#else
/** \brief Safe string copy macro using MSVC Safe CRT or C89 fallback. */
#define CFS_STRCPY_SAFE(dst, dst_sz, src)                                      \
  strcpy((dst) + ((size_t)(dst_sz) * (size_t)0), (src))
/** \brief Safe bounded string copy macro using MSVC Safe CRT or C89 fallback.
 */
#define CFS_STRNCPY_SAFE(dst, dst_sz, src, n)                                  \
  strncpy((dst) + ((size_t)(dst_sz) * (size_t)0), (src), (n))
#endif

#if defined(_MSC_VER)
/** \brief Safe memory copy macro using MSVC Safe CRT memcpy_s. */
#define CFS_MEMCPY_SAFE(dst, dst_sz, src, count)                               \
  memcpy_s((dst), (dst_sz), (src), (count))
/** \brief Safe single-argument formatting macro using MSVC Safe CRT sprintf_s.
 */
#define CFS_SPRINTF_1_SAFE(dst, dst_sz, fmt, arg)                              \
  sprintf_s((dst), (dst_sz), (fmt), (arg))
#elif defined(__GNUC__) || defined(__clang__)
/** \brief Safe memory copy macro falling back to C89 memcpy. */
#define CFS_MEMCPY_SAFE(dst, dst_sz, src, count)                               \
  memcpy((dst), (src), (count) + ((size_t)(dst_sz) * (size_t)0))
/** \brief Safe single-argument formatting macro falling back to C89 sprintf. */
#define CFS_SPRINTF_1_SAFE(dst, dst_sz, fmt, arg)                              \
  __extension__ sprintf((dst) + ((size_t)(dst_sz) * (size_t)0), (fmt), (arg))
#else
/** \brief Safe memory copy macro falling back to C89 memcpy. */
#define CFS_MEMCPY_SAFE(dst, dst_sz, src, count)                               \
  memcpy((dst), (src), (count) + ((size_t)(dst_sz) * (size_t)0))
/** \brief Safe single-argument formatting macro falling back to C89 sprintf. */
#define CFS_SPRINTF_1_SAFE(dst, dst_sz, fmt, arg)                              \
  sprintf((dst) + ((size_t)(dst_sz) * (size_t)0), (fmt), (arg))
#endif
#if defined(CFS_OS_WINDOWS)
/* UTF-8 to UTF-16 conversion (Returns required buffer size in chars if dest is
 * NULL) */
/**
 * \brief Converts a UTF-8 string to a UTF-16 wide string.
 *
 * \param utf8_str Null-terminated UTF-8 source string.
 * \param dest Pointer to the wide character destination buffer.
 * \param dest_len Capacity of the destination buffer in wide characters.
 * \param out_req Pointer to store the required buffer size.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_utf8_to_utf16(const char *utf8_str,
                                                  wchar_t *dest,
                                                  cfs_size_t dest_len,
                                                  cfs_size_t *out_req);
/* UTF-16 to UTF-8 conversion (Returns required buffer size in bytes if dest is
 * NULL) */
/**
 * \brief Converts a UTF-16 wide string to a UTF-8 string.
 *
 * \param utf16_str Null-terminated UTF-16 source wide string.
 * \param dest Pointer to the UTF-8 destination buffer.
 * \param dest_len Capacity of the destination buffer in bytes.
 * \param out_req Pointer to store the required buffer size.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_utf16_to_utf8(const wchar_t *utf16_str,
                                                  char *dest,
                                                  cfs_size_t dest_len,
                                                  cfs_size_t *out_req);
#endif

/** \brief ANSI to Wide character conversion (Generic Fallbacks) */
/**
 * \brief Converts a multi-byte string to a wide character string.
 *
 * \param mb_str Null-terminated multi-byte source string.
 * \param dest Pointer to the destination buffer or path.
 * \param dest_len Capacity of the destination buffer.
 * \param out_req Pointer to store the required buffer size.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_mb_to_wide(const char *mb_str,
                                               wchar_t *dest,
                                               cfs_size_t dest_len,
                                               cfs_size_t *out_req);
/**
 * \brief Converts a wide character string to a multi-byte string.
 *
 * \param wide_str Null-terminated wide source string.
 * \param dest Pointer to the destination buffer or path.
 * \param dest_len Capacity of the destination buffer.
 * \param out_req Pointer to store the required buffer size.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_wide_to_mb(const wchar_t *wide_str,
                                               char *dest, cfs_size_t dest_len,
                                               cfs_size_t *out_req);
/* Phase 7: Error Handling & System Codes */

/* 62. Define cfs_errc mapping to std::errc (POSIX states) */
/**
 * \brief Standard POSIX error codes mirroring std::errc definitions.
 */

/* 61. Define cfs_error_code */
/**
 * \brief Represents a unified OS-agnostic error state with both raw and POSIX
 * mappings.
 */
typedef struct cfs_error_code {
  /** \brief The raw OS specific error code (errno or (int)GetLastError()). */
  int value;
  /** \brief The unified POSIX mapping. */
  cfs_errc errc;
} cfs_error_code;

/** \brief 63-64, 68. Global / Thread-Local Error Interfacing */
/**
 * \brief Manually populates a `cfs_error_code` structure with an OS and POSIX
 * error code.
 *
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \param os_value The raw system error code (errno, GetLastError).
 * \param standard_value The normalized POSIX cfs_errc mapping.
 */
CFS_API void cfs_set_error(cfs_error_code *ec, int os_value,
                           cfs_errc standard_value);
/**
 * \brief Resets a `cfs_error_code` structure to a success state.
 *
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 */
CFS_API void cfs_clear_error(cfs_error_code *ec);
/**
 * \brief Retrieves a human-readable string representation of a POSIX error
 * code.
 *
 * \param err The POSIX standard error mapping to evaluate.
 * \param out Pointer to store the result of the error_message operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_error_message(cfs_errc err,
                                                  const char **out);

/** \brief 65-67. OS Translation Hooks */
/**
 * \brief Populates an error structure based on a raw OS error code,
 * automatically mapping to the POSIX enum.
 *
 * \param os_error The raw system error code.
 * \param out Pointer to store the result of the make_error_code_from_os
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_make_error_code_from_os(int os_error, cfs_error_code *out);
/**
 * \brief Retrieves the last thread-local system error (errno or GetLastError)
 * and wraps it into a `cfs_error_code`.
 *
 * \param out Pointer to store the result of the get_last_error operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_get_last_error(cfs_error_code *out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_STRING_ERROR_H */
