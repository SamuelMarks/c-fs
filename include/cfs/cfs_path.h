/**
 * \file cfs_path.h
 * \brief Dynamic filesystem path structure, decomposition, observers, and
 * lexical operations.
 */
#ifndef CFS_PATH_H
#define CFS_PATH_H

/* clang-format off */
#include "cfs/cfs_string_error.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Phase 8: Path Struct Basics */

/* 76. Define platform-specific path separator macros */
#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
/** @brief Preferred native path separator character. */
#define CFS_PREFERRED_SEPARATOR CFS_CHAR('\\')
/** @brief Native path separator character alias. */
#define PATH_SEP_CHAR CFS_CHAR('\\')
/** @brief Native path separator string literal. */
#define PATH_SEP_STR CFS_STR("\\")
#else
/** @brief Preferred native path separator character. */
#define CFS_PREFERRED_SEPARATOR CFS_CHAR('/')
/** @brief Native path separator character alias. */
#define PATH_SEP_CHAR CFS_CHAR('/')
/** @brief Native path separator string literal. */
#define PATH_SEP_STR CFS_STR("/")
#endif

/* 71. Define opaque cfs_path struct */
/**
 * \brief Opaque representation of a filesystem path with dynamic allocation
 * scaling.
 */
typedef struct cfs_path {
  /** \brief Pointer to the dynamically allocated string buffer. */
  cfs_char_t *str;
  /** \brief Number of meaningful characters stored in the buffer (excluding
   * null-terminator). */
  cfs_size_t length;
  /** \brief Total allocated byte capacity of the string buffer. */
  cfs_size_t capacity;
} cfs_path;

/** \brief 72-75, 77-79. Path Initialization, Mutation, and Destruction */
/**
 * \brief Initializes an empty `cfs_path` structure.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_init(cfs_path *p);
/**
 * \brief Initializes a `cfs_path` structure using a provided string source.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The null-terminated string to initialize the path with.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_init_str(cfs_path *p,
                                                  const cfs_char_t *source);
/**
 * \brief Destroys a `cfs_path` structure, releasing its allocated memory.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_destroy(cfs_path *p);
/**
 * \brief Creates a deep copy of a `cfs_path` structure into an uninitialized or
 * previously destroyed destination `cfs_path`.
 *
 * \param dest Pointer to the destination `cfs_path` (initialized at entry;
 * destroy any prior allocation first).
 * \param src Pointer to the source buffer or path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_clone(cfs_path *dest,
                                               const cfs_path *src);
/**
 * \brief Mutates the path in-place, converting all directory separators to the
 * native OS preferred separator.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_make_preferred(cfs_path *p);
/**
 * \brief Retrieves the underlying null-terminated C string from a path.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_c_str operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_c_str(const cfs_path *p,
                                               const cfs_char_t **out);
/* Returns dynamically allocated generic path string (e.g. forward slashes on
 * Windows). Caller must free. */
/**
 * \brief Returns a dynamically allocated string using generic (forward slash)
 * directory separators.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_generic_string operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_generic_string(const cfs_path *p,
                                                        cfs_char_t **out);
/* Phase 9: Path Building */

/** \brief 81-84, 88. Path assignment, concatenation, and manipulation */
/**
 * \brief Assigns a new string source to an existing `cfs_path` structure,
 * clearing the previous contents.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The new string to assign to the path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_assign(cfs_path *p,
                                                const cfs_char_t *source);
/**
 * \brief Appends a source string to the path, resolving directory separators
 * intelligently.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The string to append to the path.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_append(cfs_path *p,
                                                const cfs_char_t *source);
/**
 * \brief Concatenates a string directly to the end of the path without
 * inserting separators.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param source The string to concatenate.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_concat(cfs_path *p,
                                                const cfs_char_t *source);
/**
 * \brief Clears the contents of the path, rendering it empty without freeing
 * its capacity.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_clear(cfs_path *p);
/**
 * \brief Swaps the contents and capacities of two `cfs_path` structures.
 *
 * \param lhs The left-hand side path to swap.
 * \param rhs The right-hand side path to swap.
 */
CFS_API void cfs_path_swap(cfs_path *lhs, cfs_path *rhs);
/* Phase 10: Path Decomposition - Root Analysis */

/** \brief Extracts drive letters (Windows) or root nodes. Returns path
 * instance. */
/**
 * \brief Performs the cfs_path_root_name filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_name operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_name(const cfs_path *p,
                                                   cfs_path *out);
/** \brief Extracts base root separator. Returns path instance. */
/**
 * \brief Performs the cfs_path_root_directory filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_directory operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_directory(const cfs_path *p,
                                                        cfs_path *out);
/** \brief Combines root name and root directory. Returns path instance. */
/**
 * \brief Performs the cfs_path_root_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_root_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_root_path(const cfs_path *p,
                                                   cfs_path *out);
/* Phase 11: Path Decomposition - Elements */

