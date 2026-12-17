/**
 * \file cfs_fs.h
 * \brief Filesystem status queries, path resolution, links, copy, permissions,
 * and mutations.
 */
#ifndef CFS_FS_H
#define CFS_FS_H

/* clang-format off */
#include "cfs/cfs_path.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** \brief 114. Returns absolute path */
/**
 * \brief Performs the cfs_absolute filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pre-initialized `cfs_path` (`cfs_path_init`) receiving the result
 * (reusing existing capacity on success, or destroyed on error).
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_absolute(const cfs_path *p, cfs_path *out,
                                             cfs_error_code *ec);

/* Copy file options mirroring std::filesystem::copy_options */
/**
 * \brief Data structure for cfs_copy_options.
 */
typedef enum cfs_copy_options {
  /** \brief Default copy behavior; error if destination exists. */
  cfs_copy_options_none = 0,
  /** \brief Skip existing destination files without error. */
  cfs_copy_options_skip_existing = 1,
  /** \brief Replace existing destination files unconditionally. */
  cfs_copy_options_overwrite_existing = 2,
  /** \brief Replace existing destination files only if source is newer. */
  cfs_copy_options_update_existing = 4,
  /** \brief Recursively copy subdirectories and their contents. */
  cfs_copy_options_recursive = 8,
  /** \brief Copy symbolic links as symbolic links rather than targets. */
  cfs_copy_options_copy_symlinks = 16,
  /** \brief Ignore symbolic links encountered during copy. */
  cfs_copy_options_skip_symlinks = 32,
  /** \brief Copy directory structure without copying non-directory files. */
  cfs_copy_options_directories_only = 64,
  /** \brief Create symbolic links instead of copying file contents. */
  cfs_copy_options_create_symlinks = 128,
  /** \brief Create hard links instead of copying file contents. */
  cfs_copy_options_create_hard_links = 256
} cfs_copy_options;

/** \brief Phase 20: Missing std::filesystem functions */
/**
 * \brief Performs the cfs_canonical filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pre-initialized `cfs_path` (`cfs_path_init`) receiving the
 * canonical path (reusing existing capacity).
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_canonical(const cfs_path *p, cfs_path *out,
                                              cfs_error_code *ec);
/**
 * \brief Performs the cfs_weakly_canonical filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the weakly_canonical operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_weakly_canonical(const cfs_path *p,
                                                     cfs_path *out,
                                                     cfs_error_code *ec);
/**
 * \brief Performs the cfs_read_symlink filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the read_symlink operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_read_symlink(const cfs_path *p,
                                                 cfs_path *out,
                                                 cfs_error_code *ec);
/**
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
                                             cfs_path *out, cfs_error_code *ec);
/**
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
                                              cfs_error_code *ec);
/**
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
                                         cfs_error_code *ec);
/**
 * \brief Performs the cfs_copy_symlink filesystem operation.
 *
 * \param existing_symlink Argument representing the target resource.
 * \param new_symlink Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_copy_symlink(const cfs_path *existing_symlink, const cfs_path *new_symlink,
                 cfs_error_code *ec);

/* Phase 15 & 16: Filesystem Information & Status */

/* 144. Define file types matching std::filesystem::file_type */
/**
 * \brief Represents the specific node type of a file (e.g. regular, directory,
 * socket).
 */
typedef enum cfs_file_type {
  /** \brief Represents the cfs_file_type_none enumerator or field data. */
  cfs_file_type_none = 0,
  /** \brief Represents the cfs_file_type_not_found enumerator or field data. */
  cfs_file_type_not_found = -1,
  /** \brief Represents the cfs_file_type_regular enumerator or field data. */
  cfs_file_type_regular = 1,
  /** \brief Represents the cfs_file_type_directory enumerator or field data. */
  cfs_file_type_directory = 2,
  /** \brief Represents the cfs_file_type_symlink enumerator or field data. */
  cfs_file_type_symlink = 3,
  /** \brief Represents the cfs_file_type_block enumerator or field data. */
  cfs_file_type_block = 4,
  /** \brief Represents the cfs_file_type_character enumerator or field data. */
  cfs_file_type_character = 5,
  /** \brief Represents the cfs_file_type_fifo enumerator or field data. */
  cfs_file_type_fifo = 6,
  /** \brief Represents the cfs_file_type_socket enumerator or field data. */
  cfs_file_type_socket = 7,
  /** \brief Unknown file type. */ cfs_file_type_unknown = 8
} cfs_file_type;

