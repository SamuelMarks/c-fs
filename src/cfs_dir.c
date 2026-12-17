/**
 * \file cfs_dir.c
 * \brief Directory entry caching/observers and non-recursive & stack-based
 * recursive directory iterators.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

/*
 * \brief Initializes an empty `cfs_directory_entry` with unknown cached status.
 *
 * \param entry Pointer to the `cfs_directory_entry` to initialize.
 */
CFS_API void cfs_dir_entry_init(cfs_directory_entry *entry) {
  if (!entry)
    return;
  cfs_path_init(&entry->path);
  entry->status.type = cfs_file_type_none;
  entry->status.permissions = (cfs_perms)0;
  entry->symlink_status.type = cfs_file_type_none;
  entry->symlink_status.permissions = (cfs_perms)0;
}

/*
 * \brief Releases resources owned by a `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to destroy.
 */
CFS_API void cfs_dir_entry_destroy(cfs_directory_entry *entry) {
  if (!entry)
    return;
  cfs_path_destroy(&entry->path);
  entry->status.type = cfs_file_type_none;
  entry->symlink_status.type = cfs_file_type_none;
}

/*
 * \brief Updates cached status attributes of a `cfs_directory_entry` from disk.
 *
 * \param entry Pointer to the `cfs_directory_entry` to refresh.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_refresh(cfs_directory_entry *entry, cfs_error_code *ec) {
  cfs_error_code sym_ec;
  cfs_error_code st_ec;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!entry || !entry->path.str || entry->path.length == 0) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  entry->status.type = cfs_file_type_none;
  entry->status.permissions = (cfs_perms)0;
  entry->symlink_status.type = cfs_file_type_none;
  entry->symlink_status.permissions = (cfs_perms)0;
  rc = cfs_symlink_status(&entry->path, &entry->symlink_status, &sym_ec);
  if (rc != cfs_errc_success && rc != cfs_errc_no_such_file_or_directory) {
    entry->symlink_status.type = cfs_file_type_none;
    cfs_set_error(ec, sym_ec.value, sym_ec.errc);
    return rc;
  }
  if (rc == cfs_errc_no_such_file_or_directory) {
    entry->symlink_status.type = cfs_file_type_not_found;
    entry->status.type = cfs_file_type_not_found;
    return cfs_errc_success;
  }
  rc = cfs_status(&entry->path, &entry->status, &st_ec);
  if (rc == cfs_errc_no_such_file_or_directory) {
    entry->status.type = cfs_file_type_not_found;
    return cfs_errc_success;
  }
  if (rc != cfs_errc_success) {
    entry->status.type = cfs_file_type_none;
    cfs_set_error(ec, st_ec.value, st_ec.errc);
    return rc;
  }
  return cfs_errc_success;
}

/*
 * \brief Assigns a new path to a `cfs_directory_entry` and refreshes its cached
 * status.
 *
 * \param entry Pointer to the `cfs_directory_entry` to modify.
 * \param p New path to assign.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_assign(cfs_directory_entry *entry,
                                                     const cfs_path *p,
                                                     cfs_error_code *ec) {
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!entry || !p || !p->str || p->length == 0) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  rc = cfs_path_assign(&entry->path, p->str);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, rc);
    return rc;
  }
  return cfs_dir_entry_refresh(entry, ec);
}

/*
 * \brief Replaces the terminal filename of a `cfs_directory_entry` and
 * refreshes its cached status.
 *
 * \param entry Pointer to the `cfs_directory_entry` to modify.
 * \param replacement New terminal filename string.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_replace_filename(
    cfs_directory_entry *entry, const cfs_char_t *replacement,
    cfs_error_code *ec) {
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!entry || !replacement) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  rc = cfs_path_replace_filename(&entry->path, replacement);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, rc);
    return rc;
  }
  return cfs_dir_entry_refresh(entry, ec);
}

/*
 * \brief Retrieves a pointer to the `cfs_path` stored in a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out_path Output pointer receiving `&entry->path`.
 * \return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_path(
    const cfs_directory_entry *entry, const cfs_path **out_path) {
  if (out_path)
    *out_path = NULL;
  if (!entry || !out_path)
    return cfs_errc_invalid_argument;
  *out_path = &entry->path;
  return cfs_errc_success;
}

/*
 * \brief Retrieves the target status (following symlinks) of a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output pointer receiving the resolved `cfs_file_status`.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_status(const cfs_directory_entry *entry, cfs_file_status *out,
                     cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!entry || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  if (entry->status.type != cfs_file_type_none) {
    *out = entry->status;
    return cfs_errc_success;
  }
  return cfs_status(&entry->path, out, ec);
}

/*
 * \brief Retrieves the link status (not following symlinks) of a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output pointer receiving the resolved `cfs_file_status`.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_symlink_status(const cfs_directory_entry *entry,
                             cfs_file_status *out, cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!entry || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  if (entry->symlink_status.type != cfs_file_type_none) {
    *out = entry->symlink_status;
    return cfs_errc_success;
  }
  return cfs_symlink_status(&entry->path, out, ec);
}

/**
 * \brief Evaluates a `cfs_file_status` query helper on a `cfs_directory_entry`.
 *
 * \param entry Entry to inspect.
 * \param use_sym Non-zero to query symlink status instead of target status.
 * \param fn Status predicate function.
 * \param out Output boolean flag.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
static cfs_errc cfs_dir_entry_pred(const cfs_directory_entry *entry,
                                   cfs_bool use_sym,
                                   cfs_errc (*fn)(cfs_file_status, cfs_bool *),
                                   cfs_bool *out, cfs_error_code *ec) {
  cfs_file_status st;
  cfs_error_code local_ec;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!entry || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  rc = use_sym ? cfs_dir_entry_symlink_status(entry, &st, &local_ec)
               : cfs_dir_entry_status(entry, &st, &local_ec);
  if (rc == cfs_errc_no_such_file_or_directory) {
    *out = cfs_false;
    return cfs_errc_success;
  }
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, local_ec.value, local_ec.errc);
    return rc;
  }
  return fn(st, out);
}

/*
 * \brief Checks whether the node referenced by `entry` exists.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_exists(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_exists, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a regular file.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_regular_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_regular_file, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a directory.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_directory(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_directory, out, ec);
}

/*
 * \brief Checks whether `entry` itself is a symbolic link.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_symlink(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_true, cfs_is_symlink, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a block device.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_block_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_block_file, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a character device.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_character_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_character_file, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a named pipe (FIFO).
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_fifo(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_fifo, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a socket.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_socket(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_socket, out, ec);
}

/*
 * \brief Checks whether `entry` refers to a non-regular, non-directory,
 * non-symlink existing node.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_other(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec) {
  return cfs_dir_entry_pred(entry, cfs_false, cfs_is_other, out, ec);
}

/*
 * \brief Queries the byte size of the regular file referenced by `entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output file size in bytes.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_file_size(
    const cfs_directory_entry *entry, cfs_uintmax_t *out, cfs_error_code *ec) {
  if (!entry) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  return cfs_file_size(&entry->path, out, ec);
}

/*
 * \brief Queries the hard-link count of the node referenced by `entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output hard-link count.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_hard_link_count(
    const cfs_directory_entry *entry, cfs_uintmax_t *out, cfs_error_code *ec) {
  if (!entry) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  return cfs_hard_link_count(&entry->path, out, ec);
}

/*
 * \brief Queries the last modification timestamp of the node referenced by
 * `entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output timestamp.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_last_write_time(const cfs_directory_entry *entry,
                              cfs_file_time_type *out, cfs_error_code *ec) {
  if (!entry) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  return cfs_last_write_time(&entry->path, out, ec);
}

/*
 * \brief Opens a non-recursive directory iterator with explicit
 * `cfs_directory_options`.
 *
 * \param p Directory path to iterate.
 * \param opts Iteration options (such as `skip_permission_denied`).
 * \param out_it Output iterator pointer.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_itr_init_opts(const cfs_path *p, cfs_directory_options opts,
                      cfs_directory_iterator **out_it, cfs_error_code *ec) {
#if defined(CFS_OS_WINDOWS)
  cfs_directory_iterator *it;
  cfs_path search_p;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out_it)
    *out_it = NULL;
  if (!p || !p->str || !out_it)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc(sizeof(cfs_directory_iterator), (void **)&it);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    return rc;
  }
  it->is_end = cfs_false;
  it->first = cfs_true;
  it->options = opts;
  it->find_handle = INVALID_HANDLE_VALUE;
  cfs_path_init(&it->base_dir);
  cfs_dir_entry_init(&it->current);
  cfs_path_init(&search_p);
  rc = cfs_path_clone(&it->base_dir, p);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup_win_dir_init;
  }
  rc = cfs_path_clone(&search_p, p);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup_win_dir_init;
  }
  rc = cfs_path_append(&search_p, CFS_STR("*"));
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup_win_dir_init;
  }
#if defined(CFS_UNICODE)
  it->find_handle = FindFirstFileW(search_p.str, &it->find_data);
#else
  it->find_handle = FindFirstFileA(search_p.str, &it->find_data);
#endif
  cfs_path_destroy(&search_p);
  if (it->find_handle == INVALID_HANDLE_VALUE) {
    cfs_error_code open_ec;
    rc = cfs_record_last_error(&open_ec);
    if (rc == cfs_errc_permission_denied &&
        ((int)opts & (int)cfs_directory_options_skip_permission_denied) != 0) {
      it->is_end = cfs_true;
      *out_it = it;
      return cfs_errc_success;
    }
    cfs_set_error(ec, open_ec.value, open_ec.errc);
    goto cleanup_win_dir_init;
  }
  *out_it = it;
  return cfs_errc_success;
cleanup_win_dir_init:
  cfs_path_destroy(&search_p);
  cfs_dir_itr_close(it);
  return rc;
#else
  cfs_directory_iterator *it;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out_it)
    *out_it = NULL;
  if (!p || !p->str || !out_it)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    cfs_set_error(ec, ENOSYS, cfs_errc_operation_not_supported);
    return cfs_errc_operation_not_supported;
  }
#endif
  rc = cfs_malloc(sizeof(cfs_directory_iterator), (void **)&it);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    return rc;
  }
  it->is_end = cfs_false;
  it->options = opts;
  it->dirp = NULL;
  cfs_path_init(&it->base_dir);
  cfs_dir_entry_init(&it->current);
  rc = cfs_path_clone(&it->base_dir, p);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup_posix_dir_init;
  }
#if defined(CFS_OS_DOS)
  it->dirp = opendir(p->str);
  if (!it->dirp && strcmp(p->str, ".") == 0) {
    char cwd_buf[CFS_MAX_PATH];
    if (getcwd(cwd_buf, sizeof(cwd_buf)) != NULL) {
      it->dirp = opendir(cwd_buf);
    }
  }
#elif defined(CFS_OS_EMSCRIPTEN)
  {
    char real_buf[CFS_MAX_PATH];
    if (realpath(p->str, real_buf) != NULL) {
      it->dirp = opendir(real_buf);
    } else {
      it->dirp = opendir(p->str);
    }
  }
#else
  it->dirp = opendir(p->str);
#endif
  if (!it->dirp) {
    cfs_error_code open_ec;
    rc = cfs_record_last_error(&open_ec);
    if (rc == cfs_errc_permission_denied &&
        ((int)opts & (int)cfs_directory_options_skip_permission_denied) != 0) {
      it->is_end = cfs_true;
      *out_it = it;
      return cfs_errc_success;
    }
    cfs_set_error(ec, open_ec.value, open_ec.errc);
    goto cleanup_posix_dir_init;
  }
  *out_it = it;
  return cfs_errc_success;
cleanup_posix_dir_init:
  cfs_dir_itr_close(it);
  return rc;
#endif
}

/*
 * \brief Performs the cfs_dir_itr_init filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out_it Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_itr_init(
    const cfs_path *p, cfs_directory_iterator **out_it, cfs_error_code *ec) {
  return cfs_dir_itr_init_opts(p, cfs_directory_options_none, out_it, ec);
}

/*
 * \brief Performs the cfs_dir_itr_next filesystem operation.
 *
 * \param it Argument representing the target resource.
 * \param out_entry Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_itr_next(cfs_directory_iterator *it,
                 const cfs_directory_entry **out_entry, cfs_error_code *ec) {
#if defined(CFS_OS_WINDOWS)
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out_entry)
    *out_entry = NULL;
  if (!it || !out_entry)
    return cfs_errc_invalid_argument;
  if (it->is_end)
    return cfs_errc_success;
  for (;;) {
    if (it->first) {
      it->first = cfs_false;
    } else {
#if defined(CFS_UNICODE)
      if (!FindNextFileW(it->find_handle, &it->find_data)) {
#else
      if (!FindNextFileA(it->find_handle, &it->find_data)) {
#endif
        it->is_end = cfs_true;
        return cfs_errc_success;
      }
    }
    if (CFS_RAW_STRCMP(it->find_data.cFileName, CFS_STR(".")) != 0 &&
        CFS_RAW_STRCMP(it->find_data.cFileName, CFS_STR("..")) != 0) {
      break;
    }
  }
  rc = cfs_path_assign(&it->current.path, it->base_dir.str);
  if (rc != cfs_errc_success)
    goto cleanup_win_dir_next;
  rc = cfs_path_append(&it->current.path, it->find_data.cFileName);
  if (rc != cfs_errc_success)
    goto cleanup_win_dir_next;
  if (cfs_dir_entry_refresh(&it->current, NULL) != cfs_errc_success) {
    it->current.status.type = cfs_file_type_none;
  }
  *out_entry = &it->current;
  return cfs_errc_success;
cleanup_win_dir_next:
  cfs_path_clear(&it->current.path);
  it->current.status.type = cfs_file_type_none;
  it->current.symlink_status.type = cfs_file_type_none;
  cfs_set_error(ec, 0, rc);
  return rc;
#else
  struct dirent *dp;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out_entry)
    *out_entry = NULL;
  if (!it || !out_entry)
    return cfs_errc_invalid_argument;
  if (it->is_end)
    return cfs_errc_success;
  for (;;) {
    dp = readdir(it->dirp);
    if (!dp) {
      it->is_end = cfs_true;
      return cfs_errc_success;
    }
    if (strcmp(dp->d_name, ".") != 0 && strcmp(dp->d_name, "..") != 0) {
      break;
    }
  }
  rc = cfs_path_assign(&it->current.path, it->base_dir.str);
  if (rc != cfs_errc_success)
    goto cleanup_posix_dir_next;
  rc = cfs_path_append(&it->current.path, dp->d_name);
  if (rc != cfs_errc_success)
    goto cleanup_posix_dir_next;
  if (cfs_dir_entry_refresh(&it->current, NULL) != cfs_errc_success) {
    it->current.status.type = cfs_file_type_none;
  }
  *out_entry = &it->current;
  return cfs_errc_success;
cleanup_posix_dir_next:
  cfs_path_clear(&it->current.path);
  it->current.status.type = cfs_file_type_none;
  it->current.symlink_status.type = cfs_file_type_none;
  cfs_set_error(ec, 0, rc);
  return rc;
#endif
}

/*
 * \brief Performs the cfs_dir_itr_close filesystem operation.
 *
 * \param it Argument representing the target resource.
 */
