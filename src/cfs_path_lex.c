/**
 * \file cfs_path_lex.c
 * \brief Path state observers, component-wise comparison, and lexical path
 * transformations.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

/*
 * \brief Checks if the path is entirely empty.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_empty operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_empty(const cfs_path *p,
                                                  cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = (!p || p->length == 0);
  return cfs_errc_success;
}

/**
 * \brief Compares two path component slices lexicographically, normalizing
 * single-character separators.
 *
 * \param a First path element.
 * \param b Second path element.
 * \param out_cmp Pointer to receive negative if `a < b`, zero if `a == b`, or
 * positive if `a > b`.
 */
static void cfs_elem_cmp(cfs_path_element a, cfs_path_element b, int *out_cmp) {
  cfs_size_t min_len;
  cfs_size_t i;
  if (a.length == 1 && b.length == 1) {
    cfs_bool sa = cfs_false;
    cfs_bool sb = cfs_false;
    cfs_is_separator(a.str[0], &sa);
    cfs_is_separator(b.str[0], &sb);
    if (sa && sb) {
      *out_cmp = 0;
      return;
    }
  }
  min_len = (a.length < b.length) ? a.length : b.length;
  for (i = 0; i < min_len; ++i) {
    if (a.str[i] != b.str[i]) {
      *out_cmp = ((unsigned int)a.str[i] < (unsigned int)b.str[i]) ? -1 : 1;
      return;
    }
  }
  if (a.length < b.length) {
    *out_cmp = -1;
    return;
  }
  if (a.length > b.length) {
    *out_cmp = 1;
    return;
  }
  *out_cmp = 0;
}

/**
 * \brief Advances `it` to the next non-empty, non-`"."` element for lexical
 * relative calculation.
 *
 * \param it Iterator to advance.
 * \param out_elem Output element.
 * \param out_has Set to `cfs_true` if an element was found.
 */
static void cfs_next_rel_elem(cfs_path_iterator *it, cfs_path_element *out_elem,
                              cfs_bool *out_has) {
  for (;;) {
    cfs_path_itr_next_unchecked(it, out_elem, out_has);
    if (!*out_has)
      return;
    if (out_elem->length == 0)
      continue;
    if (out_elem->length == 1 && out_elem->str[0] == CFS_CHAR('.'))
      continue;
    return;
  }
}

