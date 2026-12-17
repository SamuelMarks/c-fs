/**
 * \file cfs_internal.h
 * \brief Internal shared types, OS includes, fault-injection hooks, and
 * cross-module helpers.
 */
#ifndef CFS_INTERNAL_H
#define CFS_INTERNAL_H

/* clang-format off */
#if !defined(_XOPEN_SOURCE) && !defined(_WIN32)
/** @brief Enables POSIX.1-2004 interfaces on non-Windows platforms. */
#define _XOPEN_SOURCE 600
#endif
#ifndef CFS_BUILDING_LIBRARY
/** @brief Prevents recursive amalgamation inclusion inside compiled library units. */
#define CFS_BUILDING_LIBRARY 1
#endif

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wchar.h>
#if defined(_WIN32) || defined(_WIN64)
#ifndef WIN32_LEAN_AND_MEAN
/** @brief Excludes rarely-used APIs from Win32 headers. */
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <io.h>
#include <direct.h>
#elif (defined(__WATCOMC__) && defined(__DOS__)) || defined(__MSDOS__) || \
    defined(_MSDOS) || defined(__DOS__) || defined(CFS_OS_DOS)
#include <direct.h>
#include <dos.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/types.h>
#include <sys/utime.h>
#else
#include <dirent.h>
#if defined(CFS_MULTITHREADED)
#include <pthread.h>
#endif
#if !defined(__EMSCRIPTEN__)
#include <spawn.h>
#include <sys/wait.h>
#endif
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <utime.h>
#endif

#include "cfs/cfs.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if defined(CFS_AMALGAMATION_BUILD)
/** @brief Internal linkage specifier (`static` when amalgamated into one TU).
 */
#define CFS_INTERNAL static
#else
/** @brief Internal linkage specifier across library translation units. */
#define CFS_INTERNAL
#endif

#if defined(CFS_ENABLE_FAULT_INJECTION)
/** @brief Countdown flag to simulate `malloc` failure. */
extern CFS_API int g_cfs_malloc_fail;
/** @brief Countdown flag to simulate `realloc` failure. */
extern CFS_API int g_cfs_realloc_fail;
/** @brief Countdown flag to simulate `calloc` failure. */
extern CFS_API int g_cfs_calloc_fail;
/** @brief Flag to simulate `getcwd` failure. */
extern CFS_API int g_cfs_getcwd_fail;
/** @brief Flag to simulate `readlink` failure. */
extern CFS_API int g_cfs_readlink_fail;
/** @brief Flag to simulate `pthread_create` failure. */
extern CFS_API int g_cfs_pthread_create_fail;
/** @brief Flag to simulate `pipe` failure. */
extern CFS_API int g_cfs_pipe_fail;
/** @brief Countdown flag to simulate `read`/`write` failure. */
extern CFS_API int g_cfs_rw_fail;
/** @brief Flag to simulate `posix_spawn` failure. */
extern CFS_API int g_cfs_spawn_fail;
/** @brief Flag to simulate `waitpid` failure. */
extern CFS_API int g_cfs_waitpid_fail;
/** @brief Flag to simulate `fwrite` failure. */
extern CFS_API int g_cfs_fwrite_fail;
/** @brief Flag to simulate `ferror` failure. */
extern CFS_API int g_cfs_ferror_fail;
/** @brief Countdown flag to simulate `fclose` failure. */
extern CFS_API int g_cfs_fclose_fail;

/** \brief Internal fault-injecting `malloc` macro. */
#define malloc(s)                                                              \
  ((g_cfs_malloc_fail > 0 && --g_cfs_malloc_fail == 0) ? NULL : malloc(s))
/** \brief Internal fault-injecting `realloc` macro. */
#define realloc(p, s)                                                          \
  ((g_cfs_realloc_fail > 0 && --g_cfs_realloc_fail == 0) ? NULL : realloc(p, s))
/** \brief Internal fault-injecting `calloc` macro. */
#define calloc(n, s)                                                           \
  ((g_cfs_calloc_fail > 0 && --g_cfs_calloc_fail == 0) ? NULL : calloc(n, s))
/** \brief Internal fault-injecting `getcwd` macro. */
#define getcwd(b, s) (g_cfs_getcwd_fail ? NULL : getcwd(b, s))
#if !defined(_WIN32) && !defined(_WIN64) && !defined(__DOS__) &&               \
    !defined(__MSDOS__) && !defined(_MSDOS)
