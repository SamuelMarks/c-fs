/**
 * \file cfs_path.c
 * \brief Path lifecycle, capacity growth, root analysis, component iteration,
 * decomposition, and modifiers.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

/* Phase 8 & 9: Path Struct Basics */
/*
 * \brief Initializes an empty `cfs_path` structure.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_init(cfs_path *p) {
  if (!p)
    return;
  p->str = NULL;
  p->length = 0;
  p->capacity = 0;
}

/*
 * \brief Initializes a `cfs_path` structure using a provided string source.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The null-terminated string to initialize the path with.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_init_str(cfs_path *p,
                                                  const cfs_char_t *source) {
  cfs_path_init(p);
  if (source) {
    return cfs_path_assign(p, source);
  }
  return cfs_errc_success;
}

/*
 * \brief Destroys a `cfs_path` structure, releasing its allocated memory.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_destroy(cfs_path *p) {
  if (!p)
    return;
  if (p->str)
    cfs_free(p->str);
  p->str = NULL;
  p->length = 0;
  p->capacity = 0;
}

/*
 * \brief Creates a deep copy of a `cfs_path` structure.
 *
 * \param dest Pointer to the destination buffer or path.
 * \param src Pointer to the source buffer or path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_clone(cfs_path *dest,
                                               const cfs_path *src) {
  if (!dest || !src)
    return cfs_errc_invalid_argument;
  cfs_path_init(dest);
  if (src->str) {
    return cfs_path_assign(dest, src->str);
  }
  return cfs_errc_success;
}

/*
 * \brief Retrieves the underlying null-terminated C string from a path.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_c_str operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_c_str(const cfs_path *p,
                                               const cfs_char_t **out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (p && p->str) ? p->str : CFS_STR("");
  return cfs_errc_success;
}

/*
 * \brief Mutates the path in-place, converting all directory separators to the
 * native OS preferred separator.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_make_preferred(cfs_path *p) {
  cfs_size_t i;
  if (!p || !p->str)
    return cfs_errc_invalid_argument;
  for (i = 0; i < p->length; i++) {
    if (p->str[i] == CFS_CHAR('/') || p->str[i] == CFS_CHAR('\\'))
      p->str[i] = PATH_SEP_CHAR;
  }
  return cfs_errc_success;
}

/*
 * \brief Returns a dynamically allocated string using generic (forward slash)
 * directory separators.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_generic_string operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_generic_string(const cfs_path *p,
                                                        cfs_char_t **out) {
  cfs_char_t *res;
  cfs_size_t i;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = NULL;
  if (!p || !p->str)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc((p->length + 1) * sizeof(cfs_char_t), (void **)&res);
  if (rc != cfs_errc_success)
    return rc;
  CFS_STRCPY_SAFE(res, p->length + 1, p->str);
  for (i = 0; i < p->length; i++) {
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
    if (res[i] == CFS_CHAR('\\'))
      res[i] = CFS_CHAR('/');
#endif
  }
  *out = res;
  return cfs_errc_success;
}

/*
 * \brief Clears the contents of the path, rendering it empty without freeing
 * its capacity.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_clear(cfs_path *p) {
  if (!p)
    return;
  if (p->str)
    p->str[0] = 0;
  p->length = 0;
}

/*
 * \brief Swaps the contents and capacities of two `cfs_path` structures.
 *
 * \param lhs The left-hand side path to swap.
 * \param rhs The right-hand side path to swap.
 */
CFS_API void cfs_path_swap(cfs_path *lhs, cfs_path *rhs) {
  cfs_path temp;
  if (!lhs || !rhs)
    return;
  temp = *lhs;
  *lhs = *rhs;
  *rhs = temp;
}