CFS_API void cfs_dir_itr_close(cfs_directory_iterator *it) {
  if (!it)
    return;
#if defined(CFS_OS_WINDOWS)
  if (it->find_handle != INVALID_HANDLE_VALUE)
    FindClose(it->find_handle);
#else
  if (it->dirp)
    closedir(it->dirp);
#endif
  cfs_path_destroy(&it->base_dir);
  cfs_dir_entry_destroy(&it->current);
  cfs_free(it);
}

/*
 * \brief Opens a recursive directory iterator with explicit
 * `cfs_directory_options`.
 *
 * \param p Root directory path to traverse recursively.
 * \param opts Traversal options (`follow_directory_symlink`,
 * `skip_permission_denied`).
 * \param out_it Output recursive iterator pointer.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_init_opts(
    const cfs_path *p, cfs_directory_options opts,
    cfs_recursive_directory_iterator **out_it, cfs_error_code *ec) {
  cfs_recursive_directory_iterator *it = NULL;
  cfs_directory_iterator *base_it = NULL;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out_it)
    *out_it = NULL;
  if (!p || !out_it)
    return cfs_errc_invalid_argument;
  rc = cfs_dir_itr_init_opts(p, opts, &base_it, ec);
  if (rc != cfs_errc_success)
    return rc;
  rc = cfs_malloc(sizeof(cfs_recursive_directory_iterator), (void **)&it);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup;
  }
  it->frames = NULL;
  it->depth = 0;
  it->capacity = 0;
  it->options = opts;
  it->recursion_pending = cfs_true;
  it->has_yielded = cfs_false;
  rc = cfs_calloc(2, sizeof(cfs_directory_iterator *), (void **)&it->frames);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
    goto cleanup;
  }
  it->capacity = 2;
  if (base_it->is_end) {
    cfs_dir_itr_close(base_it);
    base_it = NULL;
  } else {
    it->frames[0] = base_it;
    it->depth = 1;
    base_it = NULL;
  }
  *out_it = it;
  return cfs_errc_success;
cleanup:
  cfs_rec_dir_itr_close(it);
  cfs_dir_itr_close(base_it);
  return rc;
}

/*
 * \brief Performs the cfs_rec_dir_itr_init filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out_it Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_init(
    const cfs_path *p, cfs_recursive_directory_iterator **out_it,
    cfs_error_code *ec) {
  return cfs_rec_dir_itr_init_opts(p, cfs_directory_options_none, out_it, ec);
}

/*
 * \brief Performs the cfs_rec_dir_itr_next filesystem operation.
 *
 * \param it Argument representing the target resource.
 * \param out_entry Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_next(
    cfs_recursive_directory_iterator *it, const cfs_directory_entry **out_entry,
    cfs_error_code *ec) {
  cfs_directory_iterator *child_it = NULL;
  cfs_errc rc = cfs_errc_success;
  cfs_clear_error(ec);
  if (out_entry)
    *out_entry = NULL;
  if (!it || !out_entry)
    return cfs_errc_invalid_argument;

  if (it->depth > 0 && it->has_yielded && it->recursion_pending) {
    cfs_directory_iterator *top = it->frames[it->depth - 1];
    const cfs_directory_entry *prev = &top->current;
    cfs_bool descend = cfs_false;
    it->recursion_pending = cfs_false;
    if (prev->symlink_status.type == cfs_file_type_directory) {
      descend = cfs_true;
    } else if (prev->symlink_status.type == cfs_file_type_symlink &&
               prev->status.type == cfs_file_type_directory &&
               ((int)it->options &
                (int)cfs_directory_options_follow_directory_symlink) != 0) {
      cfs_size_t k;
      cfs_bool cycle = cfs_false;
      for (k = 0; k < it->depth; ++k) {
        cfs_bool same = cfs_false;
        cfs_query_equivalent(&prev->path, &it->frames[k]->base_dir, &same);
        if (same) {
          cycle = cfs_true;
          break;
        }
      }
      if (!cycle)
        descend = cfs_true;
    }
    if (descend) {
      rc = cfs_dir_itr_init_opts(&prev->path, it->options, &child_it, ec);
      if (rc != cfs_errc_success)
        goto cleanup;
      if (child_it->is_end) {
        cfs_dir_itr_close(child_it);
        child_it = NULL;
      } else {
        if (it->depth == it->capacity) {
          void *new_frames = NULL;
          cfs_size_t new_cap = it->capacity * 2;
          rc = cfs_realloc(it->frames,
                           new_cap * sizeof(cfs_directory_iterator *),
                           &new_frames);
          if (rc != cfs_errc_success) {
            cfs_set_error(ec, 0, cfs_errc_not_enough_memory);
            goto cleanup;
          }
          it->frames = (cfs_directory_iterator **)new_frames;
          it->capacity = new_cap;
        }
        it->frames[it->depth++] = child_it;
        child_it = NULL;
      }
    }
  }

  it->recursion_pending = cfs_true;
  it->has_yielded = cfs_false;

  while (it->depth > 0) {
    const cfs_directory_entry *en = NULL;
    rc = cfs_dir_itr_next(it->frames[it->depth - 1], &en, ec);
    if (rc != cfs_errc_success)
      goto cleanup;
    if (en) {
      it->has_yielded = cfs_true;
      it->recursion_pending = cfs_true;
      *out_entry = en;
      goto cleanup;
    }
    it->depth--;
    cfs_dir_itr_close(it->frames[it->depth]);
    it->frames[it->depth] = NULL;
  }
cleanup:
  cfs_dir_itr_close(child_it);
  return rc;
}

/*
 * \brief Performs the cfs_rec_dir_itr_disable_recursion_pending filesystem
 * operation.
 *
 * \param it Argument representing the target resource.
 */
