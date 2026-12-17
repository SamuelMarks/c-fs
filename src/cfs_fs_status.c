/**
 * \file cfs_fs_status.c
 * \brief Filesystem status inspection, type predicates, permissions,
 * equivalence, and canonical resolution.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

#if defined(CFS_OS_DOS)
/*
 * @brief Queries status, byte size, and modification time on
 * MS-DOS 1.25/2.0/4.0.
 *
 * @param path Narrow DOS path string to inspect.
 * @param out_status Optional status structure to populate.
 * @param out_size Optional file size output pointer.
 * @param out_mtime Optional modification timestamp output pointer.
 * @return `cfs_errc_success` if the node exists on disk, otherwise a non-zero
 * `cfs_errc`.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc
cfs_dos_stat_info(const char *path, cfs_file_status *out_status,
                  cfs_uintmax_t *out_size, cfs_file_time_type *out_mtime) {
  char clean[CFS_MAX_PATH];
  cfs_size_t len;
  if (out_status) {
    out_status->type = cfs_file_type_not_found;
    out_status->permissions = (cfs_perms)0;
  }
  if (out_size)
    *out_size = 0;
  if (out_mtime)
    *out_mtime = 0;
  if (!path || path[0] == '\0') {
    errno = ENOENT;
    return cfs_errc_no_such_file_or_directory;
  }
  len = strlen(path);
  if (len >= CFS_MAX_PATH) {
    errno = ENAMETOOLONG;
    return cfs_errc_filename_too_long;
  }
  CFS_STRCPY_SAFE(clean, sizeof(clean), path);
  while (len > 1 && (clean[len - 1] == '\\' || clean[len - 1] == '/')) {
    if (len == 3 && clean[1] == ':')
      break;
    clean[--len] = '\0';
  }
  if (_osmajor >= 2) {
    struct stat st;
    if ((len == 1 &&
         (clean[0] == '\\' || clean[0] == '/' || clean[0] == '.')) ||
        (len == 2 && clean[0] == '.' && clean[1] == '.') ||
        (len == 2 && clean[1] == ':') ||
        (len == 3 && clean[1] == ':' &&
         (clean[2] == '\\' || clean[2] == '/' || clean[2] == '.'))) {
      if (out_status) {
        out_status->type = cfs_file_type_directory;
        out_status->permissions = cfs_perms_all;
      }
      return cfs_errc_success;
    }
    if (stat(clean, &st) == 0) {
      if (out_status)
        cfs_status_from_mode_unchecked((unsigned int)st.st_mode, out_status);
      if (out_size)
        *out_size = (cfs_uintmax_t)st.st_size;
      if (out_mtime)
        *out_mtime = (cfs_file_time_type)st.st_mtime;
      return cfs_errc_success;
    }
    return cfs_errc_no_such_file_or_directory;
  }
  /* MS-DOS 1.25 (_osmajor < 2): flat root directory, FCB-backed handles */
  {
    const char *base = clean;
    unsigned int attr = 0;
    if (len >= 2 && clean[1] == ':')
      base = clean + 2;
    while (*base == '\\' || *base == '/')
      ++base;
    if (base[0] == '.' && (base[1] == '\\' || base[1] == '/')) {
      base += 2;
      while (*base == '\\' || *base == '/')
        ++base;
    }
    if (*base == '\0' || strcmp(base, ".") == 0 || strcmp(base, "..") == 0) {
      if (out_status) {
        out_status->type = cfs_file_type_directory;
        out_status->permissions = cfs_perms_all;
      }
      return cfs_errc_success;
    }
    if (strchr(base, '\\') != NULL || strchr(base, '/') != NULL) {
      errno = ENOENT;
      return cfs_errc_no_such_file_or_directory;
    }
    if (_dos_getfileattr(clean, &attr) != 0) {
      errno = ENOENT;
      return cfs_errc_no_such_file_or_directory;
    }
    if (out_status) {
      out_status->type = cfs_file_type_regular;
      out_status->permissions =
          ((attr & 0x01U) != 0) ? (cfs_perms)0444 : (cfs_perms)0666;
    }
    if (out_size) {
      FILE *fp = fopen(clean, "rb");
      if (fp) {
        long pos = 0;
        if (fseek(fp, 0L, SEEK_END) == 0) {
          pos = ftell(fp);
          if (pos > 0)
            *out_size = (cfs_uintmax_t)pos;
        }
        fclose(fp);
      }
    }
    return cfs_errc_success;
  }
}
#endif

/*
 * @brief Queries filesystem status, size, and modification time of a non-NULL
 * path without recording OS errors.
 *
 * @param p Non-NULL pointer to the path structure to query.
 * @param out Pointer to the status structure to populate.
 * @param out_size Optional pointer to receive file size in bytes.
 * @param out_mtime Optional pointer to receive modification time.
 * @param out_ok Set to `cfs_true` if the node exists, else `cfs_false`.
 */