/*
 * \brief Concatenates a string directly to the end of the path without
 * inserting separators.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The string to concatenate.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_concat(cfs_path *p,
                                                const cfs_char_t *source) {
  cfs_size_t src_len;
  cfs_size_t new_len;
  cfs_errc rc;
  if (!p || !source)
    return cfs_errc_invalid_argument;
  src_len = CFS_RAW_STRLEN(source);
  if (src_len == 0)
    return cfs_errc_success;
  new_len = p->length + src_len;
  rc = cfs_path_reserve(p, new_len + 1);
  if (rc != cfs_errc_success)
    return rc;
  CFS_STRCPY_SAFE(p->str + p->length, p->capacity - p->length, source);
  p->length = new_len;
  return cfs_errc_success;
}

/*
 * \brief Appends a source string to the path, resolving directory separators
 * intelligently.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The string to append to the path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_append(cfs_path *p,
                                                const cfs_char_t *source) {
  cfs_size_t src_len;
  cfs_bool p_has_sep = cfs_false;
  cfs_bool src_has_sep = cfs_false;
  cfs_size_t new_len;
  cfs_errc rc;

  if (!p || !source)
    return cfs_errc_invalid_argument;

  if (p->length == 0) {
    return cfs_path_assign(p, source);
  }

  if (source[0] == 0)
    return cfs_errc_success;

#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  if (source[0] == CFS_CHAR('\\') || source[0] == CFS_CHAR('/') ||
      source[1] == CFS_CHAR(':')) {
    return cfs_path_assign(p, source);
  }
#else
  if (source[0] == CFS_CHAR('/')) {
    return cfs_path_assign(p, source);
  }
#endif

  src_len = CFS_RAW_STRLEN(source);
  cfs_is_separator(p->str[p->length - 1], &p_has_sep);
  cfs_is_separator(source[0], &src_has_sep);

  new_len = p->length + src_len;
  if (!p_has_sep && !src_has_sep)
    new_len++;
  else if (p_has_sep && src_has_sep)
    new_len--;

  rc = cfs_path_reserve(p, new_len + 1);
  if (rc != cfs_errc_success)
    return rc;

  if (!p_has_sep && !src_has_sep) {
    p->str[p->length] = PATH_SEP_CHAR;
    p->str[p->length + 1] = 0;
    p->length++;
  } else if (p_has_sep && src_has_sep) {
    source++;
  }

  CFS_STRCPY_SAFE(p->str + p->length, p->capacity - p->length, source);
  p->length = new_len;
  return cfs_errc_success;
}

/* --- Internal Path Parsing Helpers --- */

/**
 * \brief Computes the length of the root-name prefix of a raw character slice.
 *
 * \param s Character buffer pointer.
 * \param len Number of characters in `s`.
 * \param out_len Pointer to store the root-name length in characters.
 */
static void cfs_raw_root_name_len(const cfs_char_t *s, cfs_size_t len,
                                  cfs_size_t *out_len) {
  *out_len = 0;
  if (!s || len == 0)
    return;
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  {
    cfs_size_t i;

    /* 1. Drive letter: "C:" */
    if (len >= 2 && s[1] == CFS_CHAR(':')) {
      if ((s[0] >= CFS_CHAR('a') && s[0] <= CFS_CHAR('z')) ||
          (s[0] >= CFS_CHAR('A') && s[0] <= CFS_CHAR('Z'))) {
        *out_len = 2;
        return;
      }
    }

    /* 2. Device or Extended-Length or UNC */
    if (len >= 4 && (s[0] == CFS_CHAR('\\') || s[0] == CFS_CHAR('/')) &&
        (s[1] == CFS_CHAR('\\') || s[1] == CFS_CHAR('/')) &&
        (s[2] == CFS_CHAR('?') || s[2] == CFS_CHAR('.')) &&
        (s[3] == CFS_CHAR('\\') || s[3] == CFS_CHAR('/'))) {

      if (s[2] == CFS_CHAR('?') && len >= 8 &&
          (s[4] == CFS_CHAR('U') || s[4] == CFS_CHAR('u')) &&
          (s[5] == CFS_CHAR('N') || s[5] == CFS_CHAR('n')) &&
          (s[6] == CFS_CHAR('C') || s[6] == CFS_CHAR('c')) &&
          (s[7] == CFS_CHAR('\\') || s[7] == CFS_CHAR('/'))) {
        cfs_size_t sep_count = 0;
        for (i = 8; i < len; i++) {
          if (s[i] == CFS_CHAR('\\') || s[i] == CFS_CHAR('/')) {
            sep_count++;
            if (sep_count == 2) {
              *out_len = i;
              return;
            }
          }
        }
        *out_len = len;
        return;
      }

      if (len >= 6 && s[5] == CFS_CHAR(':') &&
          ((s[4] >= CFS_CHAR('a') && s[4] <= CFS_CHAR('z')) ||
           (s[4] >= CFS_CHAR('A') && s[4] <= CFS_CHAR('Z')))) {
        *out_len = 6;
        return;
      }

      for (i = 4; i < len; i++) {
        if (s[i] == CFS_CHAR('\\') || s[i] == CFS_CHAR('/')) {
          *out_len = i;
          return;
        }
      }
      *out_len = len;
      return;
    }

    /* 3. Normal UNC: \\server\share */
    if (len > 2 && (s[0] == CFS_CHAR('\\') || s[0] == CFS_CHAR('/')) &&
        (s[1] == CFS_CHAR('\\') || s[1] == CFS_CHAR('/')) &&
        s[2] != CFS_CHAR('\\') && s[2] != CFS_CHAR('/')) {
      cfs_size_t sep_count = 0;
      for (i = 2; i < len; i++) {
        if (s[i] == CFS_CHAR('\\') || s[i] == CFS_CHAR('/')) {
          sep_count++;
          if (sep_count == 2) {
            *out_len = i;
            return;
          }
        }
      }
      *out_len = len;
      return;
    }
  }
#endif
}

