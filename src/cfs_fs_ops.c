/**
 * \file cfs_fs_ops.c
 * \brief Filesystem creation, links, copying, removal, resizing, space queries,
 * timestamps, and working/temp paths.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

#if defined(CFS_ENABLE_FAULT_INJECTION) && !defined(_WIN32) &&                 \
    !defined(_WIN64) && !defined(__DOS__) && !defined(__MSDOS__) &&            \
    !defined(_MSDOS)
#ifdef fclose
#undef fclose
#endif
/**
 * @brief Fault-injecting wrapper around `fclose` that closes the stream and
 * optionally simulates a one-shot flush/close error.
 * @param f Stream to close.
 * @return `EOF` when `g_cfs_fclose_fail` is non-zero, otherwise `fclose(f)`.
 */
static int cfs_fi_fclose(FILE *f) {
  int rc = fclose(f);
  if (g_cfs_fclose_fail) {
    g_cfs_fclose_fail = 0;
    return EOF;
  }
  return rc;
}
/** @brief Internal fault-injecting `fclose` macro. */
#define fclose(f) cfs_fi_fclose(f)
#endif

/*
 * \brief Deletes a specific file or empty directory node.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove(const cfs_path *p,
                                           cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || p->length == 0)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (_wremove(p->str) == 0)
    return cfs_errc_success;
  if (RemoveDirectoryW(p->str))
    return cfs_errc_success;
#else
  if (remove(p->str) == 0)
    return cfs_errc_success;
  if (RemoveDirectoryA(p->str))
    return cfs_errc_success;
#endif
#elif defined(CFS_OS_DOS)
  if (remove(p->str) == 0)
    return cfs_errc_success;
  if (_osmajor >= 2 && rmdir(p->str) == 0)
    return cfs_errc_success;
#elif defined(CFS_OS_EMSCRIPTEN)
  if (remove(p->str) == 0)
    return cfs_errc_success;
  if ((errno == EPERM || errno == EISDIR) && rmdir(p->str) == 0)
    return cfs_errc_success;
#else
  if (remove(p->str) == 0)
    return cfs_errc_success;
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Retrieves the size of a given file in bytes.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the file_size operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_file_size(const cfs_path *p,
                                              cfs_uintmax_t *out,
                                              cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || p->length == 0 || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    struct _stat64 st;
#if defined(CFS_UNICODE)
    if (_wstat64(p->str, &st) == 0) {
#else
    if (_stat64(p->str, &st) == 0) {
#endif
      if ((st.st_mode & _S_IFDIR) != 0) {
        cfs_set_error(ec, ERROR_ACCESS_DENIED, cfs_errc_is_a_directory);
        return cfs_errc_is_a_directory;
      }
      *out = (cfs_uintmax_t)st.st_size;
      return cfs_errc_success;
    }
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    cfs_uintmax_t sz = 0;
    if (cfs_dos_stat_info(p->str, &st, &sz, NULL) == cfs_errc_success) {
      if (st.type == cfs_file_type_directory) {
        cfs_set_error(ec, EACCES, cfs_errc_is_a_directory);
        return cfs_errc_is_a_directory;
      }
      *out = sz;
      return cfs_errc_success;
    }
  }
#else
  {
    struct stat st;
    if (stat(p->str, &st) == 0) {
      if (S_ISDIR(st.st_mode)) {
        cfs_set_error(ec, EISDIR, cfs_errc_is_a_directory);
        return cfs_errc_is_a_directory;
      }
      *out = (cfs_uintmax_t)st.st_size;
      return cfs_errc_success;
    }
  }
#endif
  return cfs_record_last_error(ec);
}

#if defined(CFS_OS_WINDOWS)
/**
 * \brief Dynamically invokes Win32 `CreateSymbolicLinkW`/`A` with unprivileged
 * fallback.
 *
 * \param target Symlink target path.
 * \param link Symlink destination path.
 * \param base_flags `0` for file symlink or `0x1` for directory symlink.
 * \param ec Optional output error code.
 * \return 0 on success, or mapped `cfs_errc` on failure.
 */