/** \brief Internal fault-injecting `readlink` macro. */
#define readlink(p, b, s) (g_cfs_readlink_fail ? -1 : readlink(p, b, s))
/** @brief Internal fault-injecting `pipe` macro. */
#define pipe(f) (g_cfs_pipe_fail ? -1 : pipe(f))
/** @brief Internal fault-injecting `write` macro. */
#define write(fd, b, n)                                                        \
  ((g_cfs_rw_fail > 0 && --g_cfs_rw_fail == 0) ? (ssize_t) - 1                 \
                                               : write((fd), (b), (n)))
/** @brief Internal fault-injecting `read` macro. */
#define read(fd, b, n)                                                         \
  ((g_cfs_rw_fail > 0 && --g_cfs_rw_fail == 0) ? (ssize_t) - 1                 \
                                               : read((fd), (b), (n)))
/** @brief Internal fault-injecting `fwrite` macro. */
#define fwrite(p, s, n, f)                                                     \
  (g_cfs_fwrite_fail ? (size_t)0 : fwrite((p), (s), (n), (f)))
#ifdef ferror
#undef ferror
#endif
/** @brief Internal fault-injecting `ferror` macro. */
#define ferror(f) (g_cfs_ferror_fail ? 1 : ferror(f))
#if !defined(__EMSCRIPTEN__)
/** @brief Internal fault-injecting `posix_spawn` macro. */
#define posix_spawn(p, path, fa, sa, av, ev)                                   \
  (g_cfs_spawn_fail ? 2 : posix_spawn((p), (path), (fa), (sa), (av), (ev)))
/** @brief Internal fault-injecting `waitpid` macro. */
#define waitpid(p, st, o)                                                      \
  (g_cfs_waitpid_fail ? (pid_t) - 1 : waitpid((p), (st), (o)))
#endif
#if defined(CFS_MULTITHREADED)
/** @brief Internal fault-injecting `pthread_create` macro. */
#define pthread_create(t, a, f, arg)                                           \
  (g_cfs_pthread_create_fail ? 11 : pthread_create((t), (a), (f), (arg)))
#endif
#endif
#if defined(_WIN32) || defined(_WIN64)
/** \brief Internal fault-injecting `_getcwd` macro. */
#define _getcwd(b, s) (g_cfs_getcwd_fail ? NULL : _getcwd(b, s))
#endif
#endif /* CFS_ENABLE_FAULT_INJECTION */

#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
/** \brief Internal raw string length helper matching cfs_char_t. */
#define CFS_RAW_STRLEN wcslen
/** \brief Internal raw string comparison helper matching cfs_char_t. */
#define CFS_RAW_STRCMP wcscmp
/** \brief Internal bounded raw string comparison helper matching cfs_char_t. */
#define CFS_RAW_STRNCMP wcsncmp
#else
/** \brief Internal raw string length helper matching cfs_char_t. */
#define CFS_RAW_STRLEN strlen
/** \brief Internal raw string comparison helper matching cfs_char_t. */
#define CFS_RAW_STRCMP strcmp
/** \brief Internal bounded raw string comparison helper matching cfs_char_t. */
#define CFS_RAW_STRNCMP strncmp
#endif

/** @brief Internal representation of a non-recursive directory iterator. */
struct cfs_directory_iterator {
#if defined(CFS_OS_WINDOWS)
  /** @brief Win32 search handle. */
  HANDLE find_handle;
#if defined(CFS_UNICODE)
  /** @brief Wide Win32 find data buffer. */
  WIN32_FIND_DATAW find_data;
#else
  /** @brief Narrow Win32 find data buffer. */
  WIN32_FIND_DATAA find_data;
#endif
  /** @brief Non-zero before advancing past the initial FindFirstFile entry. */
  cfs_bool first;
#else
  /** @brief POSIX `DIR` stream pointer. */
  DIR *dirp;
#endif
  /** @brief Base directory path prefix for yielded entries. */
  cfs_path base_dir;
  /** @brief Cached current directory entry. */
  cfs_directory_entry current;
  /** @brief Options controlling permission-denied handling. */
  cfs_directory_options options;
  /** @brief Non-zero once iteration reaches the end of the directory. */
  cfs_bool is_end;
};

