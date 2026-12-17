/**
 * \file cfs.c
 * \brief Core logging, fault-injection state, memory allocators, strings,
 * charsets, and OS error mapping.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

#if defined(CFS_ENABLE_FAULT_INJECTION)
/** \brief Global flag to simulate cfs_malloc failure in tests. */
CFS_API int g_cfs_malloc_fail = 0;
/** \brief Global flag to simulate cfs_realloc failure in tests. */
CFS_API int g_cfs_realloc_fail = 0;
/** \brief Global flag to simulate cfs_calloc failure in tests. */
CFS_API int g_cfs_calloc_fail = 0;
/** \brief Global flag to simulate getcwd failure in tests. */
CFS_API int g_cfs_getcwd_fail = 0;
/** \brief Global flag to simulate readlink failure in tests. */
CFS_API int g_cfs_readlink_fail = 0;
/** @brief Global flag to simulate pthread_create failure in tests. */
CFS_API int g_cfs_pthread_create_fail = 0;
/** @brief Global flag to simulate pipe failure in tests. */
CFS_API int g_cfs_pipe_fail = 0;
/** @brief Global flag to simulate read/write failure in tests. */
CFS_API int g_cfs_rw_fail = 0;
/** @brief Global flag to simulate posix_spawn failure in tests. */
CFS_API int g_cfs_spawn_fail = 0;
/** @brief Global flag to simulate waitpid failure in tests. */
CFS_API int g_cfs_waitpid_fail = 0;
/** @brief Global flag to simulate fwrite failure in tests. */
CFS_API int g_cfs_fwrite_fail = 0;
/** @brief Global flag to simulate ferror failure in tests. */
CFS_API int g_cfs_ferror_fail = 0;
/** @brief Global flag to simulate fclose failure in tests. */
CFS_API int g_cfs_fclose_fail = 0;
#endif /* CFS_ENABLE_FAULT_INJECTION */

/*
 * \brief Submits a formatted message to the internal debug log.
 *
 * \param fmt Printf-style format string for the log message.
 * \param ... Variadic arguments.
 */
CFS_API void cfs_log_debug(const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
#if defined(_MSC_VER)
  vfprintf_s(stderr, fmt, args);
  fprintf_s(stderr, "\n");
#else
  vfprintf(stderr, fmt, args);
  fprintf(stderr, "\n");
#endif
  va_end(args);
}

/** \brief Global out-of-memory callback handler. */
static cfs_oom_handler_t g_cfs_oom_handler = NULL;

/*
 * \brief Registers a global callback hook to trigger when dynamic memory
 * allocation fails.
 *
 * \param handler Argument representing the target resource.
 */
CFS_API void cfs_set_oom_handler(cfs_oom_handler_t handler) {
  g_cfs_oom_handler = handler;
}

/*
 * \brief Allocates memory using the internal allocator or fallback OS
 * mechanism.
 *
 * \param size Number of bytes to allocate.
 * \param out Pointer to store the result of the malloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_malloc(cfs_size_t size, void **out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = malloc(size);
  if (!*out) {
    if (g_cfs_oom_handler)
      g_cfs_oom_handler();
    return cfs_errc_not_enough_memory;
  }
  return cfs_errc_success;
}
/*
 * \brief Frees previously allocated memory.
 *
 * \param ptr Pointer to the memory block to deallocate.
 */
CFS_API void cfs_free(void *ptr) { free(ptr); }
/*
 * \brief Reallocates an existing memory block to a new size.
 *
 * \param ptr Argument representing the target resource.
 * \param new_size The new requested size in bytes.
 * \param out Pointer to store the result of the realloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_realloc(void *ptr, cfs_size_t new_size,
                                            void **out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = realloc(ptr, new_size);
  if (!*out) {
    if (g_cfs_oom_handler)
      g_cfs_oom_handler();
    return cfs_errc_not_enough_memory;
  }
  return cfs_errc_success;
}
/*
 * \brief Allocates zero-initialized memory for an array of elements.
 *
 * \param num Number of elements to allocate.
 * \param size Argument representing the target resource.
 * \param out Pointer to store the result of the calloc operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_calloc(cfs_size_t num, cfs_size_t size,
                                           void **out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = calloc(num, size);
  if (!*out) {
    if (g_cfs_oom_handler)
      g_cfs_oom_handler();
    return cfs_errc_not_enough_memory;
  }
  return cfs_errc_success;
}

/* Phase 6: String Handling */