/** \brief OS-agnostic permissions (matches std::filesystem::perms) */
typedef unsigned int cfs_perms;

/**
 * \brief Named POSIX-style permission bitmask constants matching
 * `std::filesystem::perms`.
 */
typedef enum cfs_perms_bits {
  /** \brief No permission bits set. */
  cfs_perms_none = 0,
  /** \brief Others have execute permission (`01`). */
  cfs_perms_others_exec = 01,
  /** \brief Others have write permission (`02`). */
  cfs_perms_others_write = 02,
  /** \brief Others have read permission (`04`). */
  cfs_perms_others_read = 04,
  /** \brief Others have read, write, and execute permissions (`07`). */
  cfs_perms_others_all = 07,
  /** \brief Group has execute permission (`010`). */
  cfs_perms_group_exec = 010,
  /** \brief Group has write permission (`020`). */
  cfs_perms_group_write = 020,
  /** \brief Group has read permission (`040`). */
  cfs_perms_group_read = 040,
  /** \brief Group has read, write, and execute permissions (`070`). */
  cfs_perms_group_all = 070,
  /** \brief Owner has execute permission (`0100`). */
  cfs_perms_owner_exec = 0100,
  /** \brief Owner has write permission (`0200`). */
  cfs_perms_owner_write = 0200,
  /** \brief Owner has read permission (`0400`). */
  cfs_perms_owner_read = 0400,
  /** \brief Owner has read, write, and execute permissions (`0700`). */
  cfs_perms_owner_all = 0700,
  /** \brief All users have read, write, and execute permissions (`0777`). */
  cfs_perms_all = 0777,
  /** \brief Sticky bit (`01000`). */
  cfs_perms_sticky_bit = 01000,
  /** \brief Set-group-ID on execution (`02000`). */
  cfs_perms_set_gid = 02000,
  /** \brief Set-user-ID on execution (`04000`). */
  cfs_perms_set_uid = 04000,
  /** \brief Mask covering all permission and special mode bits (`07777`). */
  cfs_perms_mask = 07777,
  /** \brief Unknown permissions sentinel (`0xFFFF`). */
  cfs_perms_unknown = 0xFFFF
} cfs_perms_bits;

/**
 * \brief Data structure for cfs_perm_options.
 */
typedef enum cfs_perm_options {
  /** \brief Represents the cfs_perm_options_replace enumerator or field data.
   */
  cfs_perm_options_replace = 1,
  /** \brief Represents the cfs_perm_options_add enumerator or field data. */
  cfs_perm_options_add = 2,
  /** \brief Represents the cfs_perm_options_remove enumerator or field data. */
  cfs_perm_options_remove = 4,
  /** \brief Do not follow symlinks. */ cfs_perm_options_nofollow = 8
} cfs_perm_options;

/**
 * \brief Data structure for cfs_directory_options.
 */
typedef enum cfs_directory_options {
  /** \brief Represents the cfs_directory_options_none enumerator or field data.
   */
  cfs_directory_options_none = 0,
  /** \brief Represents the cfs_directory_options_follow_directory_symlink
     enumerator or field data. */
  cfs_directory_options_follow_directory_symlink = 1,
  /** \brief Skip directories if permission is denied. */
  cfs_directory_options_skip_permission_denied = 2
} cfs_directory_options;

/* Status struct holding retrieved OS attributes */
/**
 * \brief Data structure for cfs_file_status.
 */
