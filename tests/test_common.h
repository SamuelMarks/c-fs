/**
 * \file test_common.h
 * \brief Shared headers, fault-injection counters, helpers, and suite
 * declarations for c-fs unit tests.
 */
#ifndef CFS_TEST_COMMON_H
#define CFS_TEST_COMMON_H

#if !defined(_XOPEN_SOURCE) && !defined(_WIN32)
/** @brief Enables POSIX.1-2004 interfaces on non-Windows platforms. */
#define _XOPEN_SOURCE 600
#endif
#if !defined(__STDC_WANT_LIB_EXT1__)
/** @brief Requests Annex K safe C library bounds-checking interfaces. */
#define __STDC_WANT_LIB_EXT1__ 1
#endif

/* clang-format off */
#include "cfs/cfs.h"
#include "test_interop.h"
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "greatest.h"

#if defined(CFS_OS_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
/** @brief Excludes rarely-used APIs from Win32 headers. */
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#elif defined(CFS_OS_DOS)
#include <dos.h>
#include <sys/stat.h>
#else
#if defined(CFS_MULTITHREADED)
#include <pthread.h>
#endif
#if !defined(CFS_OS_EMSCRIPTEN)
#include <sys/wait.h>
#endif
#include <sys/stat.h>
#include <unistd.h>
#endif
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if defined(CFS_OS_WINDOWS)
/**
 * \brief Win32 Sleep forward declaration.
 * \param dwMilliseconds Sleep duration in milliseconds.
 */
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
#endif

/** @brief Countdown flag to simulate `cfs_malloc` failure in tests. */
CFS_API extern int g_cfs_malloc_fail;
/** @brief Countdown flag to simulate `cfs_realloc` failure in tests. */
CFS_API extern int g_cfs_realloc_fail;
/** @brief Countdown flag to simulate `cfs_calloc` failure in tests. */
CFS_API extern int g_cfs_calloc_fail;
/** @brief Flag to simulate `getcwd` failure in tests. */
CFS_API extern int g_cfs_getcwd_fail;
/** @brief Flag to simulate `readlink` failure in tests. */
CFS_API extern int g_cfs_readlink_fail;
/** @brief Flag to simulate `pthread_create` failure in tests. */
CFS_API extern int g_cfs_pthread_create_fail;
/** @brief Flag to simulate `pipe` failure in tests. */
CFS_API extern int g_cfs_pipe_fail;
/** @brief Countdown flag to simulate `read`/`write` failure in tests. */
CFS_API extern int g_cfs_rw_fail;
/** @brief Flag to simulate `posix_spawn` failure in tests. */
CFS_API extern int g_cfs_spawn_fail;
/** @brief Flag to simulate `waitpid` failure in tests. */
CFS_API extern int g_cfs_waitpid_fail;
/** @brief Flag to simulate `fwrite` failure in tests. */
CFS_API extern int g_cfs_fwrite_fail;

/** @brief Counter of completed asynchronous callbacks during tests. */
extern int test_completed_ops;
/** @brief Counter tracking OOM handler invocations during tests. */
extern int g_oom_handler_called;

/**
 * \brief Callback function for asynchronous tests.
 * \param req Pointer to the asynchronous request.
 * \param user_data Opaque pointer to user data.
 */
void async_callback(cfs_request_t *req, void *user_data);

/**
 * \brief Dummy greenthread function for testing.
 * \param arg Opaque pointer to thread arguments.
 */
void dummy_greenthread(void *arg);

/**
 * \brief Test OOM handler callback.
 */
void test_oom_handler_cb(void);

/**
 * \brief Dummy asynchronous callback for testing.
 * \param req Request pointer.
 * \param user_data User context pointer.
 */
void dummy_async_callback(cfs_request_t *req, void *user_data);

/**
 * \brief Helper to create a small text file for unit tests.
 * \param name Path string.
 * \param body Null-terminated content.
 * \return `cfs_errc_success` on success, or `cfs_errc_io_error` on failure.
 */
CFS_NO_DISCARD cfs_errc test_write_file(const char *name, const char *body);

/**
 * \brief Callback counting completed Phase 6 async requests.
 * \param req Completed request.
 * \param ud Pointer to `int` counter.
 */
void phase6_async_cb(cfs_request_t *req, void *ud);

/**
 * \brief Callback harvesting and closing `cfs_directory_iterator *` from
 * `cfs_dir_itr_init_async`.
 * \param req Completed request.
 * \param ud Pointer to `int` counter.
 */
void phase6_harvest_itr_cb(cfs_request_t *req, void *ud);

/**
 * \brief Removes a test file or empty directory if present, tolerating absent
 * or read-only cleanup targets while percolating unexpected errors.
 * \param p Path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
CFS_NO_DISCARD cfs_errc test_cleanup_path(const cfs_path *p);

/**
 * \brief Recursively removes a test directory tree if present, tolerating
 * absent or unsupported DOS 1.25 targets while percolating unexpected errors.
 * \param p Root path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
CFS_NO_DISCARD cfs_errc test_cleanup_all(const cfs_path *p);

/**
 * \brief Callback recording the completed request's `cfs_errc` into
 * `user_data`.
 * \param req Completed request pointer.
 * \param user_data Pointer to a `cfs_errc` variable receiving
 * `req->error.errc`.
 */
void record_req_errc_cb(cfs_request_t *req, void *user_data);

/**
 * \brief Green-thread test worker function incrementing a counter and yielding.
 * \param arg Pointer to `int` counter.
 */
void phase6_gt_worker(void *arg);

/**
 * \brief Sleeps for the specified number of milliseconds.
 * \param ms Duration in milliseconds.
 */
void test_sleep_ms(int ms);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS) &&                        \
    defined(CFS_MULTITHREADED)
/**
 * \brief Helper thread sleeping briefly before posting a named semaphore.
 * \param arg Pointer to `cfs_named_semaphore`.
 * \return NULL on success, non-NULL on error.
 */
void *phase6_sem_poster_thread(void *arg);
#endif

/** @brief Regression & cleanup audit test suite. */
SUITE_EXTERN(cfs_regression_suite);
/** @brief Directory iterator, async modalities, IPC, & sandbox test suite. */
SUITE_EXTERN(cfs_dir_async_suite);
/** @brief Filesystem branch coverage, std::filesystem parity, & Windows suite.
 */
SUITE_EXTERN(cfs_fs_parity_suite);
/** @brief OOM fault-injection, edge cases, interop, & branch coverage suite. */
SUITE_EXTERN(cfs_oom_edge_suite);
/** @brief Core path, string, error, query, & filesystem operations suite. */
SUITE_EXTERN(cfs_core_suite);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_TEST_COMMON_H */