/*
 * \brief Computes the length of a string safely.
 *
 * \param str The null-terminated string to evaluate.
 * \param out Pointer to store the result of the strlen operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strlen(const cfs_char_t *str,
                                           cfs_size_t *out) {
  cfs_size_t len = 0;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = 0;
  if (!str)
    return cfs_errc_invalid_argument;
  while (str[len])
    len++;
  *out = len;
  return cfs_errc_success;
}

/*
 * \brief Copies a string into a destination buffer safely.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \param out Pointer to store the result of the strcpy operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcpy(cfs_char_t *dest,
                                           const cfs_char_t *src,
                                           cfs_char_t **out) {
  cfs_size_t i = 0;
  if (out)
    *out = dest;
  if (!dest || !src)
    return cfs_errc_invalid_argument;
  while ((dest[i] = src[i]) != 0)
    i++;
  return cfs_errc_success;
}

/*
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
                                            cfs_char_t **out) {
  cfs_size_t i;
  if (out)
    *out = dest;
  if (!dest || !src)
    return cfs_errc_invalid_argument;
  for (i = 0; i < n && src[i] != 0; i++)
    dest[i] = src[i];
  for (; i < n; i++)
    dest[i] = 0;
  return cfs_errc_success;
}

/*
 * \brief Concatenates two strings safely.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \param out Pointer to store the result of the strcat operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcat(cfs_char_t *dest,
                                           const cfs_char_t *src,
                                           cfs_char_t **out) {
  cfs_size_t dest_len = 0;
  cfs_size_t i = 0;
  cfs_errc rc;
  if (out)
    *out = dest;
  if (!src)
    return cfs_errc_invalid_argument;
  rc = cfs_strlen(dest, &dest_len);
  if (rc != cfs_errc_success)
    return rc;
  while ((dest[dest_len + i] = src[i]) != 0)
    i++;
  return cfs_errc_success;
}

/*
 * \brief Compares two strings lexicographically.
 *
 * \param lhs The left-hand side string for comparison.
 * \param rhs The right-hand side string for comparison.
 * \param out Pointer to store the result of the strcmp operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_strcmp(const cfs_char_t *lhs,
                                           const cfs_char_t *rhs, int *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  if (!lhs && !rhs) {
    *out = 0;
    return cfs_errc_success;
  }
  if (!lhs) {
    *out = -1;
    return cfs_errc_success;
  }
  if (!rhs) {
    *out = 1;
    return cfs_errc_success;
  }
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  *out = wcscmp(lhs, rhs);
#else
  *out = strcmp(lhs, rhs);
#endif
  return cfs_errc_success;
}

/*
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
                                            cfs_size_t count, int *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  if (!lhs && !rhs) {
    *out = 0;
    return cfs_errc_success;
  }
  if (!lhs) {
    *out = -1;
    return cfs_errc_success;
  }
  if (!rhs) {
    *out = 1;
    return cfs_errc_success;
  }
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  *out = wcsncmp(lhs, rhs, count);
#else
  *out = strncmp(lhs, rhs, count);
#endif
  return cfs_errc_success;
}

#if defined(CFS_OS_WINDOWS)
/*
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
                                                  cfs_size_t *out_req) {
  int req = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, dest, (int)dest_len);
  if (out_req) {
    *out_req = (req > 0) ? (cfs_size_t)req : 0;
  }
  return (req > 0) ? cfs_errc_success : cfs_errc_invalid_argument;
}

/*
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
                                                  cfs_size_t *out_req) {
  int req = WideCharToMultiByte(CP_UTF8, 0, utf16_str, -1, dest, (int)dest_len,
                                NULL, NULL);
  if (out_req) {
    *out_req = (req > 0) ? (cfs_size_t)req : 0;
  }
  return (req > 0) ? cfs_errc_success : cfs_errc_invalid_argument;
}
#endif

/*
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
                                               cfs_size_t *out_req) {
  if (!mb_str) {
    if (out_req) {
      *out_req = 0;
    }
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    int req =
        MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, mb_str, -1, NULL, 0);
    if (req <= 0) {
      if (out_req) {
        *out_req = 0;
      }
      return cfs_errc_illegal_byte_sequence;
    }
    if (out_req) {
      *out_req = (cfs_size_t)req;
    }
    if (!dest || dest_len == 0) {
      return cfs_errc_success;
    }
    if (dest_len < (cfs_size_t)req) {
      return cfs_errc_result_out_of_range;
    }
    MultiByteToWideChar(CP_ACP, 0, mb_str, -1, dest, (int)dest_len);
    return cfs_errc_success;
  }
#else
  {
    size_t len = mbstowcs(NULL, mb_str, 0);
    if (len == (size_t)-1) {
      if (out_req) {
        *out_req = 0;
      }
      return cfs_errc_illegal_byte_sequence;
    }
    if (out_req) {
      *out_req = (cfs_size_t)(len + 1);
    }
    if (!dest || dest_len == 0) {
      return cfs_errc_success;
    }
    if (dest_len < (cfs_size_t)(len + 1)) {
      return cfs_errc_result_out_of_range;
    }
    len = mbstowcs(dest, mb_str, dest_len);
    dest[len] = (wchar_t)0;
    return cfs_errc_success;
  }
#endif
}

/*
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
                                               cfs_size_t *out_req) {
  if (!wide_str) {
    if (out_req) {
      *out_req = 0;
    }
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    int req = WideCharToMultiByte(CP_ACP, 0, wide_str, -1, NULL, 0, NULL, NULL);
    if (req <= 0) {
      if (out_req) {
        *out_req = 0;
      }
      return cfs_errc_illegal_byte_sequence;
    }
    if (out_req) {
      *out_req = (cfs_size_t)req;
    }
    if (!dest || dest_len == 0) {
      return cfs_errc_success;
    }
    if (dest_len < (cfs_size_t)req) {
      return cfs_errc_result_out_of_range;
    }
    WideCharToMultiByte(CP_ACP, 0, wide_str, -1, dest, (int)dest_len, NULL,
                        NULL);
    return cfs_errc_success;
  }
#else
  {
    size_t len = wcstombs(NULL, wide_str, 0);
    if (len == (size_t)-1) {
      if (out_req) {
        *out_req = 0;
      }
      return cfs_errc_illegal_byte_sequence;
    }
    if (out_req) {
      *out_req = (cfs_size_t)(len + 1);
    }
    if (!dest || dest_len == 0) {
      return cfs_errc_success;
    }
    if (dest_len < (cfs_size_t)(len + 1)) {
      return cfs_errc_result_out_of_range;
    }
    len = wcstombs(dest, wide_str, dest_len);
    dest[len] = '\0';
    return cfs_errc_success;
  }
#endif
}

/* Phase 7: Error Handling */
/*
 * \brief Manually populates a `cfs_error_code` structure with an OS and POSIX
 * error code.
 *
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \param os_value The raw system error code (errno, GetLastError).
 * \param standard_value The normalized POSIX cfs_errc mapping.
 */