/*
 * \brief Computes the length of the root-name prefix of a path.
 *
 * \param p Pointer to the path structure to inspect.
 * \param out_len Pointer to store the root-name length in characters.
 */
CFS_INTERNAL void cfs_get_root_name_len(const cfs_path *p,
                                        cfs_size_t *out_len) {
  cfs_raw_root_name_len(p->str, p->length, out_len);
}

/*
 * \brief Computes the length of the root-directory separator following a
 * root-name.
 *
 * \param p Pointer to the path structure to inspect.
 * \param root_name_len Length of the preceding root-name prefix.
 * \param out_len Pointer to store 1 if a root directory separator is present,
 * or 0 otherwise.
 */
CFS_INTERNAL void cfs_get_root_dir_len(const cfs_path *p,
                                       cfs_size_t root_name_len,
                                       cfs_size_t *out_len) {
  *out_len = 0;
  if (!p->str || p->length <= root_name_len)
    return;
  if (p->str[root_name_len] == CFS_CHAR('\\') ||
      p->str[root_name_len] == CFS_CHAR('/')) {
    *out_len = 1;
  }
}

/*
 * \brief Checks whether a character is a forward or backward path separator.
 *
 * \param c Character to test.
 * \param out Pointer to store the boolean result.
 */
CFS_INTERNAL void cfs_is_separator(cfs_char_t c, cfs_bool *out) {
  *out = (c == CFS_CHAR('/') || c == CFS_CHAR('\\')) ? cfs_true : cfs_false;
}

/*
 * \brief Initializes a `cfs_path_iterator` assuming `out_it` is non-NULL.
 *
 * \param p Pointer to the `cfs_path` to iterate over.
 * \param out_it Non-NULL pointer to the `cfs_path_iterator` to initialize.
 */
CFS_INTERNAL void cfs_path_itr_init_unchecked(const cfs_path *p,
                                              cfs_path_iterator *out_it) {
  if (!p || !p->str || p->length == 0) {
    out_it->path_str = NULL;
    out_it->path_len = 0;
    out_it->current_pos = 1;
    return;
  }
  out_it->path_str = p->str;
  out_it->path_len = p->length;
  out_it->current_pos = 0;
}

/*
 * \brief Initializes a component iterator over a `cfs_path`.
 *
 * \param p Pointer to the `cfs_path` to iterate over.
 * \param out_it Pointer to the `cfs_path_iterator` to initialize.
 * \return 0 on success, or `cfs_errc_invalid_argument` if `out_it` is NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_itr_init(const cfs_path *p,
                                                  cfs_path_iterator *out_it) {
  if (!out_it)
    return cfs_errc_invalid_argument;
  cfs_path_itr_init_unchecked(p, out_it);
  return cfs_errc_success;
}

/*
 * \brief Advances a non-NULL `cfs_path_iterator` to the next path element.
 *
 * \param it Non-NULL pointer to an initialized `cfs_path_iterator`.
 * \param out_elem Non-NULL pointer to receive the slice of the next element.
 * \param out_has_elem Non-NULL pointer set to `cfs_true` if an element was
 * produced, or `cfs_false` at end of path.
 */