/** \brief 101. Returns path relative to the root path */
/**
 * \brief Performs the cfs_path_relative_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_relative_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_relative_path(const cfs_path *p,
                                                       cfs_path *out);
/** \brief 102. Returns path of the parent directory */
/**
 * \brief Performs the cfs_path_parent_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_parent_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_parent_path(const cfs_path *p,
                                                     cfs_path *out);
/** \brief 103. Returns the filename component */
/**
 * \brief Performs the cfs_path_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_filename operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_filename(const cfs_path *p,
                                                  cfs_path *out);
/** \brief 104. Returns the stem (filename without extension) */
/**
 * \brief Performs the cfs_path_stem filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_stem operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_stem(const cfs_path *p, cfs_path *out);
/** \brief 105. Returns the file extension */
/**
 * \brief Performs the cfs_path_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_extension operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_extension(const cfs_path *p,
                                                   cfs_path *out);
/* Phase 12: Path Modifiers */

/** \brief 111. Replaces the terminal filename component */
/**
 * \brief Performs the cfs_path_replace_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param replacement Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_path_replace_filename(cfs_path *p, const cfs_char_t *replacement);
/** \brief 112. Replaces the extension of the terminal component */
/**
 * \brief Performs the cfs_path_replace_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param replacement Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_path_replace_extension(cfs_path *p, const cfs_char_t *replacement);
/** \brief 113. Removes the terminal filename component (truncates back to
 * parent) */
/**
 * \brief Performs the cfs_path_remove_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 */
CFS_API void cfs_path_remove_filename(cfs_path *p);

/* Phase 13: Path Observers & Comparisons */

/** \brief Observers */
/**
 * \brief Checks if the path is entirely empty.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_empty operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_empty(const cfs_path *p,
                                                  cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_root_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_path(const cfs_path *p,
                                                       cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_root_name filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_name operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_name(const cfs_path *p,
                                                       cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_root_directory filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_root_directory
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_root_directory(const cfs_path *p,
                                                            cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_relative_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_relative_path
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_relative_path(const cfs_path *p,
                                                           cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_parent_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_parent_path operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_parent_path(const cfs_path *p,
                                                         cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_filename filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_filename operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_filename(const cfs_path *p,
                                                      cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_stem filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_stem operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_stem(const cfs_path *p,
                                                  cfs_bool *out);
/**
 * \brief Performs the cfs_path_has_extension filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_has_extension operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_has_extension(const cfs_path *p,
                                                       cfs_bool *out);
/**
 * \brief Performs the cfs_path_is_absolute filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_absolute operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_absolute(const cfs_path *p,
                                                     cfs_bool *out);
/**
 * \brief Performs the cfs_path_is_relative filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_is_relative operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_is_relative(const cfs_path *p,
                                                     cfs_bool *out);

/** \brief Lexicographical comparison */
/**
 * \brief Performs the cfs_path_compare filesystem operation.
 *
 * \param lhs Argument representing the target resource.
 * \param rhs Argument representing the target resource.
 * \param out Pointer to store the lexicographical comparison result.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_compare(const cfs_path *lhs,
                                                 const cfs_path *rhs, int *out);
/* Phase 14: Lexical Path Operations */

/** \brief 132. Lexically normalizes the path (resolves . and .. internally) */
/**
 * \brief Performs the cfs_path_lexically_normal filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the path_lexically_normal
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_normal(const cfs_path *p,
                                                          cfs_path *out);
/** \brief 134. Returns a path representing how to get from base to p */
/**
 * \brief Performs the cfs_path_lexically_relative filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the path_lexically_relative
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_relative(
    const cfs_path *p, const cfs_path *base, cfs_path *out);
/* 135. Returns relative path if mathematically divergent, otherwise the
 * original path */
/**
 * \brief Performs the cfs_path_lexically_proximate filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param base Argument representing the target resource.
 * \param out Pointer to store the result of the path_lexically_proximate
 * operation. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_lexically_proximate(
    const cfs_path *p, const cfs_path *base, cfs_path *out);

/* Internal path element iterator structure */
/**
 * \brief Data structure for cfs_path_element.
 */
typedef struct cfs_path_element {
  /** \brief Pointer to the dynamically allocated string buffer. */
  const cfs_char_t *str;
  /** \brief Number of meaningful characters stored in the buffer (excluding
   * null-terminator). */
  cfs_size_t length;
} cfs_path_element;

/**
 * \brief Data structure for cfs_path_iterator.
 */
typedef struct cfs_path_iterator {
  /** \brief Represents the path_str enumerator or field data. */
  const cfs_char_t *path_str;
  /** \brief Represents the path_len enumerator or field data. */
  cfs_size_t path_len;
  /** \brief Represents the current_pos enumerator or field data. */
  cfs_size_t current_pos;
} cfs_path_iterator;

/**
 * \brief Initializes a component iterator over a `cfs_path`.
 *
 * \param p Pointer to the `cfs_path` to iterate over.
 * \param out_it Pointer to the `cfs_path_iterator` to initialize.
 * \return 0 on success, or `cfs_errc_invalid_argument` if `out_it` is NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_path_itr_init(const cfs_path *p,
                                                  cfs_path_iterator *out_it);

/**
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
                                                  cfs_bool *out_has_elem);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_PATH_H */