CFS_API void cfs_set_error(cfs_error_code *ec, int os_value,
                           cfs_errc standard_value) {
  if (ec) {
    ec->value = os_value;
    ec->errc = standard_value;
  }
}

/*
 * \brief Resets a `cfs_error_code` structure to a success state.
 *
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 */
CFS_API void cfs_clear_error(cfs_error_code *ec) {
  cfs_set_error(ec, 0, cfs_errc_success);
}

/*
 * \brief Populates `ec` with `rc` when an operation fails without having
 * already recorded an OS-level error code.
 *
 * \param ec Optional output error code structure.
 * \param rc Result status code being returned.
 */
CFS_INTERNAL void cfs_propagate_error(cfs_error_code *ec, cfs_errc rc) {
  if (rc != cfs_errc_success && ec && ec->errc == cfs_errc_success) {
    cfs_set_error(ec, 0, rc);
  }
}

/*
 * \brief Destroys a partially populated output `cfs_path` when `rc` indicates
 * failure.
 *
 * \param out Output path to scrub on error.
 * \param rc Result status code being returned.
 */
CFS_INTERNAL void cfs_cleanup_out_path(cfs_path *out, cfs_errc rc) {
  if (rc != cfs_errc_success) {
    cfs_path_destroy(out);
  }
}