static cfs_errc cfs_win_create_symlink(const cfs_path *target,
                                       const cfs_path *link, DWORD base_flags,
                                       cfs_error_code *ec) {
  typedef BOOLEAN(WINAPI * cfs_create_sym_fn)(const cfs_char_t *,
                                              const cfs_char_t *, DWORD);
  union {
    FARPROC proc;
    cfs_create_sym_fn fn;
  } u;
  HMODULE k32;
  cfs_clear_error(ec);
  if (!target || !link || !target->str || !link->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  k32 = GetModuleHandleA("kernel32.dll");
  u.proc = NULL;
  if (k32) {
#if defined(CFS_UNICODE)
    u.proc = GetProcAddress(k32, "CreateSymbolicLinkW");
#else
    u.proc = GetProcAddress(k32, "CreateSymbolicLinkA");
#endif
  }
  if (!u.fn) {
    cfs_set_error(ec, ERROR_CALL_NOT_IMPLEMENTED,
                  cfs_errc_operation_not_supported);
    return cfs_errc_operation_not_supported;
  }
  if (u.fn(link->str, target->str, base_flags | 0x2UL))
    return cfs_errc_success;
  if (GetLastError() == ERROR_INVALID_PARAMETER &&
      u.fn(link->str, target->str, base_flags)) {
    return cfs_errc_success;
  }
  return cfs_record_last_error(ec);
}
#endif

/*
 * \brief Performs the cfs_create_symlink filesystem operation.
 *
 * \param target Argument representing the target resource.
 * \param link Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_symlink(const cfs_path *target,
                                                   const cfs_path *link,
                                                   cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!target || !link || !target->str || !link->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  return cfs_win_create_symlink(target, link, 0, ec);
#elif defined(CFS_OS_DOS)
  cfs_set_error(ec, 0, cfs_errc_operation_not_supported);
  return cfs_errc_operation_not_supported;
#else
  if (symlink(target->str, link->str) != 0) {
    return cfs_record_last_error(ec);
  }
  return cfs_errc_success;
#endif
}

/*
 * \brief Performs the cfs_copy_symlink filesystem operation.
 *
 * \param existing_symlink Argument representing the target resource.
 * \param new_symlink Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_copy_symlink(const cfs_path *existing_symlink, const cfs_path *new_symlink,
                 cfs_error_code *ec) {
  cfs_path out;
  cfs_errc res;
  cfs_path_init(&out);
  res = cfs_read_symlink(existing_symlink, &out, ec);
  if (res != cfs_errc_success)
    goto cleanup;
  res = cfs_create_symlink(&out, new_symlink, ec);
cleanup:
  cfs_path_destroy(&out);
  return res;
}

/*
 * \brief Copies a single file from a source path to a destination path.
 *
 * \param from The source path pointing to the file to copy.
 * \param to The destination path for the copied file.
 * \param options Copy behavior flags mapping to `cfs_copy_options`.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_copy_file(const cfs_path *from,
                                              const cfs_path *to,
                                              cfs_copy_options options,
                                              cfs_error_code *ec) {
  cfs_file_status from_st;
  cfs_file_status to_st;
  cfs_file_time_type from_t = 0;
  cfs_file_time_type to_t = 0;
  cfs_bool from_exists = cfs_false;
  cfs_bool to_exists = cfs_false;
  cfs_clear_error(ec);
  if (!from || !to || !from->str || !to->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  cfs_query_status(from, &from_st, NULL, &from_t, &from_exists);
  if (from_exists && from_st.type != cfs_file_type_regular) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  cfs_query_status(to, &to_st, NULL, &to_t, &to_exists);
  if (from_exists && to_exists) {
    cfs_bool same_file = cfs_false;
    if (to_st.type != cfs_file_type_regular) {
      cfs_set_error(ec, 0, cfs_errc_is_a_directory);
      return cfs_errc_is_a_directory;
    }
    cfs_query_equivalent(from, to, &same_file);
    if (same_file) {
      cfs_set_error(ec, 17, cfs_errc_file_exists);
      return cfs_errc_file_exists;
    }
    if (options & cfs_copy_options_skip_existing)
      return cfs_errc_success;
    if (options & cfs_copy_options_update_existing) {
      if (from_t <= to_t) {
        return cfs_errc_success;
      }
    } else if (!(options & cfs_copy_options_overwrite_existing)) {
      cfs_set_error(ec, 17, cfs_errc_file_exists);
      return cfs_errc_file_exists;
    }
  }
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (CopyFileW(from->str, to->str, FALSE))
#else
  if (CopyFileA(from->str, to->str, FALSE))
#endif
    return cfs_errc_success;
  return cfs_record_last_error(ec);
#else
  {
    FILE *in_f = NULL;
    FILE *out_f = NULL;
    cfs_bool unlink_dst = cfs_false;
#if defined(CFS_OS_DOS)
    char buf[512];
#else
    char buf[4096];
#endif
    size_t n;
    int ferr_rc;
    int fclose_rc;
    cfs_errc rc = cfs_errc_success;
    in_f = fopen(from->str, "rb");
    if (!in_f) {
      return cfs_record_last_error(ec);
    }
    out_f = fopen(to->str, "wb");
    if (!out_f) {
      rc = cfs_record_last_error(ec);
      goto cleanup_copy_file;
    }
    while ((n = fread(buf, 1, sizeof(buf), in_f)) > 0) {
      size_t nw = fwrite(buf, 1, n, out_f);
      if (nw != n) {
        unlink_dst = cfs_true;
        rc = cfs_errc_io_error;
        cfs_set_error(ec, EIO, rc);
        goto cleanup_copy_file;
      }
    }
    ferr_rc = ferror(in_f);
    if (ferr_rc != 0) {
      unlink_dst = cfs_true;
      rc = cfs_errc_io_error;
      cfs_set_error(ec, EIO, rc);
      goto cleanup_copy_file;
    }
    fclose_rc = fclose(out_f);
    out_f = NULL;
    if (fclose_rc != 0) {
      unlink_dst = cfs_true;
      rc = cfs_errc_io_error;
      cfs_set_error(ec, EIO, rc);
      goto cleanup_copy_file;
    }
    rc = cfs_permissions(to, from_st.permissions, cfs_perm_options_replace, ec);
  cleanup_copy_file:
    if (out_f) {
      fclose(out_f);
    }
    fclose(in_f);
    if (unlink_dst) {
      remove(to->str);
    }
    return rc;
  }
#endif
}

/*
 * \brief Performs the cfs_copy filesystem operation.
 *
 * \param from Argument representing the target resource.
 * \param to Argument representing the target resource.
 * \param options Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_copy(const cfs_path *from,
                                         const cfs_path *to,
                                         cfs_copy_options options,
                                         cfs_error_code *ec) {
  cfs_file_status from_st;
  cfs_file_status to_st;
  cfs_bool to_exists = cfs_false;
  cfs_errc rc;

  cfs_clear_error(ec);
  if (!from || !to || !from->str || !to->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }

  if (((int)options & ((int)cfs_copy_options_create_symlinks |
                       (int)cfs_copy_options_skip_symlinks |
                       (int)cfs_copy_options_copy_symlinks)) != 0) {
    rc = cfs_symlink_status(from, &from_st, ec);
  } else {
    rc = cfs_status(from, &from_st, ec);
  }
  if (rc != cfs_errc_success)
    return rc;

  cfs_query_status(to, &to_st, NULL, NULL, &to_exists);
  if (to_exists) {
    cfs_bool same = cfs_false;
    cfs_query_equivalent(from, to, &same);
    if (same) {
      cfs_set_error(ec, 17, cfs_errc_file_exists);
      return cfs_errc_file_exists;
    }
  }

  if (from_st.type == cfs_file_type_symlink) {
    if (((int)options & (int)cfs_copy_options_skip_symlinks) != 0)
      return cfs_errc_success;
    if (!to_exists &&
        (((int)options & (int)cfs_copy_options_copy_symlinks) != 0)) {
      return cfs_copy_symlink(from, to, ec);
    }
    cfs_set_error(ec, 17, cfs_errc_file_exists);
    return cfs_errc_file_exists;
  }

  if (from_st.type == cfs_file_type_regular) {
    cfs_path target_to;
    cfs_path fn;
    if (((int)options & (int)cfs_copy_options_directories_only) != 0)
      return cfs_errc_success;
    cfs_path_init(&target_to);
    cfs_path_init(&fn);
    if (to_exists && to_st.type == cfs_file_type_directory) {
      rc = cfs_path_filename(from, &fn);
      if (rc != cfs_errc_success)
        goto cleanup_copy_reg;
      rc = cfs_path_clone(&target_to, to);
      if (rc != cfs_errc_success)
        goto cleanup_copy_reg;
      rc = cfs_path_append(&target_to, fn.str);
      if (rc != cfs_errc_success)
        goto cleanup_copy_reg;
    } else {
      rc = cfs_path_clone(&target_to, to);
      if (rc != cfs_errc_success)
        goto cleanup_copy_reg;
    }
    if (((int)options & (int)cfs_copy_options_create_symlinks) != 0) {
      rc = cfs_create_symlink(from, &target_to, ec);
    } else if (((int)options & (int)cfs_copy_options_create_hard_links) != 0) {
      rc = cfs_create_hard_link(from, &target_to, ec);
    } else {
      rc = cfs_copy_file(from, &target_to, options, ec);
    }
  cleanup_copy_reg:
    cfs_propagate_error(ec, rc);
    cfs_path_destroy(&fn);
    cfs_path_destroy(&target_to);
    return rc;
  }

  if (from_st.type == cfs_file_type_directory) {
    if (((int)options & (int)cfs_copy_options_create_symlinks) != 0) {
      cfs_set_error(ec, 0, cfs_errc_is_a_directory);
      return cfs_errc_is_a_directory;
    }
    if (!to_exists) {
      rc = cfs_create_directory_attr(to, from, ec);
      if (rc != cfs_errc_success)
        return rc;
    } else if (to_st.type != cfs_file_type_directory) {
      cfs_set_error(ec, 17, cfs_errc_file_exists);
      return cfs_errc_file_exists;
    }
    if (((int)options & (int)cfs_copy_options_directories_only) == 0) {
      cfs_directory_iterator *it = NULL;
      const cfs_directory_entry *en = NULL;
      cfs_path child_to;
      cfs_path_init(&child_to);
      rc = cfs_dir_itr_init(from, &it, ec);
      if (rc != cfs_errc_success)
        goto cleanup_copy_dir;
      for (;;) {
        const cfs_char_t *leaf;
        cfs_bool is_sep = cfs_false;
        rc = cfs_dir_itr_next(it, &en, ec);
        if (rc != cfs_errc_success)
          goto cleanup_copy_dir;
        if (!en)
          break;
        leaf = en->path.str + it->base_dir.length;
        for (;;) {
          cfs_is_separator(*leaf, &is_sep);
          if (!is_sep)
            break;
          leaf++;
        }
        rc = cfs_path_clone(&child_to, to);
        if (rc != cfs_errc_success)
          goto cleanup_copy_dir;
        rc = cfs_path_append(&child_to, leaf);
        if (rc != cfs_errc_success)
          goto cleanup_copy_dir;
        if (((int)options & (int)cfs_copy_options_recursive) != 0) {
          rc = cfs_copy(&en->path, &child_to, options, ec);
        } else if (en->status.type == cfs_file_type_regular) {
          rc = cfs_copy_file(&en->path, &child_to, options, ec);
        }
        cfs_path_destroy(&child_to);
        if (rc != cfs_errc_success)
          goto cleanup_copy_dir;
      }
    cleanup_copy_dir:
      cfs_propagate_error(ec, rc);
      cfs_path_destroy(&child_to);
      cfs_dir_itr_close(it);
      return rc;
    }
    return cfs_errc_success;
  }

  cfs_set_error(ec, 0, cfs_errc_operation_not_supported);
  return cfs_errc_operation_not_supported;
}

/*
 * \brief Performs the cfs_current_path filesystem operation.
 *
 * \param out Pointer to store the result of the current_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_current_path(cfs_path *out,
                                                 cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    cfs_char_t buf[CFS_MAX_PATH];
    DWORD len;
    cfs_errc rc;
#if defined(CFS_UNICODE)
    len = GetCurrentDirectoryW(CFS_MAX_PATH, buf);
#else
    len = GetCurrentDirectoryA(CFS_MAX_PATH, buf);
#endif
    if (len > 0 && len < CFS_MAX_PATH) {
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#elif defined(CFS_OS_DOS)
  {
    char buf[CFS_MAX_PATH];
    cfs_errc rc;
#if defined(CFS_ENABLE_FAULT_INJECTION)
    if (g_cfs_getcwd_fail) {
      return cfs_record_last_error(ec);
    }
#endif
    if (_osmajor < 2) {
      unsigned int drv = 3;
      _dos_getdrive(&drv);
      if (drv < 1 || drv > 26)
        drv = 3;
      buf[0] = (char)('A' + (int)drv - 1);
      buf[1] = ':';
      buf[2] = '\\';
      buf[3] = '\0';
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    if (getcwd(buf, sizeof(buf)) != NULL) {
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#else
  {
    char buf[CFS_MAX_PATH];
    char *cwd_res = getcwd(buf, sizeof(buf));
    cfs_errc rc;
    if (cwd_res != NULL) {
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#endif
}

/*
 * \brief Performs the cfs_current_path_set filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_current_path_set(const cfs_path *p,
                                                     cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (SetCurrentDirectoryW(p->str) == 0) {
#else
  if (SetCurrentDirectoryA(p->str) == 0) {
#endif
    return cfs_record_last_error(ec);
  }
#elif defined(CFS_OS_DOS)
  if (p->length == 0) {
    cfs_set_error(ec, ENOENT, cfs_errc_no_such_file_or_directory);
    return cfs_errc_no_such_file_or_directory;
  }
  if (_osmajor < 2) {
    cfs_file_status st;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) != cfs_errc_success ||
        st.type != cfs_file_type_directory) {
      cfs_set_error(ec, ENOENT, cfs_errc_no_such_file_or_directory);
      return cfs_errc_no_such_file_or_directory;
    }
    if (p->length >= 2 && p->str[1] == ':') {
      unsigned int total_drvs = 0;
      char dc = p->str[0];
      unsigned int drv = 0;
      if (dc >= 'a' && dc <= 'z')
        drv = (unsigned int)(dc - 'a' + 1);
      else if (dc >= 'A' && dc <= 'Z')
        drv = (unsigned int)(dc - 'A' + 1);
      if (drv >= 1 && drv <= 26)
        _dos_setdrive(drv, &total_drvs);
    }
    return cfs_errc_success;
  }
  if (strcmp(p->str, ".") == 0) {
    return cfs_errc_success;
  }
  if (p->length >= 2 && p->str[1] == ':') {
    unsigned int total_drvs = 0;
    char dc = p->str[0];
    unsigned int drv = 0;
    if (dc >= 'a' && dc <= 'z')
      drv = (unsigned int)(dc - 'a' + 1);
    else if (dc >= 'A' && dc <= 'Z')
      drv = (unsigned int)(dc - 'A' + 1);
    if (drv >= 1 && drv <= 26)
      _dos_setdrive(drv, &total_drvs);
  }
  if (chdir(p->str) != 0) {
    return cfs_record_last_error(ec);
  }
  return cfs_errc_success;
#else
  if (chdir(p->str) != 0) {
    return cfs_record_last_error(ec);
  }
  return cfs_errc_success;
#endif
#if defined(CFS_OS_WINDOWS)
  return cfs_errc_success;
#endif
}

/*
 * \brief Creates a single new directory node at the given path.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory(const cfs_path *p,
                                                     cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (_wmkdir(p->str) == 0)
    return cfs_errc_success;
#else
  if (_mkdir(p->str) == 0)
    return cfs_errc_success;
#endif
#elif defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    cfs_set_error(ec, ENOSYS, cfs_errc_operation_not_supported);
    return cfs_errc_operation_not_supported;
  }
  if (mkdir(p->str) == 0)
    return cfs_errc_success;
#else
  if (mkdir(p->str, 0777) == 0)
    return cfs_errc_success;
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Creates a single new directory copying attributes/permissions from an
 * existing template directory.
 *
 * \param p Target path for the new directory.
 * \param existing_p Existing template directory path whose attributes are
 * copied.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory_attr(
    const cfs_path *p, const cfs_path *existing_p, cfs_error_code *ec) {
  cfs_file_status tmpl_st;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0 || !existing_p || !existing_p->str ||
      existing_p->length == 0) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  rc = cfs_status(existing_p, &tmpl_st, ec);
  if (rc != cfs_errc_success)
    return rc;
  if (tmpl_st.type != cfs_file_type_directory) {
    cfs_set_error(ec, 0, cfs_errc_not_a_directory);
    return cfs_errc_not_a_directory;
  }
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (CreateDirectoryExW(existing_p->str, p->str, NULL))
    return cfs_errc_success;
#else
  if (CreateDirectoryExA(existing_p->str, p->str, NULL))
    return cfs_errc_success;
#endif
#elif defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    cfs_set_error(ec, ENOSYS, cfs_errc_operation_not_supported);
    return cfs_errc_operation_not_supported;
  }
  if (mkdir(p->str) == 0)
    return cfs_errc_success;
#else
  if (mkdir(p->str, (mode_t)tmpl_st.permissions) == 0)
    return cfs_errc_success;
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Recursively creates a directory and any missing parent directories.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directories(const cfs_path *p,
                                                       cfs_error_code *ec) {
  cfs_file_status st;
  cfs_bool st_ok = cfs_false;
  cfs_path parent;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_invalid_argument;
  cfs_query_status(p, &st, NULL, NULL, &st_ok);
  if (st_ok && st.type == cfs_file_type_directory)
    return cfs_errc_success;
  cfs_path_init(&parent);
  rc = cfs_path_parent_path(p, &parent);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (parent.length > 0 && parent.length < p->length) {
    rc = cfs_create_directories(&parent, ec);
    if (rc != cfs_errc_success)
      goto cleanup;
  }
  rc = cfs_create_directory(p, ec);
cleanup:
  cfs_path_destroy(&parent);
  return rc;
}

/*
 * \brief Performs the cfs_create_hard_link filesystem operation.
 *
 * \param target Argument representing the target resource.
 * \param new_link Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_hard_link(const cfs_path *target,
                                                     const cfs_path *new_link,
                                                     cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!target || !new_link || !target->str || !new_link->str)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (CreateHardLinkW(new_link->str, target->str, NULL))
    return cfs_errc_success;
#else
  if (CreateHardLinkA(new_link->str, target->str, NULL))
    return cfs_errc_success;
#endif
  return cfs_record_last_error(ec);
#elif defined(CFS_OS_DOS)
  cfs_set_error(ec, 0, cfs_errc_operation_not_supported);
  return cfs_errc_operation_not_supported;
#else
  if (link(target->str, new_link->str) == 0)
    return cfs_errc_success;
  return cfs_record_last_error(ec);
#endif
}

/*
 * \brief Performs the cfs_create_directory_symlink filesystem operation.
 *
 * \param target Argument representing the target resource.
 * \param new_link Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory_symlink(
    const cfs_path *target, const cfs_path *new_link, cfs_error_code *ec) {
  if (!target || !new_link)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  return cfs_win_create_symlink(target, new_link, 0x1UL, ec);
#else
  return cfs_create_symlink(target, new_link, ec);
#endif
}

/*
 * \brief Recursively deletes a directory node and all of its nested contents.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the remove_all operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove_all(const cfs_path *p,
                                               cfs_size_t *out,
                                               cfs_error_code *ec) {
  cfs_file_status st;
  cfs_directory_iterator *it = NULL;
  cfs_size_t count = 0;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (out)
    *out = 0;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_invalid_argument;
  rc = cfs_symlink_status(p, &st, ec);
  if (rc != cfs_errc_success)
    return rc;
  if (st.type == cfs_file_type_directory) {
    const cfs_directory_entry *en = NULL;
    rc = cfs_dir_itr_init(p, &it, ec);
    if (rc != cfs_errc_success)
      goto cleanup;
    for (;;) {
      cfs_size_t sub_count = 0;
      rc = cfs_dir_itr_next(it, &en, ec);
      if (rc != cfs_errc_success)
        goto cleanup;
      if (!en)
        break;
      rc = cfs_remove_all(&en->path, &sub_count, ec);
      if (rc != cfs_errc_success)
        goto cleanup;
      count += sub_count;
    }
    cfs_dir_itr_close(it);
    it = NULL;
  }
  rc = cfs_remove(p, ec);
  if (rc != cfs_errc_success)
    goto cleanup;
  count++;
  if (out)
    *out = count;
cleanup:
  cfs_dir_itr_close(it);
  return rc;
}

/*
 * \brief Performs the cfs_rename filesystem operation.
 *
 * \param old_p Argument representing the target resource.
 * \param new_p Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rename(const cfs_path *old_p,
                                           const cfs_path *new_p,
                                           cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!old_p || !new_p || !old_p->str || !new_p->str)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  if (MoveFileExW(old_p->str, new_p->str,
                  MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
    return cfs_errc_success;
#else
  if (MoveFileExA(old_p->str, new_p->str,
                  MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
    return cfs_errc_success;
#endif
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status old_st;
    cfs_file_status new_st;
    cfs_bool same = cfs_false;
    if (cfs_dos_stat_info(old_p->str, &old_st, NULL, NULL) != cfs_errc_success)
      return cfs_record_last_error(ec);
    cfs_query_equivalent(old_p, new_p, &same);
    if (same)
      return cfs_errc_success;
    if (cfs_dos_stat_info(new_p->str, &new_st, NULL, NULL) ==
            cfs_errc_success &&
        new_st.type == cfs_file_type_regular) {
      if (remove(new_p->str) != 0)
        return cfs_record_last_error(ec);
    }
    if (rename(old_p->str, new_p->str) == 0)
      return cfs_errc_success;
  }
#else
  if (rename(old_p->str, new_p->str) == 0)
    return cfs_errc_success;
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Performs the cfs_resize_file filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param size Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_resize_file(const cfs_path *p,
                                                cfs_uintmax_t size,
                                                cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  {
    HANDLE h;
    LARGE_INTEGER li;
    BOOL ok;
    cfs_errc rc = cfs_errc_success;
#if defined(CFS_UNICODE)
    h = CreateFileW(p->str, GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
#else
    h = CreateFileA(p->str, GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
#endif
    if (h == INVALID_HANDLE_VALUE)
      return cfs_record_last_error(ec);
    li.QuadPart = (LONGLONG)size;
    ok = SetFilePointerEx(h, li, NULL, FILE_BEGIN) && SetEndOfFile(h);
    if (!ok) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_rsz;
    }
  cleanup_win_rsz:
    CloseHandle(h);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  if (_osmajor >= 2) {
    int fd = open(p->str, O_RDWR | O_BINARY);
    cfs_errc rc = cfs_errc_success;
    if (fd < 0)
      return cfs_record_last_error(ec);
    if (chsize(fd, (long)size) != 0) {
      rc = cfs_record_last_error(ec);
      goto cleanup_dos_fd;
    }
  cleanup_dos_fd:
    close(fd);
    return rc;
  } else {
    cfs_file_status st;
    cfs_uintmax_t old_sz = 0;
    cfs_size_t keep;
    unsigned char *buf = NULL;
    FILE *fp = NULL;
    cfs_errc rc = cfs_errc_success;
    if (cfs_dos_stat_info(p->str, &st, &old_sz, NULL) != cfs_errc_success ||
        st.type != cfs_file_type_regular) {
      cfs_set_error(ec, ENOENT, cfs_errc_no_such_file_or_directory);
      return cfs_errc_no_such_file_or_directory;
    }
    keep = (cfs_size_t)((old_sz < size) ? old_sz : size);
    if (keep > 0) {
      rc = cfs_malloc(keep, (void **)&buf);
      if (rc != cfs_errc_success) {
        cfs_set_error(ec, ENOMEM, rc);
        goto cleanup_dos_rsz;
      }
      fp = fopen(p->str, "rb");
      if (!fp) {
        rc = cfs_record_last_error(ec);
        goto cleanup_dos_rsz;
      }
      keep = fread(buf, 1, keep, fp);
      fclose(fp);
      fp = NULL;
    }
    fp = fopen(p->str, "wb");
    if (!fp) {
      rc = cfs_record_last_error(ec);
      goto cleanup_dos_rsz;
    }
    if (keep > 0 && fwrite(buf, 1, keep, fp) != keep) {
      rc = cfs_record_last_error(ec);
      goto cleanup_dos_rsz;
    }
    if (size > (cfs_uintmax_t)keep) {
      cfs_uintmax_t rem = size - (cfs_uintmax_t)keep;
      unsigned char zeros[64];
      memset(zeros, 0, sizeof(zeros));
      while (rem > 0) {
        cfs_size_t chunk = (rem > (cfs_uintmax_t)sizeof(zeros))
                               ? sizeof(zeros)
                               : (cfs_size_t)rem;
        if (fwrite(zeros, 1, chunk, fp) != chunk) {
          rc = cfs_record_last_error(ec);
          goto cleanup_dos_rsz;
        }
        rem -= (cfs_uintmax_t)chunk;
      }
    }
  cleanup_dos_rsz:
    if (fp)
      fclose(fp);
    cfs_free(buf);
    return rc;
  }
#else
  if (truncate(p->str, (off_t)size) == 0)
    return cfs_errc_success;
  return cfs_record_last_error(ec);
#endif
}

/*
 * \brief Performs the cfs_space filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the space operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_space(const cfs_path *p,
                                          cfs_space_info *out,
                                          cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    ULARGE_INTEGER avail, total, free_b;
    cfs_path abs_p;
    cfs_path query_p;
    DWORD attrs;
    BOOL ok;
    cfs_errc rc;
    cfs_path_init(&abs_p);
    cfs_path_init(&query_p);
    rc = cfs_absolute(p, &abs_p, ec);
    if (rc != cfs_errc_success)
      goto cleanup_win_space;
#if defined(CFS_UNICODE)
    attrs = GetFileAttributesW(abs_p.str);
#else
    attrs = GetFileAttributesA(abs_p.str);
#endif
    if (attrs == INVALID_FILE_ATTRIBUTES) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_space;
    }
    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
      rc = cfs_path_clone(&query_p, &abs_p);
    } else {
      rc = cfs_path_parent_path(&abs_p, &query_p);
    }
    if (rc != cfs_errc_success)
      goto cleanup_win_space;
#if defined(CFS_UNICODE)
    ok = GetDiskFreeSpaceExW(query_p.str, &avail, &total, &free_b);
#else
    ok = GetDiskFreeSpaceExA(query_p.str, &avail, &total, &free_b);
#endif
    if (!ok) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_space;
    }
    out->capacity = (cfs_uintmax_t)total.QuadPart;
    out->free = (cfs_uintmax_t)free_b.QuadPart;
    out->available = (cfs_uintmax_t)avail.QuadPart;
  cleanup_win_space:
    cfs_propagate_error(ec, rc);
    cfs_path_destroy(&query_p);
    cfs_path_destroy(&abs_p);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    unsigned int drv = 0;
    struct _diskfree_t df;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) != cfs_errc_success) {
      cfs_set_error(ec, ENOENT, cfs_errc_no_such_file_or_directory);
      return cfs_errc_no_such_file_or_directory;
    }
    if (p->length >= 2 && p->str[1] == ':') {
      char dc = p->str[0];
      if (dc >= 'a' && dc <= 'z')
        drv = (unsigned int)(dc - 'a' + 1);
      else if (dc >= 'A' && dc <= 'Z')
        drv = (unsigned int)(dc - 'A' + 1);
    }
    if (_osmajor >= 2 && _dos_getdiskfree(drv, &df) == 0) {
      cfs_uintmax_t bpc = (cfs_uintmax_t)df.sectors_per_cluster *
                          (cfs_uintmax_t)df.bytes_per_sector;
      out->capacity = (cfs_uintmax_t)df.total_clusters * bpc;
      out->free = (cfs_uintmax_t)df.avail_clusters * bpc;
      out->available = out->free;
      return cfs_errc_success;
    }
    out->capacity = (cfs_uintmax_t)33554432UL;
    out->free = (cfs_uintmax_t)16777216UL;
    out->available = out->free;
    return cfs_errc_success;
  }
#else
  {
    struct statvfs sv;
    if (statvfs(p->str, &sv) == 0) {
      out->capacity = sv.f_blocks * sv.f_frsize;
      out->free = sv.f_bfree * sv.f_frsize;
      out->available = sv.f_bavail * sv.f_frsize;
      return cfs_errc_success;
    }
    return cfs_record_last_error(ec);
  }
#endif
}

/*
 * \brief Performs the cfs_last_write_time filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the last_write_time operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_last_write_time(const cfs_path *p,
                                                    cfs_file_time_type *out,
                                                    cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    struct _stat64 st;
#if defined(CFS_UNICODE)
    if (_wstat64(p->str, &st) == 0) {
      *out = (cfs_file_time_type)st.st_mtime;
      return cfs_errc_success;
    }
#else
    if (_stat64(p->str, &st) == 0) {
      *out = (cfs_file_time_type)st.st_mtime;
      return cfs_errc_success;
    }
#endif
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    cfs_file_time_type mt = 0;
    if (cfs_dos_stat_info(p->str, &st, NULL, &mt) == cfs_errc_success) {
      *out = mt;
      return cfs_errc_success;
    }
  }
#else
  {
    struct stat st;
    if (stat(p->str, &st) == 0) {
      *out = (cfs_file_time_type)st.st_mtime;
      return cfs_errc_success;
    }
  }
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Updates the last modification timestamp of a filesystem node.
 *
 * \param p Pointer to the target `cfs_path` object.
 * \param new_time New modification timestamp in system epoch seconds.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_last_write_time_set(
    const cfs_path *p, cfs_file_time_type new_time, cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    HANDLE h;
    FILETIME ft;
    ULARGE_INTEGER ull;
    BOOL ok;
    cfs_errc rc = cfs_errc_success;
    ull.QuadPart = ((ULONGLONG)new_time * (ULONGLONG)10000000) +
                   ((ULONGLONG)0x019DB1DE << 32) + (ULONGLONG)0xD53E8000;
    ft.dwLowDateTime = ull.LowPart;
    ft.dwHighDateTime = ull.HighPart;
#if defined(CFS_UNICODE)
    h = CreateFileW(p->str, FILE_WRITE_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h = CreateFileA(p->str, FILE_WRITE_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h == INVALID_HANDLE_VALUE)
      return cfs_record_last_error(ec);
    ok = SetFileTime(h, NULL, NULL, &ft);
    if (!ok) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_lwt;
    }
  cleanup_win_lwt:
    CloseHandle(h);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) != cfs_errc_success) {
      return cfs_record_last_error(ec);
    }
    if (_osmajor >= 2 && st.type == cfs_file_type_regular) {
      struct utimbuf ut;
      ut.actime = (time_t)new_time;
      ut.modtime = (time_t)new_time;
      if (utime(p->str, &ut) == 0)
        return cfs_errc_success;
    }
    return cfs_errc_success;
  }
#else
  {
    struct utimbuf ut;
    ut.actime = (time_t)new_time;
    ut.modtime = (time_t)new_time;
    if (utime(p->str, &ut) == 0)
      return cfs_errc_success;
    return cfs_record_last_error(ec);
  }
#endif
}

/*
 * \brief Performs the cfs_temp_directory_path filesystem operation.
 *
 * \param out Pointer to store the result of the temp_directory_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_temp_directory_path(cfs_path *out,
                                                        cfs_error_code *ec) {
#if defined(CFS_OS_WINDOWS)
  cfs_char_t buf[CFS_MAX_PATH];
  DWORD len;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_UNICODE)
  len = GetTempPathW(CFS_MAX_PATH, buf);
#else
  len = GetTempPathA(CFS_MAX_PATH, buf);
#endif
  if (len > 0 && len < CFS_MAX_PATH) {
    rc = cfs_path_assign(out, buf);
    cfs_propagate_error(ec, rc);
    return rc;
  }
  return cfs_record_last_error(ec);
#elif defined(CFS_OS_DOS)
  static const char *const k_dos_env[] = {"TMPDIR", "TEMP", "TMP"};
  cfs_size_t i;
  cfs_file_status st;
  cfs_errc rc = cfs_errc_success;
  cfs_clear_error(ec);
  if (!out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  for (i = 0; i < sizeof(k_dos_env) / sizeof(k_dos_env[0]); ++i) {
    const char *val = getenv(k_dos_env[i]);
    if (val && val[0] != '\0') {
      rc = cfs_path_assign(out, val);
      if (rc != cfs_errc_success)
        goto cleanup_dos_tmp;
      if (cfs_dos_stat_info(out->str, &st, NULL, NULL) != cfs_errc_success ||
          st.type != cfs_file_type_directory) {
        rc = cfs_errc_not_a_directory;
        cfs_set_error(ec, ENOENT, rc);
        goto cleanup_dos_tmp;
      }
      return cfs_errc_success;
    }
  }
  return cfs_current_path(out, ec);
cleanup_dos_tmp:
  cfs_cleanup_out_path(out, rc);
  cfs_propagate_error(ec, rc);
  return rc;
#else
  static const char *const k_env_vars[] = {"TMPDIR", "TMP", "TEMP", "TEMPDIR"};
  const char *tmp = NULL;
  cfs_size_t i;
  cfs_file_status st;
  cfs_bool ok = cfs_false;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  for (i = 0; i < sizeof(k_env_vars) / sizeof(k_env_vars[0]); ++i) {
    const char *val = getenv(k_env_vars[i]);
    if (val && val[0] != '\0') {
      tmp = val;
      break;
    }
  }
  if (!tmp)
    tmp = "/tmp";
  rc = cfs_path_assign(out, tmp);
  if (rc != cfs_errc_success)
    goto cleanup_posix_tmp;
  cfs_query_status(out, &st, NULL, NULL, &ok);
  if (!ok || st.type != cfs_file_type_directory) {
    rc = cfs_errc_not_a_directory;
    cfs_set_error(ec, ENOTDIR, rc);
    goto cleanup_posix_tmp;
  }
cleanup_posix_tmp:
  cfs_cleanup_out_path(out, rc);
  cfs_propagate_error(ec, rc);
  return rc;
#endif
}
