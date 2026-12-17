/**
 * \file cfs_dir.h
 * \brief Directory entry observers and standard/recursive directory iterators.
 */
#ifndef CFS_DIR_H
#define CFS_DIR_H

/* clang-format off */
#include "cfs/cfs_fs.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Phase 19: Directory Iteration */

/* 181. Directory entry structure caching path and status */
/**
 * @brief Data structure for cfs_directory_entry.
 */
typedef struct cfs_directory_entry {
  /** @brief Represents the path enumerator or field data. */
  cfs_path path;
  /** @brief Represents the status enumerator or field data. */
  cfs_file_status status;
  /** @brief Represents the symlink_status enumerator or field data. */
  cfs_file_status symlink_status;
} cfs_directory_entry;

/**
 * \brief Initializes an empty `cfs_directory_entry` with unknown cached status.
 *
 * \param entry Pointer to the `cfs_directory_entry` to initialize.
 */
CFS_API void cfs_dir_entry_init(cfs_directory_entry *entry);
/**
 * \brief Releases resources owned by a `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to destroy.
 */
CFS_API void cfs_dir_entry_destroy(cfs_directory_entry *entry);
/**
 * \brief Updates cached status attributes of a `cfs_directory_entry` from disk.
 *
 * \param entry Pointer to the `cfs_directory_entry` to refresh.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_refresh(cfs_directory_entry *entry, cfs_error_code *ec);
/**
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
                                                     cfs_error_code *ec);
/**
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
    cfs_error_code *ec);
/**
 * \brief Retrieves a pointer to the `cfs_path` stored in a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out_path Output pointer receiving `&entry->path`.
 * \return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_entry_path(const cfs_directory_entry *entry, const cfs_path **out_path);
/**
 * \brief Retrieves the target status (following symlinks) of a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output pointer receiving the resolved `cfs_file_status`.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_status(
    const cfs_directory_entry *entry, cfs_file_status *out, cfs_error_code *ec);
/**
 * \brief Retrieves the link status (not following symlinks) of a
 * `cfs_directory_entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output pointer receiving the resolved `cfs_file_status`.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_symlink_status(
    const cfs_directory_entry *entry, cfs_file_status *out, cfs_error_code *ec);
/**
 * \brief Checks whether the node referenced by `entry` exists.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_exists(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a regular file.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_regular_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a directory.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_directory(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` itself is a symbolic link.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_symlink(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a block device.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_block_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a character device.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_character_file(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a named pipe (FIFO).
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_fifo(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a socket.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_socket(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Checks whether `entry` refers to a non-regular, non-directory,
 * non-symlink existing node.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output boolean result.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_is_other(
    const cfs_directory_entry *entry, cfs_bool *out, cfs_error_code *ec);
/**
 * \brief Queries the byte size of the regular file referenced by `entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output file size in bytes.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_file_size(
    const cfs_directory_entry *entry, cfs_uintmax_t *out, cfs_error_code *ec);
/**
 * \brief Queries the hard-link count of the node referenced by `entry`.
 *
 * \param entry Pointer to the `cfs_directory_entry` to inspect.
 * \param out Output hard-link count.
 * \param ec Optional output error code.
 * \return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_entry_hard_link_count(
    const cfs_directory_entry *entry, cfs_uintmax_t *out, cfs_error_code *ec);
/**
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
                              cfs_file_time_type *out, cfs_error_code *ec);

/* 182-185. Standard Directory Iterator */
/** @brief Opaque handle for non-recursive directory iteration. */
typedef struct cfs_directory_iterator cfs_directory_iterator;

/**
 * @brief Performs the cfs_dir_itr_init filesystem operation.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param out_it Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_itr_init(
    const cfs_path *p, cfs_directory_iterator **out_it, cfs_error_code *ec);
/**
 * @brief Opens a non-recursive directory iterator with explicit
 * `cfs_directory_options`.
 *
 * @param p Directory path to iterate.
 * @param opts Iteration options (such as `skip_permission_denied`).
 * @param out_it Output iterator pointer.
 * @param ec Optional output error code.
 * @return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_itr_init_opts(const cfs_path *p, cfs_directory_options opts,
                      cfs_directory_iterator **out_it, cfs_error_code *ec);
/**
 * @brief Performs the cfs_dir_itr_next filesystem operation.
 *
 * @param it Argument representing the target resource.
 * @param out_entry Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_dir_itr_next(cfs_directory_iterator *it,
                 const cfs_directory_entry **out_entry, cfs_error_code *ec);
/**
 * @brief Performs the cfs_dir_itr_close filesystem operation.
 *
 * @param it Argument representing the target resource.
 */
CFS_API void cfs_dir_itr_close(cfs_directory_iterator *it);

/* 186-189. Recursive Directory Iterator */
/** @brief Opaque handle for recursive directory iteration. */
typedef struct cfs_recursive_directory_iterator
    cfs_recursive_directory_iterator;

/**
 * @brief Performs the cfs_rec_dir_itr_init filesystem operation.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param out_it Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_init(
    const cfs_path *p, cfs_recursive_directory_iterator **out_it,
    cfs_error_code *ec);
/**
 * @brief Opens a recursive directory iterator with explicit
 * `cfs_directory_options`.
 *
 * @param p Root directory path to traverse recursively.
 * @param opts Traversal options (`follow_directory_symlink`,
 * `skip_permission_denied`).
 * @param out_it Output recursive iterator pointer.
 * @param ec Optional output error code.
 * @return 0 on success, or non-zero on error.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_init_opts(
    const cfs_path *p, cfs_directory_options opts,
    cfs_recursive_directory_iterator **out_it, cfs_error_code *ec);
/**
 * @brief Performs the cfs_rec_dir_itr_next filesystem operation.
 *
 * @param it Argument representing the target resource.
 * @param out_entry Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_rec_dir_itr_next(cfs_recursive_directory_iterator *it,
                     const cfs_directory_entry **out_entry, cfs_error_code *ec);
/**
 * @brief Prevents the iterator from descending into the currently evaluated
 * directory node.
 *
 * @param it Pointer to the recursive directory iterator to modify.
 */
CFS_API void
cfs_rec_dir_itr_disable_recursion_pending(cfs_recursive_directory_iterator *it);
/**
 * @brief Moves the iterator one level up in the directory tree.
 *
 * @param it Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_rec_dir_itr_pop(cfs_recursive_directory_iterator *it, cfs_error_code *ec);
/**
 * @brief Queries the current recursion depth of a recursive directory iterator.
 *
 * @param it Pointer to the recursive directory iterator.
 * @param out_depth Output depth (`0` for root directory entries).
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_depth(
    const cfs_recursive_directory_iterator *it, int *out_depth);
/**
 * @brief Queries whether subdirectory recursion is currently enabled for the
 * active entry.
 *
 * @param it Pointer to the recursive directory iterator.
 * @param out_pending Output boolean flag.
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rec_dir_itr_recursion_pending(
    const cfs_recursive_directory_iterator *it, cfs_bool *out_pending);
/**
 * @brief Performs the cfs_rec_dir_itr_close filesystem operation.
 *
 * @param it Argument representing the target resource.
 */
CFS_API void cfs_rec_dir_itr_close(cfs_recursive_directory_iterator *it);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_DIR_H */