/*
 * \brief Maps a raw platform OS error code to its normalized `cfs_errc` value.
 *
 * \param os_error Raw OS error value (`errno` on POSIX, `GetLastError()` on
 * Windows).
 * \return Normalized `cfs_errc` value.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_map_os_error(int os_error) {
  static const struct {
    int code;
    cfs_errc errc;
  } k_os_map[] = {
#if defined(CFS_OS_WINDOWS)
      {ERROR_FILE_NOT_FOUND, cfs_errc_no_such_file_or_directory},
      {ERROR_PATH_NOT_FOUND, cfs_errc_no_such_file_or_directory},
      {ERROR_INVALID_DRIVE, cfs_errc_no_such_device},
      {ERROR_BAD_NETPATH, cfs_errc_no_such_file_or_directory},
      {ERROR_ACCESS_DENIED, cfs_errc_permission_denied},
      {ERROR_SHARING_VIOLATION, cfs_errc_permission_denied},
      {ERROR_LOCK_VIOLATION, cfs_errc_permission_denied},
      {ERROR_PRIVILEGE_NOT_HELD, cfs_errc_operation_not_permitted},
      {ERROR_WRITE_PROTECT, cfs_errc_read_only_file_system},
      {ERROR_ALREADY_EXISTS, cfs_errc_file_exists},
      {ERROR_FILE_EXISTS, cfs_errc_file_exists},
      {ERROR_DIR_NOT_EMPTY, cfs_errc_directory_not_empty},
      {ERROR_DIRECTORY, cfs_errc_not_a_directory},
      {ERROR_INVALID_PARAMETER, cfs_errc_invalid_argument},
      {ERROR_INVALID_NAME, cfs_errc_invalid_argument},
      {ERROR_INVALID_HANDLE, cfs_errc_bad_file_descriptor},
      {ERROR_NOT_ENOUGH_MEMORY, cfs_errc_not_enough_memory},
      {ERROR_OUTOFMEMORY, cfs_errc_not_enough_memory},
      {ERROR_DISK_FULL, cfs_errc_no_space_on_device},
      {ERROR_HANDLE_DISK_FULL, cfs_errc_no_space_on_device},
      {ERROR_NOT_SAME_DEVICE, cfs_errc_cross_device_link},
      {ERROR_FILENAME_EXCED_RANGE, cfs_errc_filename_too_long},
      {ERROR_BUFFER_OVERFLOW, cfs_errc_filename_too_long},
      {ERROR_CALL_NOT_IMPLEMENTED, cfs_errc_function_not_supported},
      {ERROR_NOT_SUPPORTED, cfs_errc_operation_not_supported},
      {ERROR_OPERATION_ABORTED, cfs_errc_operation_canceled},
      {ERROR_SEM_TIMEOUT, cfs_errc_timed_out},
      {ERROR_BROKEN_PIPE, cfs_errc_broken_pipe},
      {ERROR_TOO_MANY_OPEN_FILES, cfs_errc_too_many_files_open},
      {ERROR_BUSY, cfs_errc_device_or_resource_busy}
#else
      {EACCES, cfs_errc_permission_denied},
      {EPERM, cfs_errc_operation_not_permitted},
      {ENOENT, cfs_errc_no_such_file_or_directory},
      {EEXIST, cfs_errc_file_exists},
      {EISDIR, cfs_errc_is_a_directory},
      {ENOTDIR, cfs_errc_not_a_directory},
      {ENOTEMPTY, cfs_errc_directory_not_empty},
      {EINVAL, cfs_errc_invalid_argument},
      {ENOMEM, cfs_errc_not_enough_memory},
      {ENOSPC, cfs_errc_no_space_on_device},
      {EROFS, cfs_errc_read_only_file_system},
      {EXDEV, cfs_errc_cross_device_link},
      {ENAMETOOLONG, cfs_errc_filename_too_long},
      {EMLINK, cfs_errc_too_many_links},
      {EMFILE, cfs_errc_too_many_files_open},
      {ENFILE, cfs_errc_too_many_files_open_in_system},
      {EBUSY, cfs_errc_device_or_resource_busy},
      {EIO, cfs_errc_io_error},
      {EBADF, cfs_errc_bad_file_descriptor},
      {ENOSYS, cfs_errc_function_not_supported},
      {EAGAIN, cfs_errc_resource_unavailable_try_again},
      {EINTR, cfs_errc_interrupted},
      {EFBIG, cfs_errc_file_too_large},
      {ESPIPE, cfs_errc_invalid_seek},
      {EDOM, cfs_errc_argument_out_of_domain},
      {ERANGE, cfs_errc_result_out_of_range},
      {EPIPE, cfs_errc_broken_pipe},
      {ENODEV, cfs_errc_no_such_device},
      {ENXIO, cfs_errc_no_such_device_or_address},
      {ECHILD, cfs_errc_no_child_process},
      {ESRCH, cfs_errc_no_such_process},
      {EFAULT, cfs_errc_bad_address},
      {E2BIG, cfs_errc_argument_list_too_long},
      {EDEADLK, cfs_errc_resource_deadlock_would_occur},
      {ENOLCK, cfs_errc_no_lock_available},
      {ENOEXEC, cfs_errc_executable_format_error},
      {ENOTTY, cfs_errc_inappropriate_io_control_operation}
#ifdef EILSEQ
      ,
      {EILSEQ, cfs_errc_illegal_byte_sequence}
#endif
#ifdef ELOOP
      ,
      {ELOOP, cfs_errc_too_many_symbolic_link_levels}
#endif
#ifdef ENOTSUP
      ,
      {ENOTSUP, cfs_errc_not_supported}
#endif
#ifdef EOPNOTSUPP
      ,
      {EOPNOTSUPP, cfs_errc_operation_not_supported}
#endif
#ifdef ECANCELED
      ,
      {ECANCELED, cfs_errc_operation_canceled}
#endif
#ifdef ETIMEDOUT
      ,
      {ETIMEDOUT, cfs_errc_timed_out}
#endif
#ifdef ETXTBSY
      ,
      {ETXTBSY, cfs_errc_text_file_busy}
#endif
#ifdef EOVERFLOW
      ,
      {EOVERFLOW, cfs_errc_value_too_large}
#endif
#ifdef EWOULDBLOCK
      ,
      {EWOULDBLOCK, cfs_errc_operation_would_block}
#endif
#ifdef EAFNOSUPPORT
      ,
      {EAFNOSUPPORT, cfs_errc_address_family_not_supported}
#endif
#ifdef EADDRINUSE
      ,
      {EADDRINUSE, cfs_errc_address_in_use}
#endif
#ifdef EADDRNOTAVAIL
      ,
      {EADDRNOTAVAIL, cfs_errc_address_not_available}
#endif
#ifdef EISCONN
      ,
      {EISCONN, cfs_errc_already_connected}
#endif
#ifdef EBADMSG
      ,
      {EBADMSG, cfs_errc_bad_message}
#endif
#ifdef ECONNABORTED
      ,
      {ECONNABORTED, cfs_errc_connection_aborted}
#endif
#ifdef EALREADY
      ,
      {EALREADY, cfs_errc_connection_already_in_progress}
#endif
#ifdef ECONNREFUSED
      ,
      {ECONNREFUSED, cfs_errc_connection_refused}
#endif
#ifdef ECONNRESET
      ,
      {ECONNRESET, cfs_errc_connection_reset}
#endif
#ifdef EDESTADDRREQ
      ,
      {EDESTADDRREQ, cfs_errc_destination_address_required}
#endif
#ifdef EHOSTUNREACH
      ,
      {EHOSTUNREACH, cfs_errc_host_unreachable}
#endif
#ifdef EIDRM
      ,
      {EIDRM, cfs_errc_identifier_removed}
#endif
#ifdef EMSGSIZE
      ,
      {EMSGSIZE, cfs_errc_message_size}
#endif
#ifdef ENETDOWN
      ,
      {ENETDOWN, cfs_errc_network_down}
#endif
#ifdef ENETRESET
      ,
      {ENETRESET, cfs_errc_network_reset}
#endif
#ifdef ENETUNREACH
      ,
      {ENETUNREACH, cfs_errc_network_unreachable}
#endif
#ifdef ENOBUFS
      ,
      {ENOBUFS, cfs_errc_no_buffer_space}
#endif
#ifdef ENOLINK
      ,
      {ENOLINK, cfs_errc_no_link}
#endif
#ifdef ENODATA
      ,
      {ENODATA, cfs_errc_no_message_available}
#endif
#ifdef ENOMSG
      ,
      {ENOMSG, cfs_errc_no_message}
#endif
#ifdef ENOPROTOOPT
      ,
      {ENOPROTOOPT, cfs_errc_no_protocol_option}
#endif
#ifdef ENOSR
      ,
      {ENOSR, cfs_errc_no_stream_resources}
#endif
#ifdef ENOSTR
      ,
      {ENOSTR, cfs_errc_not_a_stream}
#endif
#ifdef ENOTSOCK
      ,
      {ENOTSOCK, cfs_errc_not_a_socket}
#endif
#ifdef ENOTCONN
      ,
      {ENOTCONN, cfs_errc_not_connected}
#endif
#ifdef EINPROGRESS
      ,
      {EINPROGRESS, cfs_errc_operation_in_progress}
#endif
#ifdef EOWNERDEAD
      ,
      {EOWNERDEAD, cfs_errc_owner_dead}
#endif
#ifdef EPROTO
      ,
      {EPROTO, cfs_errc_protocol_error}
#endif
#ifdef EPROTONOSUPPORT
      ,
      {EPROTONOSUPPORT, cfs_errc_protocol_not_supported}
#endif
#ifdef ENOTRECOVERABLE
      ,
      {ENOTRECOVERABLE, cfs_errc_state_not_recoverable}
#endif
#ifdef ETIME
      ,
      {ETIME, cfs_errc_stream_timeout}
#endif
#ifdef EPROTOTYPE
      ,
      {EPROTOTYPE, cfs_errc_wrong_protocol_type}
#endif
#endif
  };
  cfs_size_t i;
  if (os_error == 0) {
    return cfs_errc_success;
  }
  for (i = 0; i < sizeof(k_os_map) / sizeof(k_os_map[0]); ++i) {
    if (k_os_map[i].code == os_error) {
      return k_os_map[i].errc;
    }
  }
  return cfs_errc_unknown_error;
}

/*
 * \brief Populates an error structure based on a raw OS error code,
 * automatically mapping to the POSIX enum.
 *
 * \param os_error The raw system error code.
 * \param out Pointer to store the result of the make_error_code_from_os
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_make_error_code_from_os(int os_error, cfs_error_code *out) {
  if (out) {
    out->value = os_error;
    out->errc = cfs_map_os_error(os_error);
  }
  return cfs_errc_success;
}

/*
 * \brief Retrieves the last thread-local system error (errno or GetLastError)
 * and wraps it into a `cfs_error_code`.
 *
 * \param out Pointer to store the result of the get_last_error operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_get_last_error(cfs_error_code *out) {
#if defined(CFS_OS_WINDOWS)
  return cfs_make_error_code_from_os((int)GetLastError(), out);
#else
  return cfs_make_error_code_from_os(errno, out);
#endif
}

/*
 * \brief Captures the last OS error into `ec` (if non-NULL) and returns the
 * mapped `cfs_errc`.
 *
 * \param ec Optional pointer to store the captured error code.
 * \return The mapped `cfs_errc` value.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_record_last_error(cfs_error_code *ec) {
#if defined(CFS_OS_WINDOWS)
  int os_err = (int)GetLastError();
#else
  int os_err = errno;
#endif
  cfs_errc mapped =
      (os_err == 0) ? cfs_errc_unknown_error : cfs_map_os_error(os_err);
  cfs_set_error(ec, os_err, mapped);
  return mapped;
}

/*
 * \brief Retrieves a human-readable string representation of a POSIX error
 * code.
 *
 * \param err The POSIX standard error mapping to evaluate.
 * \param out Pointer to store the result of the error_message operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_error_message(cfs_errc err,
                                                  const char **out) {
  static const char *const k_cfs_err_messages[] = {
      "Success",
      "Address family not supported",
      "Address in use",
      "Address not available",
      "Already connected",
      "Argument list too long",
      "Argument out of domain",
      "Bad address",
      "Bad file descriptor",
      "Bad message",
      "Broken pipe",
      "Connection aborted",
      "Connection already in progress",
      "Connection refused",
      "Connection reset",
      "Cross-device link",
      "Destination address required",
      "Device or resource busy",
      "Directory not empty",
      "Executable format error",
      "File exists",
      "File too large",
      "Filename too long",
      "Function not supported",
      "Host unreachable",
      "Identifier removed",
      "Illegal byte sequence",
      "Inappropriate I/O control operation",
      "Interrupted system call",
      "Invalid argument",
      "Invalid seek",
      "I/O error",
      "Is a directory",
      "Message too long",
      "Network is down",
      "Network dropped connection on reset",
      "Network is unreachable",
      "No buffer space available",
      "No child processes",
      "Link has been severed",
      "No locks available",
      "No message available",
      "No message of desired type",
      "Protocol not available",
      "No space left on device",
      "Out of streams resources",
      "No such device or address",
      "No such device",
      "No such file or directory",
      "No such process",
      "Not a directory",
      "Socket operation on non-socket",
      "Device not a stream",
      "Transport endpoint is not connected",
      "Not enough memory",
      "Not supported",
      "Operation canceled",
      "Operation now in progress",
      "Operation not permitted",
      "Operation not supported",
      "Operation would block",
      "Owner died",
      "Permission denied",
      "Protocol error",
      "Protocol not supported",
      "Read-only file system",
      "Resource deadlock would occur",
      "Resource unavailable, try again",
      "Result out of range",
      "State not recoverable",
      "Timer expired",
      "Text file busy",
      "Connection timed out",
      "Too many open files in system",
      "Too many open files",
      "Too many links",
      "Too many levels of symbolic links",
      "Value too large for defined data type",
      "Protocol wrong type for socket",
      "Unknown error"};
  typedef char cfs_err_msg_count_check[(sizeof(k_cfs_err_messages) /
                                            sizeof(k_cfs_err_messages[0]) ==
                                        (size_t)cfs_errc_unknown_error + 1)
                                           ? 1
                                           : -1];
  if (!out)
    return cfs_errc_invalid_argument;
  if ((int)err >= 0 && (size_t)err < ((size_t)cfs_errc_unknown_error +
                                      sizeof(cfs_err_msg_count_check))) {
    *out = k_cfs_err_messages[(int)err];
  } else {
    *out = "Unknown error";
  }
  return cfs_errc_success;
}