/** @brief Internal representation of a recursive directory iterator. */
struct cfs_recursive_directory_iterator {
  /** @brief Dynamically allocated stack of open directory iterators. */
  cfs_directory_iterator **frames;
  /** @brief Number of open directory frames on `frames`. */
  cfs_size_t depth;
  /** @brief Allocated slot capacity of `frames`. */
  cfs_size_t capacity;
  /** @brief Traversal options (`follow_directory_symlink`,
   * `skip_permission_denied`). */
  cfs_directory_options options;
  /** @brief Non-zero when descent into the active directory entry is allowed.
   */
  cfs_bool recursion_pending;
  /** @brief Non-zero after yielding an entry from the top frame. */
  cfs_bool has_yielded;
};

/** @brief Internal representation of an asynchronous directory iterator handle.
 */
struct cfs_directory_iterator_async {
  /** @brief Underlying synchronous directory iterator. */
  cfs_directory_iterator *itr;
};

/**
 * \brief The primary execution context handling thread pools, message passing,
 * and work queues.
 */
struct cfs_runtime_t {
  /** \brief Represents the config enumerator or field data. */
  cfs_runtime_config config;
  /** \brief Represents the work_queue enumerator or field data. */
  cfs_queue_t *work_queue;
  /** \brief Represents the completion_queue enumerator or field data. */
  cfs_queue_t *completion_queue;
  /** \brief Represents the thread_pool enumerator or field data. */
  cfs_thread_pool_t *thread_pool;
  /** \brief Message pipe channel used in `cfs_modality_message_passing`. */
  cfs_message_pipe *ipc_pipe;
  /** \brief Cooperative green-thread scheduler for `cfs_modality_greenthread`.
   */
  cfs_greenthread_scheduler *gt_sched;
  /** \brief Non-zero when a sandbox policy is active on this runtime. */
  cfs_bool has_sandbox;
  /** \brief Canonicalized sandbox confinement root path. */
  cfs_path sandbox_root;
  /** \brief Non-zero to disallow operating on symbolic links. */
  cfs_bool sandbox_restrict_symlinks;
  /** \brief Non-zero to disallow mutating filesystem operations. */
  cfs_bool sandbox_read_only;
};

#if defined(CFS_OS_WINDOWS)
/**
 * \brief Data structure for cfs_mutex_t.
 */
struct cfs_mutex_t {
  /** \brief Win32 critical section object. */
  CRITICAL_SECTION cs;
};
/**
 * \brief Data structure for cfs_thread_t.
 */
struct cfs_thread_t {
  /** \brief Win32 thread handle. */
  HANDLE h;
};
#if defined(_MSC_VER) && _MSC_VER < 1500
/**
 * \brief Data structure for cfs_cond_t (Windows XP / MSVC 2005 fallback).
 */
struct cfs_cond_t {
  /** \brief Win32 auto-reset event handle. */
  HANDLE event;
};
#else
/**
 * \brief Data structure for cfs_cond_t.
 */
struct cfs_cond_t {
  /** \brief Win32 condition variable. */
  CONDITION_VARIABLE cv;
};
#endif
#elif defined(CFS_OS_DOS) || !defined(CFS_MULTITHREADED)
/**
 * \brief Data structure for cfs_mutex_t in single-threaded builds.
 */
struct cfs_mutex_t {
  /** \brief Placeholder field for C89 struct non-emptiness. */
  int dummy;
};
/**
 * \brief Data structure for cfs_cond_t in single-threaded builds.
 */
struct cfs_cond_t {
  /** \brief Placeholder field for C89 struct non-emptiness. */
  int dummy;
};
/**
 * \brief Data structure for cfs_thread_t in single-threaded builds.
 */
struct cfs_thread_t {
  /** \brief Placeholder field for C89 struct non-emptiness. */
  int dummy;
};
#else
/**
 * \brief Data structure for cfs_mutex_t on POSIX pthreads.
 */
struct cfs_mutex_t {
  /** \brief Underlying POSIX mutex. */
  pthread_mutex_t m;
};
/**
 * \brief Data structure for cfs_cond_t on POSIX pthreads.
 */
struct cfs_cond_t {
  /** \brief Underlying POSIX condition variable. */
  pthread_cond_t c;
};
/**
 * \brief Data structure for cfs_thread_t on POSIX pthreads.
 */
struct cfs_thread_t {
  /** \brief Underlying POSIX thread identifier. */
  pthread_t t;
};
#endif

/**
 * \brief Populates `ec` with `rc` when an operation fails without having
 * already recorded an OS-level error code.
 *
 * \param ec Optional output error code structure.
 * \param rc Result status code being returned.
 */