typedef struct cfs_file_status {
  /** \brief Represents the type enumerator or field data. */
  cfs_file_type type;
  /** \brief Represents the permissions enumerator or field data. */
  cfs_perms permissions;
} cfs_file_status;

/** \brief 141-142. Core Status Queries */
/**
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
                                           cfs_error_code *ec);
/**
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
                                                   cfs_error_code *ec);
/**
 * \brief Performs the cfs_status_known filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the status_known operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status_known(cfs_file_status s,
                                                 cfs_bool *out);
/**
 * \brief Converts raw OS `st_mode` bits into a normalized `cfs_file_status`.
 *
 * \param raw_mode Raw `st_mode` bitmask from `stat`/`lstat`/`_stat64`.
 * \param out Pointer to store the decoded `cfs_file_status`.
 * \return 0 on success, or `cfs_errc_invalid_argument` if `out` is NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status_from_mode(unsigned int raw_mode,
                                                     cfs_file_status *out);

/** \brief 145. Exists Observer */
/**
 * \brief Evaluates if a given file status indicates an existing filesystem
 * node.
 *
 * \param s The file status struct to evaluate.
 * \param out Pointer to store the result of the exists operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_exists(cfs_file_status s, cfs_bool *out);
/**
 * \brief Checks if a given path corresponds to an existing filesystem node.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the exists_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_exists_path(const cfs_path *p,
                                                cfs_bool *out,
                                                cfs_error_code *ec);

/** \brief 151-159. Filesystem Type Queries */
/**
 * \brief Performs the cfs_is_block_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_block_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_block_file(cfs_file_status s,
                                                  cfs_bool *out);
/**
 * \brief Performs the cfs_is_character_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_character_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_character_file(cfs_file_status s,
                                                      cfs_bool *out);
/**
 * \brief Performs the cfs_is_directory filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_directory operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_directory(cfs_file_status s,
                                                 cfs_bool *out);
/**
 * \brief Performs the cfs_is_fifo filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_fifo operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_fifo(cfs_file_status s, cfs_bool *out);
/**
 * \brief Performs the cfs_is_other filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_other operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_other(cfs_file_status s, cfs_bool *out);
/**
 * \brief Performs the cfs_is_regular_file filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_regular_file operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_regular_file(cfs_file_status s,
                                                    cfs_bool *out);
/**
 * \brief Performs the cfs_is_socket filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_socket operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_socket(cfs_file_status s, cfs_bool *out);
/**
 * \brief Performs the cfs_is_symlink filesystem operation.
 *
 * \param s Argument representing the target resource.
 * \param out Pointer to store the result of the is_symlink operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_symlink(cfs_file_status s,
                                               cfs_bool *out);

/** \brief 154. Is Empty Query (Directory or zero-byte file) */
/**
 * \brief Performs the cfs_is_empty_path filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the is_empty_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_empty_path(const cfs_path *p,
                                                  cfs_bool *out,
                                                  cfs_error_code *ec);
/* Phase 17: Filesystem Operations - Creation */

/** \brief 161. Create a single directory node */
/**
 * \brief Creates a single new directory node at the given path.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory(const cfs_path *p,
                                                     cfs_error_code *ec);
/**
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
    const cfs_path *p, const cfs_path *existing_p, cfs_error_code *ec);
/** \brief 162. Recursively create directory nodes */
/**
 * \brief Recursively creates a directory and any missing parent directories.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directories(const cfs_path *p,
                                                       cfs_error_code *ec);

/**
 * @brief Performs the cfs_create_hard_link filesystem operation.
 *
 * @param target Argument representing the target resource.
 * @param new_link Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_hard_link(const cfs_path *target,
                                                     const cfs_path *new_link,
                                                     cfs_error_code *ec);
/**
 * @brief Performs the cfs_create_symlink filesystem operation.
 *
 * @param target Argument representing the target resource.
 * @param link Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_symlink(const cfs_path *target,
                                                   const cfs_path *link,
                                                   cfs_error_code *ec);
/**
 * @brief Performs the cfs_create_directory_symlink filesystem operation.
 *
 * @param target Argument representing the target resource.
 * @param new_link Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory_symlink(
    const cfs_path *target, const cfs_path *new_link, cfs_error_code *ec);

/* Copy file options mirroring std::filesystem::copy_options */