CFS_INTERNAL void cfs_path_itr_next_unchecked(cfs_path_iterator *it,
                                              cfs_path_element *out_elem,
                                              cfs_bool *out_has_elem) {
  cfs_size_t rn_len = 0;
  cfs_size_t end_pos;
  cfs_size_t next_pos;
  cfs_bool is_sep = cfs_false;
  if (!it->path_str || it->current_pos > it->path_len) {
    out_elem->str = NULL;
    out_elem->length = 0;
    *out_has_elem = cfs_false;
    return;
  }
  cfs_raw_root_name_len(it->path_str, it->path_len, &rn_len);
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  if (it->current_pos == 0 && rn_len > 0) {
    out_elem->str = it->path_str;
    out_elem->length = rn_len;
    it->current_pos = (rn_len == it->path_len) ? (it->path_len + 1) : rn_len;
    *out_has_elem = cfs_true;
    return;
  }
#endif
  if (it->current_pos == rn_len) {
    cfs_is_separator(it->path_str[it->current_pos], &is_sep);
    if (is_sep) {
      out_elem->str = it->path_str + it->current_pos;
      out_elem->length = 1;
      end_pos = it->current_pos;
      while (end_pos < it->path_len) {
        cfs_is_separator(it->path_str[end_pos], &is_sep);
        if (!is_sep)
          break;
        end_pos++;
      }
      it->current_pos =
          (end_pos == it->path_len) ? (it->path_len + 1) : end_pos;
      *out_has_elem = cfs_true;
      return;
    }
  }
  if (it->current_pos == it->path_len) {
    out_elem->str = it->path_str + it->path_len;
    out_elem->length = 0;
    it->current_pos = it->path_len + 1;
    *out_has_elem = cfs_true;
    return;
  }
  end_pos = it->current_pos;
  while (end_pos < it->path_len) {
    cfs_is_separator(it->path_str[end_pos], &is_sep);
    if (is_sep)
      break;
    end_pos++;
  }
  out_elem->str = it->path_str + it->current_pos;
  out_elem->length = end_pos - it->current_pos;
  if (end_pos == it->path_len) {
    it->current_pos = it->path_len + 1;
  } else {
    next_pos = end_pos;
    while (next_pos < it->path_len) {
      cfs_is_separator(it->path_str[next_pos], &is_sep);
      if (!is_sep)
        break;
      next_pos++;
    }
    it->current_pos = next_pos;
  }
  *out_has_elem = cfs_true;
}