CFS_INTERNAL void cfs_propagate_error(cfs_error_code *ec, cfs_errc rc);

/**
 * \brief Destroys a partially populated output `cfs_path` when `rc` indicates
 * failure.
 *
 * \param out Output path to scrub on error.
 * \param rc Result status code being returned.
 */
CFS_INTERNAL void cfs_cleanup_out_path(cfs_path *out, cfs_errc rc);

/**
 * \brief Maps a raw OS error value (`errno` or Win32 `GetLastError()`) to a
 * standardized `cfs_errc` enumerator.
 *
 * \param os_error Raw OS error integer.
 * \return Mapped `cfs_errc` value.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_map_os_error(int os_error);

/**
 * \brief Captures the most recent thread-local OS error, populates `ec`, and
 * returns the corresponding `cfs_errc` code.
 *
 * \param ec Optional output `cfs_error_code` pointer.
 * \return Non-zero `cfs_errc` status code.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_record_last_error(cfs_error_code *ec);

/**
 * \brief Computes the character length of `p`'s root-name prefix.
 *
 * \param p Path structure to inspect.
 * \param out_len Pointer receiving the root-name character count.
 */
CFS_INTERNAL void cfs_get_root_name_len(const cfs_path *p, cfs_size_t *out_len);

/**
 * \brief Computes the character length of `p`'s root-directory separator run.
 *
 * \param p Path structure to inspect.
 * \param root_name_len Previously computed root-name character count.
 * \param out_len Pointer receiving the root-directory character count.
 */
CFS_INTERNAL void cfs_get_root_dir_len(const cfs_path *p,
                                       cfs_size_t root_name_len,
                                       cfs_size_t *out_len);

/**
 * \brief Checks whether a character is a forward or backward path separator.
 *
 * \param c Character to test.
 * \param out Pointer to store the boolean result.
 */
CFS_INTERNAL void cfs_is_separator(cfs_char_t c, cfs_bool *out);

/**
 * \brief Initializes a component iterator over a non-NULL `cfs_path` without
 * redundant NULL-output validation.
 *
 * \param p Path to iterate (may be NULL or empty).
 * \param out_it Non-NULL iterator structure to initialize.
 */
CFS_INTERNAL void cfs_path_itr_init_unchecked(const cfs_path *p,
                                              cfs_path_iterator *out_it);

/**
 * \brief Advances a `cfs_path_iterator` assuming all pointer arguments have
 * already been validated as non-NULL.
 *
 * \param it Non-NULL active path iterator.
 * \param out_elem Non-NULL output element slice.
 * \param out_has_elem Non-NULL boolean receiving `cfs_true` if an element was
 * produced.
 */
CFS_INTERNAL void cfs_path_itr_next_unchecked(cfs_path_iterator *it,
                                              cfs_path_element *out_elem,
                                              cfs_bool *out_has_elem);

/**
 * \brief Ensures `p` has capacity for at least `new_cap` characters.
 *
 * \param p Pointer to the `cfs_path` object to grow.
 * \param new_cap Minimum required character capacity including NUL terminator.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_path_reserve(cfs_path *p,
                                                      cfs_size_t new_cap);

/**
 * \brief Allocates and copies an `n`-character slice into a freshly initialized
 * `cfs_path` via `cfs_calloc`.
 *
 * \param out Freshly initialized output path.
 * \param src Source character slice.
 * \param n Positive number of characters to copy.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on allocation failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc
cfs_path_assign_slice(cfs_path *out, const cfs_char_t *src, cfs_size_t n);

#if (defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)) || defined(CFS_OS_DOS)
/**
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
                                                       cfs_size_t n);
#endif

/**
 * \brief Appends a bounded character slice as a path component onto `p`.
 *
 * \param p Destination path to modify.
 * \param src Source character slice.
 * \param len Number of characters in `src`.
 * \return 0 on success, or `cfs_errc_not_enough_memory` on allocation failure.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc cfs_path_append_n(cfs_path *p,
                                                       const cfs_char_t *src,
                                                       cfs_size_t len);

#if defined(CFS_OS_DOS)
/**
 * \brief Queries status, byte size, and modification time on
 * MS-DOS 1.25/2.0/4.0.
 *
 * \param path Narrow DOS path string to inspect.
 * \param out_status Optional status structure to populate.
 * \param out_size Optional file size output pointer.
 * \param out_mtime Optional modification timestamp output pointer.
 * \return `cfs_errc_success` if the node exists on disk, otherwise a non-zero
 * `cfs_errc`.
 */