/**
 * @brief Copies a single file from a source path to a destination path.
 *
 * @param from The source path pointing to the file to copy.
 * @param to The destination path for the copied file.
 * @param options Copy behavior flags mapping to `cfs_copy_options`.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_copy_file(const cfs_path *from,
                                              const cfs_path *to,
                                              cfs_copy_options options,
                                              cfs_error_code *ec);
/* Phase 18: Filesystem Operations - Modification */

/**
 * @brief Deletes a specific file or empty directory node.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove(const cfs_path *p,
                                           cfs_error_code *ec);
/**
 * @brief Recursively deletes a directory node and all of its nested contents.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param out Pointer to store the result of the remove_all operation.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove_all(const cfs_path *p,
                                               cfs_size_t *out,
                                               cfs_error_code *ec);

/**
 * @brief Performs the cfs_rename filesystem operation.
 *
 * @param old_p Argument representing the target resource.
 * @param new_p Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rename(const cfs_path *old_p,
                                           const cfs_path *new_p,
                                           cfs_error_code *ec);

/**
 * @brief Performs the cfs_resize_file filesystem operation.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param size Argument representing the target resource.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_resize_file(const cfs_path *p,
                                                cfs_uintmax_t size,
                                                cfs_error_code *ec);
/**
 * \brief Retrieves the size of a given file in bytes.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the file_size operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_file_size(const cfs_path *p,
                                              cfs_uintmax_t *out,
                                              cfs_error_code *ec);

/* 176. Space Information */
/**
 * \brief Data structure for cfs_space_info.
 */
typedef struct cfs_space_info {
  /** \brief Total allocated byte capacity of the string buffer. */
  cfs_uintmax_t capacity;
  /** \brief Represents the free enumerator or field data. */
  cfs_uintmax_t free;
  /** \brief Represents the available enumerator or field data. */
  cfs_uintmax_t available;
} cfs_space_info;
/**
 * \brief Performs the cfs_space filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the space operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_space(const cfs_path *p,
                                          cfs_space_info *out,
                                          cfs_error_code *ec);

/**
 * \brief Performs the cfs_last_write_time filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the last_write_time operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_last_write_time(const cfs_path *p,
                                                    cfs_file_time_type *out,
                                                    cfs_error_code *ec);
/**
 * \brief Updates the last modification timestamp of a filesystem node.
 *
 * \param p Pointer to the target `cfs_path` object.
 * \param new_time New modification timestamp in system epoch seconds.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_last_write_time_set(
    const cfs_path *p, cfs_file_time_type new_time, cfs_error_code *ec);

/** \brief 17X. Permissions and Links */
/**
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
                                                cfs_error_code *ec);
/**
 * \brief Performs the cfs_hard_link_count filesystem operation.
 *
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param out Pointer to store the result of the hard_link_count operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_hard_link_count(const cfs_path *p,
                                                    cfs_uintmax_t *out,
                                                    cfs_error_code *ec);
/**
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
                                               cfs_error_code *ec);

/** \brief 178-179. Environment paths */
/**
 * \brief Performs the cfs_current_path filesystem operation.
 *
 * \param out Pointer to store the result of the current_path operation.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_current_path(cfs_path *out,
                                                 cfs_error_code *ec);
/**
 * @brief Performs the cfs_current_path_set filesystem operation.
 *
 * @param p Pointer to the `cfs_path` object to evaluate or modify.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_current_path_set(const cfs_path *p,
                                                     cfs_error_code *ec);
/**
 * @brief Performs the cfs_temp_directory_path filesystem operation.
 *
 * @param out Pointer to store the result of the temp_directory_path operation.
 * @param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_temp_directory_path(cfs_path *out,
                                                        cfs_error_code *ec);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_FS_H */