/*
 * \brief Performs the cfs_path_lexically_relative filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the path_lexically_relative
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_relative(
    const cfs_path *p, const cfs_path *base, cfs_path *out) {
  cfs_size_t rn_p;
  cfs_size_t rn_b;
  cfs_size_t rd_p;
  cfs_size_t rd_b;
  cfs_path_iterator it_p;
  cfs_path_iterator it_b;
  cfs_path_element el_p;
  cfs_path_element el_b;
  cfs_bool has_p = cfs_false;
  cfs_bool has_b = cfs_false;
  long up_count = 0;
  long k;
  cfs_errc rc;

  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p || !p->str)
    return cfs_errc_invalid_argument;
  if (!base || !base->str || base->length == 0) {
    return cfs_path_assign(out, p->str);
  }

  cfs_get_root_name_len(p, &rn_p);
  cfs_get_root_name_len(base, &rn_b);
  cfs_get_root_dir_len(p, rn_p, &rd_p);
  cfs_get_root_dir_len(base, rn_b, &rd_b);
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  if (rn_p != rn_b ||
      (rn_p > 0 && CFS_RAW_STRNCMP(p->str, base->str, rn_p) != 0) ||
      ((rd_p > 0) != (rd_b > 0))) {
    return cfs_errc_success;
  }
#else
  if ((rd_p > 0) != (rd_b > 0)) {
    return cfs_errc_success;
  }
#endif

  cfs_path_itr_init_unchecked(p, &it_p);
  cfs_path_itr_init_unchecked(base, &it_b);
  for (;;) {
    int cmp = 0;
    cfs_next_rel_elem(&it_p, &el_p, &has_p);
    cfs_next_rel_elem(&it_b, &el_b, &has_b);
    if (!has_p || !has_b)
      break;
    cfs_elem_cmp(el_p, el_b, &cmp);
    if (cmp != 0)
      break;
  }

  while (has_b) {
    if (el_b.length == 2 && el_b.str[0] == CFS_CHAR('.') &&
        el_b.str[1] == CFS_CHAR('.')) {
      up_count--;
      if (up_count < 0)
        return cfs_errc_success;
    } else {
      up_count++;
    }
    cfs_next_rel_elem(&it_b, &el_b, &has_b);
  }

  if (up_count == 0 && !has_p) {
    return cfs_path_assign(out, CFS_STR("."));
  }

  for (k = 0; k < up_count; ++k) {
    rc = cfs_path_append(out, CFS_STR(".."));
    if (rc != cfs_errc_success)
      goto cleanup;
  }

  while (has_p) {
    rc = cfs_path_append_n(out, el_p.str, el_p.length);
    if (rc != cfs_errc_success)
      goto cleanup;
    cfs_next_rel_elem(&it_p, &el_p, &has_p);
  }

  return cfs_errc_success;

cleanup:
  cfs_path_destroy(out);
  return rc;
}

/*
 * \brief Performs the cfs_path_lexically_proximate filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the path_lexically_proximate
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_proximate(
    const cfs_path *p, const cfs_path *base, cfs_path *out) {
  cfs_errc rc = cfs_path_lexically_relative(p, base, out);
  if (rc != cfs_errc_success)
    return rc;
  if (out->length == 0 && p->length > 0) {
    return cfs_path_assign(out, p->str);
  }
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_is_absolute filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_absolute operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_absolute(const cfs_path *p,
                                                     cfs_bool *out) {
  cfs_size_t root_name_len;
  cfs_size_t root_dir_len;

  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;

  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);

#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  if (root_name_len > 0 && root_dir_len > 0) {
    *out = cfs_true;
  } else {
    *out = cfs_false;
  }
#else
  if (root_dir_len > 0)
    *out = cfs_true;
#endif
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_has_root_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_path(const cfs_path *p,
                                                       cfs_bool *out) {
  cfs_size_t root_name_len;
  cfs_size_t root_dir_len;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  if ((root_name_len + root_dir_len) > 0)
    *out = cfs_true;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_has_root_name filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_name operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_name(const cfs_path *p,
                                                       cfs_bool *out) {
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  {
    cfs_size_t rn_len = 0;
    cfs_get_root_name_len(p, &rn_len);
    if (rn_len > 0)
      *out = cfs_true;
  }
#endif
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_has_root_directory filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_directory
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_directory(const cfs_path *p,
                                                            cfs_bool *out) {
  cfs_size_t root_name_len = 0;
  cfs_size_t root_dir_len = 0;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  if (root_dir_len > 0)
    *out = cfs_true;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_has_relative_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_relative_path
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_relative_path(const cfs_path *p,
                                                           cfs_bool *out) {
  cfs_size_t root_name_len, root_dir_len;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  if (p->length > (root_name_len + root_dir_len))
    *out = cfs_true;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_has_parent_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_parent_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_parent_path(const cfs_path *p,
                                                         cfs_bool *out) {
  cfs_path parent;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_path_init(&parent);
  rc = cfs_path_parent_path(p, &parent);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (parent.length > 0)
    *out = cfs_true;
cleanup:
  cfs_path_destroy(&parent);
  return rc;
}

/*
 * \brief Performs the cfs_path_has_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_filename operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_filename(const cfs_path *p,
                                                      cfs_bool *out) {
  cfs_path fn;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_path_init(&fn);
  rc = cfs_path_filename(p, &fn);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (fn.length > 0)
    *out = cfs_true;
cleanup:
  cfs_path_destroy(&fn);
  return rc;
}

/*
 * \brief Performs the cfs_path_has_stem filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_stem operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_stem(const cfs_path *p,
                                                  cfs_bool *out) {
  cfs_path stem;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_path_init(&stem);
  rc = cfs_path_stem(p, &stem);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (stem.length > 0)
    *out = cfs_true;
cleanup:
  cfs_path_destroy(&stem);
  return rc;
}

/*
 * \brief Performs the cfs_path_has_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_extension operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_extension(const cfs_path *p,
                                                       cfs_bool *out) {
  cfs_path ext;
  cfs_errc rc;
  if (!out)
    return cfs_errc_invalid_argument;
  *out = cfs_false;
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;
  cfs_path_init(&ext);
  rc = cfs_path_extension(p, &ext);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (ext.length > 0)
    *out = cfs_true;
cleanup:
  cfs_path_destroy(&ext);
  return rc;
}

/*
 * \brief Performs the cfs_path_is_relative filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_relative operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_relative(const cfs_path *p,
                                                     cfs_bool *out) {
  cfs_errc rc;
  if (!p)
    return cfs_errc_invalid_argument;
  rc = cfs_path_is_absolute(p, out);
  if (rc != cfs_errc_success)
    return rc;
  *out = *out ? cfs_false : cfs_true;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_path_compare filesystem operation.
 *
 * \param lhs Argument representing the target resource.
 * \param rhs Argument representing the target resource.
 * \param out Pointer to store the lexicographical comparison result.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_compare(const cfs_path *lhs,
                                                 const cfs_path *rhs,
                                                 int *out) {
  cfs_path_iterator it_l;
  cfs_path_iterator it_r;
  cfs_path_element el_l;
  cfs_path_element el_r;
  cfs_bool has_l = cfs_false;
  cfs_bool has_r = cfs_false;
  if (!lhs || !rhs || !out)
    return cfs_errc_invalid_argument;
  cfs_path_itr_init_unchecked(lhs, &it_l);
  cfs_path_itr_init_unchecked(rhs, &it_r);
  for (;;) {
    int cmp = 0;
    cfs_path_itr_next_unchecked(&it_l, &el_l, &has_l);
    cfs_path_itr_next_unchecked(&it_r, &el_r, &has_r);
    if (!has_l && !has_r) {
      *out = 0;
      return cfs_errc_success;
    }
    if (!has_l) {
      *out = -1;
      return cfs_errc_success;
    }
    if (!has_r) {
      *out = 1;
      return cfs_errc_success;
    }
    cfs_elem_cmp(el_l, el_r, &cmp);
    if (cmp != 0) {
      *out = cmp;
      return cfs_errc_success;
    }
  }
}

/*
 * \brief Performs the cfs_path_lexically_normal filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_lexically_normal
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_normal(const cfs_path *p,
                                                          cfs_path *out) {
  cfs_size_t root_name_len, root_dir_len, root_len;
  cfs_size_t i, start, end;
  cfs_bool is_sep = cfs_false;
  cfs_size_t comps_len = 0;
  cfs_errc rc;
  struct cfs_path_component {
    cfs_size_t s, e;
  } *comps = NULL;

  if (!out)
    return cfs_errc_invalid_argument;
  cfs_path_init(out);
  if (!p || !p->str || p->length == 0)
    return cfs_errc_success;

  rc = cfs_calloc((p->length / 2) + 2, sizeof(struct cfs_path_component),
                  (void **)&comps);
  if (rc != cfs_errc_success)
    goto cleanup;

  cfs_get_root_name_len(p, &root_name_len);
  cfs_get_root_dir_len(p, root_name_len, &root_dir_len);
  root_len = root_name_len + root_dir_len;

  rc = cfs_path_reserve(out, p->length + 2);
  if (rc != cfs_errc_success)
    goto cleanup;
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  if (root_name_len > 0) {
    CFS_STRNCPY_SAFE(out->str, out->capacity, p->str, root_name_len);
    out->length = root_name_len;
    out->str[out->length] = CFS_CHAR('\0');
  }
#endif
  if (root_dir_len > 0) {
    out->str[out->length++] = PATH_SEP_CHAR;
    out->str[out->length] = CFS_CHAR('\0');
  }

  start = root_len;
  while (start < p->length) {
    cfs_is_separator(p->str[start], &is_sep);
    if (is_sep) {
      start++;
      continue;
    }
    end = start;
    while (end < p->length) {
      cfs_is_separator(p->str[end], &is_sep);
      if (is_sep)
        break;
      end++;
    }

    if (end - start == 1 && p->str[start] == CFS_CHAR('.')) {
      /* ignore . */
    } else if (end - start == 2 && p->str[start] == CFS_CHAR('.') &&
               p->str[start + 1] == CFS_CHAR('.')) {
      if (comps_len > 0) {
        cfs_size_t prev_s = comps[comps_len - 1].s;
        cfs_size_t prev_e = comps[comps_len - 1].e;
        if (!(prev_e - prev_s == 2 && p->str[prev_s] == CFS_CHAR('.') &&
              p->str[prev_s + 1] == CFS_CHAR('.'))) {
          comps_len--;
        } else {
          comps[comps_len].s = start;
          comps[comps_len].e = end;
          comps_len++;
        }
      } else if (root_dir_len == 0) {
        comps[comps_len].s = start;
        comps[comps_len].e = end;
        comps_len++;
      }
    } else {
      comps[comps_len].s = start;
      comps[comps_len].e = end;
      comps_len++;
    }
    start = end;
  }

  for (i = 0; i < comps_len; i++) {
    cfs_size_t len = comps[i].e - comps[i].s;
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
    if (i > 0 || (root_name_len > 0 && root_dir_len == 0)) {
#else
    if (i > 0) {
#endif
      out->str[out->length++] = PATH_SEP_CHAR;
      out->str[out->length] = CFS_CHAR('\0');
    }
    CFS_STRNCPY_SAFE(out->str + out->length, out->capacity - out->length,
                     p->str + comps[i].s, len);
    out->length += len;
    out->str[out->length] = CFS_CHAR('\0');
  }

  if (out->length == 0) {
    out->str[0] = CFS_CHAR('.');
    out->str[1] = CFS_CHAR('\0');
    out->length = 1;
  }

cleanup:
  cfs_cleanup_out_path(out, rc);
  cfs_free(comps);
  return rc;
}