/*
 * \brief Advances a `cfs_path_iterator` and retrieves the next path element.
 *
 * \param it Pointer to an initialized `cfs_path_iterator`.
 * \param out_elem Pointer to receive the slice of the next element.
 * \param out_has_elem Set to `cfs_true` if an element was produced, or
 * `cfs_false` at end of path.
 * \return 0 on success, or `cfs_errc_invalid_argument` if any pointer is NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_itr_next(cfs_path_iterator *it,
                                                  cfs_path_element *out_elem,
                                                  cfs_bool *out_has_elem) {
  if (!it || !out_elem || !out_has_elem)
    return cfs_errc_invalid_argument;
  cfs_path_itr_next_unchecked(it, out_elem, out_has_elem);
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_reserve filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param new_cap Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_path_reserve(cfs_path *p,
                                                      cfs_size_t new_cap) {
  cfs_char_t *new_str;
  cfs_errc rc;
  if (new_cap <= p->capacity)
    return cfs_errc_success;

  if (p->str) {
    rc = cfs_realloc(p->str, new_cap * sizeof(cfs_char_t), (void **)&new_str);
    if (rc != cfs_errc_success)
      return rc;
  } else {
    rc = cfs_malloc(new_cap * sizeof(cfs_char_t), (void **)&new_str);
    if (rc != cfs_errc_success)
      return rc;
  }

  p->str = new_str;
  p->capacity = new_cap;
  return cfs_errc_success;
}

/*
 * \brief Assigns a non-empty bounded slice into a freshly initialized
 * `cfs_path` via `cfs_calloc`.
 *
 * \param out Freshly initialized output path.
 * \param src Source character slice.
 * \param n Positive number of characters to copy.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on allocation failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc
cfs_path_assign_slice(cfs_path *out, const cfs_char_t *src, cfs_size_t n) {
  cfs_char_t *buf = NULL;
  cfs_errc rc;
  rc = cfs_calloc(n + 1, sizeof(cfs_char_t), (void **)&buf);
  if (rc != cfs_errc_success)
    return rc;
  CFS_STRNCPY_SAFE(buf, n + 1, src, n);
  buf[n] = CFS_CHAR('\0');
  out->str = buf;
  out->length = n;
  out->capacity = n + 1;
  return cfs_errc_success;
}

#if (defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)) || defined(CFS_OS_DOS)
/*
 * \brief Assigns a bounded character slice to an existing initialized
 * `cfs_path`, reusing or growing its allocated buffer without leaking.
 *
 * \param p Initialized destination path.
 * \param src Source character slice.
 * \param n Number of characters to copy.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on allocation failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_path_assign_n(cfs_path *p,
                                                       const cfs_char_t *src,
                                                       cfs_size_t n) {
  cfs_errc rc = cfs_path_reserve(p, n + 1);
  if (rc != cfs_errc_success)
    return rc;
  if (n > 0)
    CFS_STRNCPY_SAFE(p->str, p->capacity, src, n);
  p->str[n] = CFS_CHAR('\0');
  p->length = n;
  return cfs_errc_success;
}
#endif

/*
 * \brief Assigns a new string source to an existing `cfs_path` structure,
 * clearing the previous contents.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The new string to assign to the path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_assign(cfs_path *p,
                                                const cfs_char_t *source) {
  cfs_size_t len;
  cfs_errc rc;
  if (!p) {
    LOG_DEBUG("cfs_path_assign: p is NULL");
    return cfs_errc_invalid_argument;
  }
  if (!source) {
    cfs_path_clear(p);
    return cfs_errc_success;
  }
  len = CFS_RAW_STRLEN(source);
  rc = cfs_path_reserve(p, len + 1);
  if (rc != cfs_errc_success) {
    LOG_DEBUG("cfs_path_assign: cfs_path_reserve failed with %d", rc);
    return rc;
  }
  CFS_STRCPY_SAFE(p->str, p->capacity, source);
  p->length = len;
  return cfs_errc_success;
}

/*
 * \brief Appends a bounded character slice as a path component onto `p`.
 *
 * \param p Destination path to modify.
 * \param src Source character slice.
 * \param len Number of characters in `src`.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on allocation failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_path_append_n(cfs_path *p,
                                                       const cfs_char_t *src,
                                                       cfs_size_t len) {
  cfs_bool need_sep = cfs_false;
  cfs_errc rc;
  if (p->length > 0) {
    cfs_bool last_sep = cfs_false;
    cfs_is_separator(p->str[p->length - 1], &last_sep);
    if (!last_sep)
      need_sep = cfs_true;
  }
  rc = cfs_path_reserve(p, p->length + (need_sep ? 1 : 0) + len + 1);
  if (rc != cfs_errc_success)
    return rc;
  if (need_sep)
    p->str[p->length++] = PATH_SEP_CHAR;
  CFS_STRNCPY_SAFE(p->str + p->length, p->capacity - p->length, src, len);
  p->length += len;
  p->str[p->length] = CFS_CHAR('\0');
  return cfs_errc_success;
}

/**
 * \brief Computes the character index where the terminal filename component of
 * a non-NULL `cfs_path` begins, or `p->length` if none exists.
 *
 * \param p Non-NULL pointer to the path structure to inspect.
 * \param out_idx Pointer to store the starting character offset of the terminal
 * filename component.
 */
static void cfs_path_filename_idx(const cfs_path *p, cfs_size_t *out_idx) {
  cfs_size_t root_name_len = 0, root_dir_len = 0, root_len;
  cfs_size_t i, start_idx;
  cfs_bool is_sep = cfs_false;
  if (!p->str || p->length == 0) {
    *out_idx = 0;
    return;
  }
  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  root_len = root_name_len + root_dir_len;
  if (p->length == root_len) {
    *out_idx = p->length;
    return;
  }
  cfs_is_separator(p->str[p->length - 1], &is_sep);
  if (is_sep) {
    *out_idx = p->length;
    return;
  }
  start_idx = root_len;
  for (i = p->length; i > root_len; i--) {
    cfs_is_separator(p->str[i - 1], &is_sep);
    if (is_sep) {
      start_idx = i;
      break;
    }
  }
  *out_idx = start_idx;
}