CFS_API void cfs_rec_dir_itr_disable_recursion_pending(
    cfs_recursive_directory_iterator *it) {
  if (it)
    it->recursion_pending = cfs_false;
}

/*
 * @brief Performs the cfs_rec_dir_itr_pop filesystem operation.
 *
 * @param it Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_rec_dir_itr_pop(cfs_recursive_directory_iterator *it, cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!it)
    return cfs_errc_invalid_argument;
  if (it->depth > 0) {
    it->depth--;
    cfs_dir_itr_close(it->frames[it->depth]);
    it->frames[it->depth] = NULL;
  }
  it->has_yielded = cfs_false;
  it->recursion_pending = cfs_true;
  return cfs_errc_success;
}

/*
 * @brief Queries the current recursion depth of a recursive directory iterator.
 *
 * @param it Pointer to the recursive directory iterator.
 * @param out_depth Output depth (`0` for root directory entries).
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_depth(
    const cfs_recursive_directory_iterator *it, int *out_depth) {
  if (!it || !out_depth)
    return cfs_errc_invalid_argument;
  *out_depth = (it->depth > 0) ? (int)(it->depth - 1) : 0;
  return cfs_errc_success;
}

/*
 * @brief Queries whether subdirectory recursion is currently enabled for the
 * active entry.
 *
 * @param it Pointer to the recursive directory iterator.
 * @param out_pending Output boolean flag.
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_recursion_pending(
    const cfs_recursive_directory_iterator *it, cfs_bool *out_pending) {
  if (!it || !out_pending)
    return cfs_errc_invalid_argument;
  *out_pending = it->recursion_pending;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_rec_dir_itr_close filesystem operation.
 *
 * \param it Argument representing the target resource.
 */
CFS_API void cfs_rec_dir_itr_close(cfs_recursive_directory_iterator *it) {
  cfs_size_t i;
  if (!it)
    return;
  for (i = 0; i < it->depth; ++i) {
    cfs_dir_itr_close(it->frames[i]);
  }
  cfs_free(it->frames);
  cfs_free(it);
}