CFS_INTERNAL void cfs_query_status(const cfs_path *p, cfs_file_status *out,
                                   cfs_uintmax_t *out_size,
                                   cfs_file_time_type *out_mtime,
                                   cfs_bool *out_ok) {
  out->type = cfs_file_type_not_found;
  out->permissions = (cfs_perms)0;
  if (out_size)
    *out_size = 0;
  if (out_mtime)
    *out_mtime = 0;
  *out_ok = cfs_false;
  if (!p->str)
    return;
#if defined(CFS_OS_WINDOWS)
  {
    struct _stat64 st;
#if defined(CFS_UNICODE)
    if (_wstat64(p->str, &st) == 0) {
#else
    if (_stat64(p->str, &st) == 0) {
#endif
      cfs_status_from_mode_unchecked((unsigned int)st.st_mode, out);
      if (out_size)
        *out_size = (cfs_uintmax_t)st.st_size;
      if (out_mtime)
        *out_mtime = (cfs_file_time_type)st.st_mtime;
      *out_ok = cfs_true;
    }
  }
#elif defined(CFS_OS_DOS)
  *out_ok =
      (cfs_dos_stat_info(p->str, out, out_size, out_mtime) == cfs_errc_success)
          ? cfs_true
          : cfs_false;
#else
  {
    struct stat st;
    if (stat(p->str, &st) == 0) {
      cfs_status_from_mode_unchecked((unsigned int)st.st_mode, out);
      if (out_size)
        *out_size = (cfs_uintmax_t)st.st_size;
      if (out_mtime)
        *out_mtime = (cfs_file_time_type)st.st_mtime;
      *out_ok = cfs_true;
    }
  }
#endif
}

/*
 * \brief Evaluates the file status and type of the given path, traversing
 * symlinks.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the status operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status(const cfs_path *p,
                                           cfs_file_status *out,
                                           cfs_error_code *ec) {
  cfs_bool ok = cfs_false;
  cfs_clear_error(ec);
  if (!p || !p->str || !out)
    return cfs_errc_invalid_argument;
  cfs_query_status(p, out, NULL, NULL, &ok);
  if (ok)
    return cfs_errc_success;
  return cfs_record_last_error(ec);
}

/*
 * \brief Evaluates the file status and type of the given path without
 * traversing symlinks.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the symlink_status operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_symlink_status(const cfs_path *p,
                                                   cfs_file_status *out,
                                                   cfs_error_code *ec) {
#if defined(CFS_OS_WINDOWS)
  DWORD attrs;
  cfs_clear_error(ec);
  if (!p || !p->str || !out)
    return cfs_errc_invalid_argument;
#if defined(CFS_UNICODE)
  attrs = GetFileAttributesW(p->str);
#else
  attrs = GetFileAttributesA(p->str);
#endif
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    out->type = cfs_file_type_not_found;
    out->permissions = (cfs_perms)0;
    return cfs_record_last_error(ec);
  }
  if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
    out->type = cfs_file_type_symlink;
    out->permissions = ((attrs & FILE_ATTRIBUTE_READONLY) != 0)
                           ? (cfs_perms)0555
                           : (cfs_perms)0777;
    return cfs_errc_success;
  }
  return cfs_status(p, out, ec);
#elif defined(CFS_OS_DOS)
  return cfs_status(p, out, ec);
#else
  struct stat st;
  cfs_clear_error(ec);
  if (!p || !p->str || !out)
    return cfs_errc_invalid_argument;
  if (lstat(p->str, &st) == 0) {
    return cfs_status_from_mode((unsigned int)st.st_mode, out);
  }
  out->type = cfs_file_type_not_found;
  out->permissions = (cfs_perms)0;
  return cfs_record_last_error(ec);
#endif
}

/*
 * \brief Evaluates if a given file status indicates an existing filesystem
 * node.
 *
 * \param s The file status struct to evaluate.
 * \param out Pointer to store the result of the exists operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_exists(cfs_file_status s, cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type != cfs_file_type_none && s.type != cfs_file_type_not_found)
             ? cfs_true
             : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Checks if a given path corresponds to an existing filesystem node.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the exists_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_exists_path(const cfs_path *p,
                                                cfs_bool *out,
                                                cfs_error_code *ec) {
  cfs_file_status s;
  cfs_bool ok = cfs_false;
  cfs_clear_error(ec);
  if (!p || !out)
    return cfs_errc_invalid_argument;
  cfs_query_status(p, &s, NULL, NULL, &ok);
  return cfs_exists(s, out);
}

/*
 * \brief Performs the cfs_is_block_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_block_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_block_file(cfs_file_status s,
                                                  cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_block) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_character_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_character_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_character_file(cfs_file_status s,
                                                      cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_character) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_directory filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_directory operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_directory(cfs_file_status s,
                                                 cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_directory) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_fifo filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_fifo operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_fifo(cfs_file_status s, cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_fifo) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_other filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_other operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_other(cfs_file_status s, cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type != cfs_file_type_none && s.type != cfs_file_type_not_found &&
          s.type != cfs_file_type_regular &&
          s.type != cfs_file_type_directory && s.type != cfs_file_type_symlink)
             ? cfs_true
             : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_regular_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_regular_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_regular_file(cfs_file_status s,
                                                    cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_regular) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_socket filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_socket operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_socket(cfs_file_status s,
                                              cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_socket) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_symlink filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_symlink operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_symlink(cfs_file_status s,
                                               cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type == cfs_file_type_symlink) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_is_empty_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the is_empty_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_empty_path(const cfs_path *p,
                                                  cfs_bool *out,
                                                  cfs_error_code *ec) {
  cfs_file_status s;
  cfs_uintmax_t sz = 0;
  cfs_bool ok = cfs_false;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!p || !p->str || !out)
    return cfs_errc_invalid_argument;
  cfs_query_status(p, &s, &sz, NULL, &ok);
  if (!ok)
    return cfs_record_last_error(ec);
  if (s.type == cfs_file_type_directory) {
    cfs_directory_iterator *it = NULL;
    const cfs_directory_entry *en = NULL;
    rc = cfs_dir_itr_init(p, &it, ec);
    if (rc != cfs_errc_success)
      goto cleanup_empty_dir;
    rc = cfs_dir_itr_next(it, &en, ec);
    if (rc != cfs_errc_success)
      goto cleanup_empty_dir;
    *out = (en == NULL) ? cfs_true : cfs_false;
  cleanup_empty_dir:
    cfs_dir_itr_close(it);
    return rc;
  }
  *out = (sz == 0) ? cfs_true : cfs_false;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_status_known filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the status_known operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status_known(cfs_file_status s,
                                                 cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (s.type != cfs_file_type_none);
  return cfs_errc_success;
}

/*
 * \brief Converts raw OS `st_mode` bits into a non-NULL `cfs_file_status`.
 *
 * \param raw_mode Raw `st_mode` bitmask from `stat`/`lstat`/`_stat64`.
 * \param out Non-NULL pointer to store the decoded `cfs_file_status`.
 */
CFS_INTERNAL void cfs_status_from_mode_unchecked(unsigned int raw_mode,
                                                 cfs_file_status *out) {
  static const struct {
    unsigned int mask_val;
    cfs_file_type ftype;
  } k_mode_map[] = {
#if defined(CFS_OS_WINDOWS)
      {(unsigned int)_S_IFREG, cfs_file_type_regular},
      {(unsigned int)_S_IFDIR, cfs_file_type_directory},
      {(unsigned int)_S_IFCHR, cfs_file_type_character}
#ifdef _S_IFIFO
      ,
      {(unsigned int)_S_IFIFO, cfs_file_type_fifo}
#endif
#else
      {(unsigned int)S_IFREG, cfs_file_type_regular},
      {(unsigned int)S_IFDIR, cfs_file_type_directory},
      {(unsigned int)S_IFCHR, cfs_file_type_character}
#if defined(S_IFLNK) && (S_IFLNK != 0)
      ,
      {(unsigned int)S_IFLNK, cfs_file_type_symlink}
#endif
#if defined(S_IFBLK) && (S_IFBLK != 0)
      ,
      {(unsigned int)S_IFBLK, cfs_file_type_block}
#endif
#if defined(S_IFIFO) && (S_IFIFO != 0)
      ,
      {(unsigned int)S_IFIFO, cfs_file_type_fifo}
#endif
#if defined(S_IFSOCK) && (S_IFSOCK != 0)
      ,
      {(unsigned int)S_IFSOCK, cfs_file_type_socket}
#endif
#endif
  };
  cfs_size_t i;
  unsigned int fmt;
#if defined(CFS_OS_WINDOWS)
  fmt = raw_mode & (unsigned int)_S_IFMT;
  out->permissions = (cfs_perms)(raw_mode & (unsigned int)cfs_perms_all);
#else
  fmt = raw_mode & (unsigned int)S_IFMT;
  out->permissions = (cfs_perms)(raw_mode & (unsigned int)cfs_perms_mask);
#endif
  out->type = cfs_file_type_unknown;
  for (i = 0; i < sizeof(k_mode_map) / sizeof(k_mode_map[0]); ++i) {
    if (k_mode_map[i].mask_val == fmt) {
      out->type = k_mode_map[i].ftype;
      break;
    }
  }
}

/*
 * \brief Converts raw OS `st_mode` bits into a normalized `cfs_file_status`.
 *
 * \param raw_mode Raw `st_mode` bitmask from `stat`/`lstat`/`_stat64`.
 * \param out Pointer to store the decoded `cfs_file_status`.
 * \return 0 on success, or `cfs_errc_invalid_argument` if `out` is NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status_from_mode(unsigned int raw_mode,
                                                     cfs_file_status *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_status_from_mode_unchecked(raw_mode, out);
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_hard_link_count filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the hard_link_count operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_hard_link_count(const cfs_path *p,
                                                    cfs_uintmax_t *out,
                                                    cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || p->length == 0 || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    HANDLE h;
    BY_HANDLE_FILE_INFORMATION info;
#if defined(CFS_UNICODE)
    h = CreateFileW(p->str, 0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h = CreateFileA(p->str, 0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h != INVALID_HANDLE_VALUE) {
      cfs_errc rc = cfs_errc_success;
      if (!GetFileInformationByHandle(h, &info)) {
        rc = cfs_record_last_error(ec);
        goto cleanup_win_hlc;
      }
      *out = (cfs_uintmax_t)info.nNumberOfLinks;
    cleanup_win_hlc:
      CloseHandle(h);
      return rc;
    }
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) == cfs_errc_success) {
      *out = (cfs_uintmax_t)1;
      return cfs_errc_success;
    }
  }
#else
  {
    struct stat st;
    if (stat(p->str, &st) == 0) {
      *out = (cfs_uintmax_t)st.st_nlink;
      return cfs_errc_success;
    }
  }
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Performs the cfs_permissions filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param prms Argument representing the target resource.
 * \param opts Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_permissions(const cfs_path *p,
                                                cfs_perms prms,
                                                cfs_perm_options opts,
                                                cfs_error_code *ec) {
  int action =
      (int)opts & ((int)cfs_perm_options_replace | (int)cfs_perm_options_add |
                   (int)cfs_perm_options_remove);
  int extra = (int)opts &
              ~((int)cfs_perm_options_replace | (int)cfs_perm_options_add |
                (int)cfs_perm_options_remove | (int)cfs_perm_options_nofollow);
  cfs_perms target_prms = prms & (cfs_perms)cfs_perms_mask;
  cfs_clear_error(ec);
  if (!p || !p->str || p->length == 0 || extra != 0 ||
      (action != (int)cfs_perm_options_replace &&
       action != (int)cfs_perm_options_add &&
       action != (int)cfs_perm_options_remove)) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  if (((int)opts & (int)cfs_perm_options_nofollow) != 0) {
    cfs_file_status sym_st;
    cfs_errc rc = cfs_symlink_status(p, &sym_st, ec);
    if (rc != cfs_errc_success)
      return rc;
    if (sym_st.type == cfs_file_type_symlink) {
      cfs_set_error(ec, 0, cfs_errc_operation_not_supported);
      return cfs_errc_operation_not_supported;
    }
  }
  if (action != (int)cfs_perm_options_replace) {
    cfs_file_status cur_st;
    cfs_errc rc = cfs_status(p, &cur_st, ec);
    if (rc != cfs_errc_success)
      return rc;
    if (action == (int)cfs_perm_options_add) {
      target_prms = cur_st.permissions | target_prms;
    } else {
      target_prms = cur_st.permissions & ~target_prms;
    }
  }
#if defined(CFS_OS_WINDOWS)
  {
    int win_mode = ((target_prms & (cfs_perms)0222) != 0)
                       ? (_S_IREAD | _S_IWRITE)
                       : _S_IREAD;
#if defined(CFS_UNICODE)
    if (_wchmod(p->str, win_mode) == 0) {
#else
    if (_chmod(p->str, win_mode) == 0) {
#endif
      return cfs_errc_success;
    }
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status st;
    int dos_mode =
        ((target_prms & (cfs_perms)0222) != 0) ? (S_IREAD | S_IWRITE) : S_IREAD;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) != cfs_errc_success) {
      return cfs_record_last_error(ec);
    }
    if (st.type == cfs_file_type_directory || _osmajor < 2) {
      return cfs_errc_success;
    }
    if (chmod(p->str, dos_mode) == 0) {
      return cfs_errc_success;
    }
  }
#else
  if (chmod(p->str, (mode_t)target_prms) == 0) {
    return cfs_errc_success;
  }
#endif
  return cfs_record_last_error(ec);
}

/*
 * \brief Performs the cfs_equivalent filesystem operation.
 *
 * \param p1 Specific input argument required for the operation.
 * \param p2 Specific input argument required for the operation.
 * \param out Pointer to store the result of the equivalent operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_equivalent(const cfs_path *p1,
                                               const cfs_path *p2,
                                               cfs_bool *out,
                                               cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p1 || !p2 || p1->length == 0 || p2->length == 0 || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    HANDLE h1;
    HANDLE h2 = INVALID_HANDLE_VALUE;
    BY_HANDLE_FILE_INFORMATION i1, i2;
    cfs_errc rc = cfs_errc_success;
#if defined(CFS_UNICODE)
    h1 = CreateFileW(p1->str, 0,
                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h1 = CreateFileA(p1->str, 0,
                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h1 == INVALID_HANDLE_VALUE)
      return cfs_record_last_error(ec);
#if defined(CFS_UNICODE)
    h2 = CreateFileW(p2->str, 0,
                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h2 = CreateFileA(p2->str, 0,
                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h2 == INVALID_HANDLE_VALUE) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_eq;
    }
    if (!GetFileInformationByHandle(h1, &i1) ||
        !GetFileInformationByHandle(h2, &i2)) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_eq;
    }
    *out = (i1.dwVolumeSerialNumber == i2.dwVolumeSerialNumber &&
            i1.nFileIndexHigh == i2.nFileIndexHigh &&
            i1.nFileIndexLow == i2.nFileIndexLow)
               ? cfs_true
               : cfs_false;
  cleanup_win_eq:
    if (h2 != INVALID_HANDLE_VALUE)
      CloseHandle(h2);
    CloseHandle(h1);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_file_status s1;
    cfs_file_status s2;
    cfs_uintmax_t sz1 = 0;
    cfs_uintmax_t sz2 = 0;
    cfs_file_time_type mt1 = 0;
    cfs_file_time_type mt2 = 0;
    cfs_path c1;
    cfs_path c2;
    cfs_size_t i;
    cfs_bool match = cfs_true;
    cfs_errc rc;
    if (cfs_dos_stat_info(p1->str, &s1, &sz1, &mt1) != cfs_errc_success)
      return cfs_record_last_error(ec);
    if (cfs_dos_stat_info(p2->str, &s2, &sz2, &mt2) != cfs_errc_success)
      return cfs_record_last_error(ec);
    if (s1.type != s2.type || sz1 != sz2 || mt1 != mt2) {
      *out = cfs_false;
      return cfs_errc_success;
    }
    cfs_path_init(&c1);
    cfs_path_init(&c2);
    rc = cfs_canonical(p1, &c1, ec);
    if (rc != cfs_errc_success)
      goto cleanup_dos_eq;
    rc = cfs_canonical(p2, &c2, ec);
    if (rc != cfs_errc_success)
      goto cleanup_dos_eq;
    if (c1.length != c2.length) {
      match = cfs_false;
    } else {
      for (i = 0; i < c1.length; ++i) {
        char a = c1.str[i];
        char b = c2.str[i];
        if (a >= 'a' && a <= 'z')
          a = (char)(a - 'a' + 'A');
        if (b >= 'a' && b <= 'z')
          b = (char)(b - 'a' + 'A');
        if (a == '/')
          a = '\\';
        if (b == '/')
          b = '\\';
        if (a != b) {
          match = cfs_false;
          break;
        }
      }
    }
    *out = match;
  cleanup_dos_eq:
    cfs_path_destroy(&c2);
    cfs_path_destroy(&c1);
    return rc;
  }
#else
  {
    struct stat s1, s2;
    if (stat(p1->str, &s1) != 0 || stat(p2->str, &s2) != 0) {
      return cfs_record_last_error(ec);
    }
    *out = (s1.st_dev == s2.st_dev && s1.st_ino == s2.st_ino) ? cfs_true
                                                              : cfs_false;
    return cfs_errc_success;
  }
#endif
}

/*
 * \brief Queries whether two paths refer to the same underlying filesystem
 * entity, treating inaccessible or dangling targets as non-equivalent.
 *
 * \param p1 First path to inspect.
 * \param p2 Second path to inspect.
 * \param out_same Non-NULL pointer set to `cfs_true` if equivalent, else
 * `cfs_false`.
 */
CFS_INTERNAL void cfs_query_equivalent(const cfs_path *p1, const cfs_path *p2,
                                       cfs_bool *out_same) {
  *out_same = cfs_false;
  if (cfs_equivalent(p1, p2, out_same, NULL) != cfs_errc_success) {
    *out_same = cfs_false;
  }
}

/*
 * \brief Performs the cfs_read_symlink filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the read_symlink operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_read_symlink(const cfs_path *p,
                                                 cfs_path *out,
                                                 cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !out || !p->str || p->length == 0) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    /* Reparse buffer constants & layout (avoids <winioctl.h> / <ntifs.h>) */
    unsigned char raw_buf[16384];
    DWORD bytes_ret = 0;
    HANDLE h = INVALID_HANDLE_VALUE;
    unsigned long tag;
    const wchar_t *wtarget = NULL;
    cfs_size_t wlen = 0;
    cfs_errc rc = cfs_errc_success;
#if !defined(CFS_UNICODE)
    wchar_t *wcopy = NULL;
    char *mb = NULL;
    cfs_size_t req_mb = 0;
#endif
#if defined(CFS_UNICODE)
    h = CreateFileW(
        p->str, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, 0x00200000UL | FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h = CreateFileA(
        p->str, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, 0x00200000UL | FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h == INVALID_HANDLE_VALUE)
      return cfs_record_last_error(ec);
    if (!DeviceIoControl(h, 0x000900A8UL, NULL, 0, raw_buf,
                         (DWORD)sizeof(raw_buf), &bytes_ret, NULL) ||
        bytes_ret < 16) {
      rc = cfs_record_last_error(ec);
      goto cleanup_win_sym;
    }
    CloseHandle(h);
    h = INVALID_HANDLE_VALUE;
    CFS_MEMCPY_SAFE(&tag, sizeof(tag), raw_buf, 4);
    if (tag == 0xA000000CUL && bytes_ret >= 20) {
      /* IO_REPARSE_TAG_SYMLINK */
      unsigned short sub_off = 0, sub_len = 0, prt_off = 0, prt_len = 0;
      CFS_MEMCPY_SAFE(&sub_off, sizeof(sub_off), raw_buf + 8, 2);
      CFS_MEMCPY_SAFE(&sub_len, sizeof(sub_len), raw_buf + 10, 2);
      CFS_MEMCPY_SAFE(&prt_off, sizeof(prt_off), raw_buf + 12, 2);
      CFS_MEMCPY_SAFE(&prt_len, sizeof(prt_len), raw_buf + 14, 2);
      if (prt_len > 0 && (DWORD)(20 + prt_off + prt_len) <= bytes_ret) {
        wtarget = (const wchar_t *)(const void *)(raw_buf + 20 + prt_off);
        wlen = (cfs_size_t)(prt_len / sizeof(wchar_t));
      } else if ((DWORD)(20 + sub_off + sub_len) <= bytes_ret) {
        wtarget = (const wchar_t *)(const void *)(raw_buf + 20 + sub_off);
        wlen = (cfs_size_t)(sub_len / sizeof(wchar_t));
      }
    } else if (tag == 0xA0000003UL && bytes_ret >= 16) {
      /* IO_REPARSE_TAG_MOUNT_POINT */
      unsigned short sub_off = 0, sub_len = 0, prt_off = 0, prt_len = 0;
      CFS_MEMCPY_SAFE(&sub_off, sizeof(sub_off), raw_buf + 8, 2);
      CFS_MEMCPY_SAFE(&sub_len, sizeof(sub_len), raw_buf + 10, 2);
      CFS_MEMCPY_SAFE(&prt_off, sizeof(prt_off), raw_buf + 12, 2);
      CFS_MEMCPY_SAFE(&prt_len, sizeof(prt_len), raw_buf + 14, 2);
      if (prt_len > 0 && (DWORD)(16 + prt_off + prt_len) <= bytes_ret) {
        wtarget = (const wchar_t *)(const void *)(raw_buf + 16 + prt_off);
        wlen = (cfs_size_t)(prt_len / sizeof(wchar_t));
      } else if ((DWORD)(16 + sub_off + sub_len) <= bytes_ret) {
        wtarget = (const wchar_t *)(const void *)(raw_buf + 16 + sub_off);
        wlen = (cfs_size_t)(sub_len / sizeof(wchar_t));
      }
    }
    if (!wtarget) {
      cfs_set_error(ec, ERROR_INVALID_PARAMETER, cfs_errc_invalid_argument);
      rc = cfs_errc_invalid_argument;
      goto cleanup_win_sym;
    }
    if (wlen >= 4 && wtarget[0] == L'\\' && wtarget[1] == L'?' &&
        wtarget[2] == L'\\' && wtarget[3] != L'\0') {
      wtarget += 4;
      wlen -= 4;
    }
#if defined(CFS_UNICODE)
    rc = cfs_path_assign_n(out, wtarget, wlen);
#else
    rc = cfs_malloc((wlen + 1) * sizeof(wchar_t), (void **)&wcopy);
    if (rc != cfs_errc_success)
      goto cleanup_win_sym;
    CFS_MEMCPY_SAFE(wcopy, (wlen + 1) * sizeof(wchar_t), wtarget,
                    wlen * sizeof(wchar_t));
    wcopy[wlen] = L'\0';
    rc = cfs_wide_to_mb(wcopy, NULL, 0, &req_mb);
    if (rc != cfs_errc_success || req_mb == 0) {
      cfs_set_error(ec, 0, cfs_errc_illegal_byte_sequence);
      rc = cfs_errc_illegal_byte_sequence;
      goto cleanup_win_sym;
    }
    rc = cfs_malloc(req_mb, (void **)&mb);
    if (rc != cfs_errc_success)
      goto cleanup_win_sym;
    rc = cfs_wide_to_mb(wcopy, mb, req_mb, NULL);
    if (rc != cfs_errc_success)
      goto cleanup_win_sym;
    rc = cfs_path_assign(out, mb);
#endif
  cleanup_win_sym:
    if (h != INVALID_HANDLE_VALUE)
      CloseHandle(h);
#if !defined(CFS_UNICODE)
    cfs_free(mb);
    cfs_free(wcopy);
#endif
    cfs_propagate_error(ec, rc);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  {
    /* Minimal stub for DOS C89, symlinks require reparse points parsing */
    cfs_set_error(ec, 0, cfs_errc_operation_not_supported);
    return cfs_errc_operation_not_supported;
  }
#else
  {
    char buf[CFS_MAX_PATH];
    ssize_t len;
    cfs_errc rc;
    len = readlink(p->str, buf, sizeof(buf) - 1);
    if (len != -1) {
      buf[len] = '\0';
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#endif
}

/*
 * \brief Performs the cfs_absolute filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the absolute operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_absolute(const cfs_path *p, cfs_path *out,
                                             cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !out || !p->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
#if defined(CFS_OS_WINDOWS)
  {
    cfs_char_t buf[CFS_MAX_PATH];
    DWORD len;
    cfs_errc rc;
#if defined(CFS_UNICODE)
    len = GetFullPathNameW(p->str, CFS_MAX_PATH, buf, NULL);
#else
    len = GetFullPathNameA(p->str, CFS_MAX_PATH, buf, NULL);
#endif
    if (len > 0 && len < CFS_MAX_PATH) {
      rc = cfs_path_assign(out, buf);
      cfs_cleanup_out_path(out, rc);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_path cp;
    cfs_size_t rn_len = 0;
    cfs_size_t rd_len = 0;
    cfs_errc rc;
    cfs_path_init(&cp);
    cfs_get_root_name_len(p, &rn_len);
    cfs_get_root_dir_len(p, rn_len, &rd_len);
    if (rn_len > 0 && rd_len > 0) {
      rc = cfs_path_assign(out, p->str);
      goto cleanup_dos_abs;
    }
    rc = cfs_current_path(&cp, ec);
    if (rc != cfs_errc_success)
      goto cleanup_dos_abs;
    if (rd_len > 0 && rn_len == 0) {
      cfs_size_t cp_rn = 0;
      cfs_get_root_name_len(&cp, &cp_rn);
      if (cp_rn > 0) {
        rc = cfs_path_assign_n(out, cp.str, cp_rn);
        if (rc != cfs_errc_success)
          goto cleanup_dos_abs;
        rc = cfs_path_concat(out, p->str);
        goto cleanup_dos_abs;
      }
    }
    rc = cfs_path_assign(out, cp.str);
    if (rc != cfs_errc_success)
      goto cleanup_dos_abs;
    if (p->length > rn_len) {
      rc = cfs_path_append(out, p->str + rn_len);
    }
  cleanup_dos_abs:
    cfs_path_destroy(&cp);
    if (rc == cfs_errc_success) {
      rc = cfs_path_make_preferred(out);
    }
    cfs_cleanup_out_path(out, rc);
    cfs_propagate_error(ec, rc);
    return rc;
  }
#else
  {
    cfs_path cp;
    cfs_size_t rn_len = 0;
    cfs_size_t rd_len = 0;
    cfs_errc rc;
    cfs_path_init(&cp);
    cfs_get_root_name_len(p, &rn_len);
    cfs_get_root_dir_len(p, rn_len, &rd_len);
    if (rd_len > 0) {
      rc = cfs_path_assign(out, p->str);
      goto cleanup_posix_abs;
    }
    rc = cfs_current_path(&cp, ec);
    if (rc != cfs_errc_success)
      goto cleanup_posix_abs;
    rc = cfs_path_assign(out, cp.str);
    if (rc != cfs_errc_success)
      goto cleanup_posix_abs;
    rc = cfs_path_append(out, p->str);
  cleanup_posix_abs:
    cfs_cleanup_out_path(out, rc);
    cfs_propagate_error(ec, rc);
    cfs_path_destroy(&cp);
    return rc;
  }
#endif
}

/*
 * \brief Performs the cfs_canonical filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the canonical operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_canonical(const cfs_path *p, cfs_path *out,
                                              cfs_error_code *ec) {
  cfs_clear_error(ec);
  if (!p || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  if (!p->str || p->length == 0) {
    cfs_set_error(ec, 2, cfs_errc_no_such_file_or_directory);
    return cfs_errc_no_such_file_or_directory;
  }
#if defined(CFS_OS_WINDOWS)
  {
    typedef DWORD(WINAPI * cfs_get_final_path_fn)(HANDLE, cfs_char_t *, DWORD,
                                                  DWORD);
    union {
      FARPROC proc;
      cfs_get_final_path_fn fn;
    } u;
    HMODULE k32;
    HANDLE h;
    cfs_char_t buf[CFS_MAX_PATH];
    DWORD len = 0;
    const cfs_char_t *clean;
    cfs_errc rc;
#if defined(CFS_UNICODE)
    h = CreateFileW(p->str, 0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#else
    h = CreateFileA(p->str, 0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
#endif
    if (h == INVALID_HANDLE_VALUE)
      return cfs_record_last_error(ec);
    k32 = GetModuleHandleA("kernel32.dll");
    u.proc = NULL;
    if (k32) {
#if defined(CFS_UNICODE)
      u.proc = GetProcAddress(k32, "GetFinalPathNameByHandleW");
#else
      u.proc = GetProcAddress(k32, "GetFinalPathNameByHandleA");
#endif
    }
    if (u.fn) {
      len = u.fn(h, buf, CFS_MAX_PATH, 0);
    }
    CloseHandle(h);
    if (len > 0 && len < CFS_MAX_PATH) {
      clean = buf;
      if (len >= 6 && buf[0] == CFS_CHAR('\\') && buf[1] == CFS_CHAR('\\') &&
          buf[2] == CFS_CHAR('?') && buf[3] == CFS_CHAR('\\') &&
          buf[5] == CFS_CHAR(':')) {
        if (!(p->length >= 4 && p->str[0] == CFS_CHAR('\\') &&
              p->str[1] == CFS_CHAR('\\') && p->str[2] == CFS_CHAR('?'))) {
          clean = buf + 4;
        }
      }
      rc = cfs_path_assign(out, clean);
      cfs_propagate_error(ec, rc);
      return rc;
    }
#if defined(CFS_UNICODE)
    len = GetFullPathNameW(p->str, CFS_MAX_PATH, buf, NULL);
#else
    len = GetFullPathNameA(p->str, CFS_MAX_PATH, buf, NULL);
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
    cfs_file_status st;
    cfs_path abs_p;
    cfs_path norm_p;
    cfs_errc rc;
    if (cfs_dos_stat_info(p->str, &st, NULL, NULL) != cfs_errc_success) {
      cfs_set_error(ec, ENOENT, cfs_errc_no_such_file_or_directory);
      return cfs_errc_no_such_file_or_directory;
    }
    cfs_path_init(&abs_p);
    cfs_path_init(&norm_p);
    rc = cfs_absolute(p, &abs_p, ec);
    if (rc != cfs_errc_success)
      goto cleanup_dos_canon;
    rc = cfs_path_lexically_normal(&abs_p, &norm_p);
    if (rc != cfs_errc_success)
      goto cleanup_dos_canon;
    rc = cfs_path_assign(out, norm_p.str);
  cleanup_dos_canon:
    cfs_propagate_error(ec, rc);
    cfs_path_destroy(&norm_p);
    cfs_path_destroy(&abs_p);
    return rc;
  }
#else
  {
    char buf[CFS_MAX_PATH];
    cfs_errc rc;
    if (realpath(p->str, buf) != NULL) {
      rc = cfs_path_assign(out, buf);
      cfs_propagate_error(ec, rc);
      return rc;
    }
    return cfs_record_last_error(ec);
  }
#endif
}

/*
 * \brief Performs the cfs_weakly_canonical filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the weakly_canonical operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_weakly_canonical(const cfs_path *p,
                                                     cfs_path *out,
                                                     cfs_error_code *ec) {
  cfs_file_status st_tmp;
  cfs_bool ex = cfs_false;
  cfs_path_iterator it;
  cfs_path_element elem;
  cfs_bool has_elem = cfs_false;
  cfs_path probe;
  cfs_path prev_probe;
  cfs_path resolved;
  cfs_bool still_exists = cfs_true;
  cfs_bool any_existed = cfs_false;
  cfs_errc rc;

  cfs_clear_error(ec);
  if (!p || !out) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  cfs_path_init(out);
  if (!p->str || p->length == 0)
    return cfs_errc_success;

  cfs_query_status(p, &st_tmp, NULL, NULL, &ex);
  if (ex)
    return cfs_canonical(p, out, ec);

  cfs_path_init(&probe);
  cfs_path_init(&prev_probe);
  cfs_path_init(&resolved);
  cfs_path_itr_init_unchecked(p, &it);

  for (;;) {
    cfs_path_itr_next_unchecked(&it, &elem, &has_elem);
    if (!has_elem)
      break;
    if (elem.length == 0)
      continue;
    if (still_exists) {
      rc = cfs_path_append_n(&probe, elem.str, elem.length);
      if (rc != cfs_errc_success)
        goto cleanup;
      ex = cfs_false;
      cfs_query_status(&probe, &st_tmp, NULL, NULL, &ex);
      if (ex) {
        any_existed = cfs_true;
        rc = cfs_path_assign(&prev_probe, probe.str);
        if (rc != cfs_errc_success)
          goto cleanup;
      } else {
        still_exists = cfs_false;
        if (any_existed) {
          rc = cfs_canonical(&prev_probe, &resolved, ec);
        } else {
          rc = cfs_current_path(&resolved, ec);
        }
        if (rc != cfs_errc_success)
          goto cleanup;
        rc = cfs_path_append_n(&resolved, elem.str, elem.length);
        if (rc != cfs_errc_success)
          goto cleanup;
      }
    } else {
      rc = cfs_path_append_n(&resolved, elem.str, elem.length);
      if (rc != cfs_errc_success)
        goto cleanup;
    }
  }

  rc = cfs_path_lexically_normal(&resolved, out);

cleanup:
  cfs_cleanup_out_path(out, rc);
  cfs_propagate_error(ec, rc);
  cfs_path_destroy(&resolved);
  cfs_path_destroy(&prev_probe);
  cfs_path_destroy(&probe);
  return rc;
}

/*
 * \brief Performs the cfs_proximate filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the proximate operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_proximate(const cfs_path *p,
                                              const cfs_path *base,
                                              cfs_path *out,
                                              cfs_error_code *ec) {
  cfs_path wc_p;
  cfs_path wc_b;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!p || !base || !out || !p->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  cfs_path_init(out);
  cfs_path_init(&wc_p);
  cfs_path_init(&wc_b);
  rc = cfs_weakly_canonical(p, &wc_p, ec);
  if (rc != cfs_errc_success)
    goto cleanup;
  rc = cfs_weakly_canonical(base, &wc_b, ec);
  if (rc != cfs_errc_success)
    goto cleanup;
  rc = cfs_path_lexically_proximate(&wc_p, &wc_b, out);
cleanup:
  cfs_cleanup_out_path(out, rc);
  cfs_propagate_error(ec, rc);
  cfs_path_destroy(&wc_b);
  cfs_path_destroy(&wc_p);
  return rc;
}

/*
 * \brief Performs the cfs_relative filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the relative operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_relative(const cfs_path *p,
                                             const cfs_path *base,
                                             cfs_path *out,
                                             cfs_error_code *ec) {
  cfs_path wc_p;
  cfs_path wc_b;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!p || !base || !out || !p->str) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  cfs_path_init(out);
  cfs_path_init(&wc_p);
  cfs_path_init(&wc_b);
  rc = cfs_weakly_canonical(p, &wc_p, ec);
  if (rc != cfs_errc_success)
    goto cleanup;
  rc = cfs_weakly_canonical(base, &wc_b, ec);
  if (rc != cfs_errc_success)
    goto cleanup;
  rc = cfs_path_lexically_relative(&wc_p, &wc_b, out);
cleanup:
  cfs_cleanup_out_path(out, rc);
  cfs_propagate_error(ec, rc);
  cfs_path_destroy(&wc_b);
  cfs_path_destroy(&wc_p);
  return rc;
}