/*
 * \brief Performs the cfs_path_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_filename operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_filename(const cfs_path *p,
                                                  cfs_path *out) {
  cfs_size_t start_idx = 0;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_success;
  cfs_path_filename_idx(p, &start_idx);
  if (start_idx == p->length)
    return cfs_errc_success;
  return cfs_path_assign_slice(out, p->str + start_idx, p->length - start_idx);
}

/*
 * \brief Performs the cfs_path_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_extension operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_extension(const cfs_path *p,
                                                   cfs_path *out) {
  cfs_path fn;
  cfs_size_t i;
  cfs_size_t dot_idx = (cfs_size_t)-1;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_invalid_argument;
  cfs_path_init(&fn);
  rc = cfs_path_filename(p, &fn);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (fn.length <= 1 || (fn.length == 2 && fn.str[0] == CFS_CHAR('.') &&
                         fn.str[1] == CFS_CHAR('.'))) {
    goto cleanup;
  }
  for (i = fn.length; i > 0; i--) {
    if (fn.str[i - 1] == CFS_CHAR('.')) {
      dot_idx = i - 1;
      break;
    }
  }
  if (dot_idx != (cfs_size_t)-1 && dot_idx > 0) {
    rc = cfs_path_assign_slice(out, fn.str + dot_idx, fn.length - dot_idx);
  }
cleanup:
  cfs_path_destroy(&fn);
  return rc;
}

/*
 * \brief Performs the cfs_path_stem filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_stem operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_stem(const cfs_path *p,
                                              cfs_path *out) {
  cfs_path fn;
  cfs_size_t i;
  cfs_size_t dot_idx = (cfs_size_t)-1;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_invalid_argument;
  cfs_path_init(&fn);
  rc = cfs_path_filename(p, &fn);
  if (rc != cfs_errc_success || fn.length == 0)
    goto cleanup;
  if ((fn.length == 1 && fn.str[0] == CFS_CHAR('.')) ||
      (fn.length == 2 && fn.str[0] == CFS_CHAR('.') &&
       fn.str[1] == CFS_CHAR('.'))) {
    rc = cfs_path_assign_slice(out, fn.str, fn.length);
    goto cleanup;
  }
  for (i = fn.length; i > 0; i--) {
    if (fn.str[i - 1] == CFS_CHAR('.')) {
      dot_idx = i - 1;
      break;
    }
  }
  if (dot_idx != (cfs_size_t)-1 && dot_idx > 0) {
    rc = cfs_path_assign_slice(out, fn.str, dot_idx);
  } else {
    rc = cfs_path_assign_slice(out, fn.str, fn.length);
  }
cleanup:
  cfs_path_destroy(&fn);
  return rc;
}

/*
 * \brief Performs the cfs_path_root_name filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_name operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_name(const cfs_path *p,
                                                   cfs_path *out) {
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  cfs_size_t len;
#endif
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  cfs_get_root_name_len(p, &len);
  if (len == 0)
    return cfs_errc_success;
  return cfs_path_assign_slice(out, p->str, len);
#else
  return cfs_errc_success;
#endif
}

/*
 * \brief Performs the cfs_path_root_directory filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_directory operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_directory(const cfs_path *p,
                                                        cfs_path *out) {
  cfs_size_t name_len;
  cfs_size_t dir_len;
  cfs_char_t buf[2];
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_invalid_argument;
  cfs_get_root_name_len(p, &name_len);
  cfs_get_root_dir_len(p, name_len, &dir_len);
  if (dir_len > 0) {
    buf[0] = p->str[name_len];
    buf[1] = CFS_CHAR('\0');
    return cfs_path_assign(out, buf);
  }
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_root_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_path(const cfs_path *p,
                                                   cfs_path *out) {
  cfs_size_t name_len;
  cfs_size_t dir_len;
  cfs_size_t total_len;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p)
    return cfs_errc_invalid_argument;
  cfs_get_root_name_len(p, &name_len);
  cfs_get_root_dir_len(p, name_len, &dir_len);
  total_len = name_len + dir_len;
  if (total_len == 0)
    return cfs_errc_success;
  return cfs_path_assign_slice(out, p->str, total_len);
}

/*
 * \brief Performs the cfs_path_relative_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_relative_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_relative_path(const cfs_path *p,
                                                       cfs_path *out) {
  cfs_size_t root_name_len, root_dir_len, root_len;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  root_len = root_name_len + root_dir_len;
  if (p->length <= root_len)
    return cfs_errc_success;
  return cfs_path_assign_slice(out, p->str + root_len, p->length - root_len);
}

/*
 * \brief Performs the cfs_path_parent_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_parent_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_parent_path(const cfs_path *p,
                                                     cfs_path *out) {
  cfs_size_t root_name_len, root_dir_len, root_len;
  cfs_size_t out_len;
  cfs_bool is_sep = cfs_false;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  rc = cfs_path_clone(out, p);
  if (rc != cfs_errc_success)
    return rc;
  cfs_path_remove_filename(out);
  cfs_get_root_name_len(out, &root_name_len);
  cfs_get_root_dir_len(out, root_name_len, &root_dir_len);
  root_len = root_name_len + root_dir_len;
  out_len = out->length;
  while (out_len > root_len) {
    cfs_is_separator(out->str[out_len - 1], &is_sep);
    if (!is_sep)
      break;
    out_len--;
  }
  if (out_len < out->length) {
    out->length = out_len;
    out->str[out_len] = CFS_CHAR('\0');
  }
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_replace_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param replacement Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_path_replace_filename(cfs_path *p, const cfs_char_t *replacement) {
  cfs_size_t orig_len;
  cfs_size_t cut_idx;
  cfs_char_t saved_ch = CFS_CHAR('\0');
  cfs_errc rc = cfs_errc_success;
  if (!p)
    return cfs_errc_invalid_argument;
  orig_len = p->length;
  cfs_path_filename_idx(p, &cut_idx);
  if (p->str) {
    saved_ch = p->str[cut_idx];
    p->length = cut_idx;
    p->str[cut_idx] = CFS_CHAR('\0');
  }
  if (replacement) {
    rc = cfs_path_append(p, replacement);
    if (rc != cfs_errc_success)
      goto cleanup;
  }
  return cfs_errc_success;
cleanup:
  if (p->str) {
    p->str[cut_idx] = saved_ch;
    p->length = orig_len;
  }
  return rc;
}

/*
 * \brief Performs the cfs_path_replace_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param replacement Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_path_replace_extension(cfs_path *p, const cfs_char_t *replacement) {
  cfs_path ext;
  cfs_size_t base_len;
  cfs_size_t repl_len = 0;
  cfs_size_t need_dot = 0;
  cfs_errc rc;
  if (!p)
    return cfs_errc_invalid_argument;
  cfs_path_init(&ext);
  rc = cfs_path_extension(p, &ext);
  if (rc != cfs_errc_success)
    goto cleanup;
  base_len = p->length - ext.length;
  if (replacement && replacement[0] != CFS_CHAR('\0')) {
    repl_len = CFS_RAW_STRLEN(replacement);
    if (replacement[0] != CFS_CHAR('.'))
      need_dot = 1;
    rc = cfs_path_reserve(p, base_len + need_dot + repl_len + 1);
    if (rc != cfs_errc_success)
      goto cleanup;
  }
  p->length = base_len;
  if (p->str) {
    if (need_dot) {
      p->str[p->length++] = CFS_CHAR('.');
    }
    if (repl_len > 0) {
      CFS_STRCPY_SAFE(p->str + p->length, p->capacity - p->length, replacement);
      p->length += repl_len;
    }
    p->str[p->length] = CFS_CHAR('\0');
  }
cleanup:
  cfs_path_destroy(&ext);
  return rc;
}

/*
 * \brief Performs the cfs_path_remove_filename filesystem operation.
 *
 * \param p Argument representing the target resource.
 */
CFS_API void cfs_path_remove_filename(cfs_path *p) {
  cfs_size_t start_idx;
  if (!p)
    return;
  cfs_path_filename_idx(p, &start_idx);
  if (p->str) {
    p->length = start_idx;
    p->str[start_idx] = CFS_CHAR('\0');
  }
}