CFS_INTERNAL CFS_NO_DISCARD cfs_errc
cfs_dos_stat_info(const char *path, cfs_file_status *out_status,
                  cfs_uintmax_t *out_size, cfs_file_time_type *out_mtime);
#endif

/**
 * \brief Translates raw POSIX/CRT `st_mode` bits into a `cfs_file_status`
 * structure assuming `out` is non-NULL.
 *
 * \param raw_mode Raw mode integer from `stat`/`lstat`.
 * \param out Non-NULL status structure to populate.
 */
CFS_INTERNAL void cfs_status_from_mode_unchecked(unsigned int raw_mode,
                                                 cfs_file_status *out);

/**
 * \brief Checks whether two paths resolve to the exact same underlying
 * filesystem object without modifying caller error state.
 *
 * \param p1 First path to inspect.
 * \param p2 Second path to inspect.
 * \param out_same Non-NULL pointer set to `cfs_true` if equivalent, else
 * `cfs_false`.
 */
CFS_INTERNAL void cfs_query_equivalent(const cfs_path *p1, const cfs_path *p2,
                                       cfs_bool *out_same);

/**
 * \brief Queries node type, permissions, size, and modification timestamp for a
 * validated path.
 *
 * \param p Validated non-empty path to inspect.
 * \param out Optional pointer to receive `cfs_file_status`.
 * \param out_size Optional pointer to receive file size in bytes.
 * \param out_mtime Optional pointer to receive modification time.
 * \param out_ok Set to `cfs_true` if the node exists, else `cfs_false`.
 */
CFS_INTERNAL void cfs_query_status(const cfs_path *p, cfs_file_status *out,
                                   cfs_uintmax_t *out_size,
                                   cfs_file_time_type *out_mtime,
                                   cfs_bool *out_ok);

/**
 * \brief Releases all internal allocations owned by a `cfs_request_t` instance.
 *
 * \param req Pointer to the request object to destroy.
 */
CFS_INTERNAL void cfs_request_destroy_internal(cfs_request_t *req);

/**
 * \brief Initializes a cross-platform mutex instance.
 *
 * \param m Non-NULL mutex structure to initialize.
 */
CFS_INTERNAL void cfs_mutex_init(cfs_mutex_t *m);

/**
 * \brief Destroys a cross-platform mutex instance.
 *
 * \param m Non-NULL mutex structure to destroy.
 */
CFS_INTERNAL void cfs_mutex_destroy(cfs_mutex_t *m);

/**
 * \brief Acquires exclusive ownership of a cross-platform mutex.
 *
 * \param m Non-NULL mutex structure to lock.
 */
CFS_INTERNAL void cfs_mutex_lock(cfs_mutex_t *m);

/**
 * \brief Releases exclusive ownership of a cross-platform mutex.
 *
 * \param m Non-NULL mutex structure to unlock.
 */
CFS_INTERNAL void cfs_mutex_unlock(cfs_mutex_t *m);

/**
 * \brief Initializes a cross-platform condition variable.
 *
 * \param c Non-NULL condition variable structure to initialize.
 */
CFS_INTERNAL void cfs_cond_init(cfs_cond_t *c);

/**
 * \brief Destroys a cross-platform condition variable.
 *
 * \param c Non-NULL condition variable structure to destroy.
 */
CFS_INTERNAL void cfs_cond_destroy(cfs_cond_t *c);

/**
 * \brief Atomically unlocks `m` and waits on condition variable `c`.
 *
 * \param c Non-NULL condition variable to wait on.
 * \param m Non-NULL locked mutex associated with `c`.
 */
CFS_INTERNAL void cfs_cond_wait(cfs_cond_t *c, cfs_mutex_t *m);

/**
 * \brief Wakes at least one thread waiting on condition variable `c`.
 *
 * \param c Non-NULL condition variable to signal.
 */
CFS_INTERNAL void cfs_cond_signal(cfs_cond_t *c);

/**
 * \brief Wakes all threads waiting on condition variable `c`.
 *
 * \param c Non-NULL condition variable to broadcast.
 */
CFS_INTERNAL void cfs_cond_broadcast(cfs_cond_t *c);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_INTERNAL_H */
