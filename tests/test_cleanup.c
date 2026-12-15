/**
 * \file test_cleanup.c
 * \brief Dedicated regression suite for `cleanup:` label teardown paths, stream
 * read/flush failures, recursive descent error recovery, OOM `ec` propagation,
 * and NULL-buffer guards.
 */
/* clang-format off */
#if !defined(_XOPEN_SOURCE) && !defined(_WIN32)
/** @brief Enables POSIX.1-2004 interfaces on non-Windows platforms. */
#define _XOPEN_SOURCE 600
#endif
#if !defined(__STDC_WANT_LIB_EXT1__)
/** @brief Requests Annex K safe C library bounds-checking interfaces. */
#define __STDC_WANT_LIB_EXT1__ 1
#endif
#include "cfs/cfs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "greatest.h"

#if defined(CFS_OS_DOS)
#include <dos.h>
#endif
/* clang-format on */

/** @brief Countdown flag to simulate `cfs_malloc` failure in tests. */
CFS_API extern int g_cfs_malloc_fail;
/** @brief Countdown flag to simulate `cfs_realloc` failure in tests. */
CFS_API extern int g_cfs_realloc_fail;
/** @brief Flag to simulate `ferror` failure in tests. */
CFS_API extern int g_cfs_ferror_fail;
/** @brief Flag to simulate `fclose` failure in tests. */
CFS_API extern int g_cfs_fclose_fail;

/**
 * \brief Creates or overwrites a binary file with `body` bytes for test setup.
 * \param name File path string.
 * \param body Null-terminated byte string to write.
 * \return `cfs_errc_success` on success, or `cfs_errc_io_error` on failure.
 */
static CFS_NO_DISCARD cfs_errc test_write_file(const char *name,
                                               const char *body) {
  FILE *fp = NULL;
  size_t len;
  size_t written;
  if (!name || !body)
    return cfs_errc_invalid_argument;
  len = strlen(body);
#if defined(_MSC_VER)
  if (fopen_s(&fp, name, "wb") != 0)
    fp = NULL;
#else
  fp = fopen(name, "wb");
#endif
  if (!fp)
    return cfs_errc_io_error;
  written = fwrite(body, 1, len, fp);
  if (fclose(fp) != 0 || written != len)
    return cfs_errc_io_error;
  return cfs_errc_success;
}

/**
 * \brief Removes a test file or empty directory if present, tolerating absent
 * or read-only cleanup targets while percolating unexpected errors.
 * \param p Path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
static CFS_NO_DISCARD cfs_errc test_cleanup_path(const cfs_path *p) {
  cfs_errc rc = cfs_remove(p, NULL);
  if (rc == cfs_errc_no_such_file_or_directory ||
      rc == cfs_errc_permission_denied ||
      rc == cfs_errc_operation_not_supported) {
    return cfs_errc_success;
  }
  return rc;
}

/**
 * \brief Recursively removes a test directory tree if present, tolerating
 * absent or unsupported DOS 1.25 targets while percolating unexpected errors.
 * \param p Root path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
static CFS_NO_DISCARD cfs_errc test_cleanup_all(const cfs_path *p) {
  cfs_errc rc = cfs_remove_all(p, NULL, NULL);
  if (rc == cfs_errc_no_such_file_or_directory ||
      rc == cfs_errc_permission_denied ||
      rc == cfs_errc_operation_not_supported) {
    return cfs_errc_success;
  }
  return rc;
}

/**
 * \brief Regression tests for `cleanup:` label teardown paths, stream
 * flush/read errors, recursive iterator descent recovery, OOM `ec` propagation,
 * and NULL-buffer preconditions.
 * \return The test result.
 */
TEST cleanup_label_regressions(void) {
  cfs_error_code ec;
  cfs_path empty_null = {0};
  cfs_path empty_str = {0};
  cfs_path out_p = {0};
  cfs_path rel_p = {0};
  cfs_path base_p = {0};
  cfs_space_info spc_out;
  cfs_file_time_type ft_out;

  cfs_path_init(&empty_null);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&empty_str, CFS_STR("")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&rel_p, CFS_STR("rel_item")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&base_p, CFS_STR(".")));

  /* Precondition / NULL-buffer checks across short-circuit sub-branches */
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_read_symlink(&empty_null, &out_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_read_symlink(&empty_str, &out_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_absolute(&empty_null, &out_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);

  ASSERT_EQ(cfs_errc_no_such_file_or_directory,
            cfs_canonical(&empty_null, &out_p, &ec));
  ASSERT_EQ(cfs_errc_no_such_file_or_directory, ec.errc);
  ASSERT_EQ(cfs_errc_no_such_file_or_directory,
            cfs_canonical(&empty_str, &out_p, &ec));
  ASSERT_EQ(cfs_errc_no_such_file_or_directory, ec.errc);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_symlink(NULL, &rel_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_symlink(&rel_p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_symlink(&empty_null, &rel_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_symlink(&rel_p, &empty_null, &ec));

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_space(&empty_null, &spc_out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_last_write_time(&empty_null, &ft_out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);

  /* cfs_path_lexically_normal reserve OOM after comps calloc succeeds */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_path_lexically_normal(&rel_p, &out_p));
  g_cfs_malloc_fail = 0;
  ASSERT(out_p.str == NULL);

  /* OOM ec propagation & ec == NULL branches across path query helpers */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_current_path(&out_p, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
  ASSERT(out_p.str == NULL);
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_current_path(&out_p, NULL));
  g_cfs_malloc_fail = 0;
  ASSERT(out_p.str == NULL);

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_absolute(&rel_p, &out_p, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
  ASSERT(out_p.str == NULL);

  {
    cfs_path canon_p = {0};
    ASSERT_EQ(cfs_errc_success, test_write_file("tclncan.txt", "x"));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&canon_p, CFS_STR("tclncan.txt")));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_canonical(&canon_p, &out_p, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    ASSERT(out_p.str == NULL);
    /* Verify reusing an already-allocated out_p does not leak */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&out_p, CFS_STR("preexisting_out")));
    ASSERT_EQ(cfs_errc_success, cfs_canonical(&canon_p, &out_p, &ec));
    cfs_path_destroy(&out_p);
    cfs_path_init(&out_p);
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&canon_p));
    cfs_path_destroy(&canon_p);
  }

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_weakly_canonical(&rel_p, &out_p, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
  ASSERT(out_p.str == NULL);

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_proximate(&rel_p, &base_p, &out_p, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
  ASSERT(out_p.str == NULL);

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_relative(&rel_p, &base_p, &out_p, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
  ASSERT(out_p.str == NULL);

  /* Recursive directory iterator descent failure cleanup & recovery */
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    cfs_path p_rroot = {0};
    cfs_path p_rsub2 = {0};
    cfs_recursive_directory_iterator *rit = NULL;
    const cfs_directory_entry *rent = NULL;
    int steps = 0;
    int dirs_seen = 0;

    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_rroot, CFS_STR("tclnrdir")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_rsub2, CFS_STR("tclnrdir/sub1/sub2")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_rroot));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&p_rsub2, &ec));
    ASSERT_EQ(cfs_errc_success,
              test_write_file("tclnrdir/sub1/sub2/f.txt", "leaf"));
    ASSERT_EQ(cfs_errc_success, test_write_file("tclnrdir/top.txt", "top"));

    /* Case A: OOM during child_it init when descending into sub1, followed
     * by recovery on next call (advances without infinite loop) */
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_rroot, &rit, &ec));
    steps = 0;
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &rent, &ec));
      ASSERT(rent != NULL);
      steps++;
      ASSERT(steps < 10);
      if (rent->symlink_status.type == cfs_file_type_directory) {
        break;
      }
    }
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_rec_dir_itr_next(rit, &rent, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT(rent == NULL);
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    /* Subsequent calls advance past failed sub1 to end of iteration */
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &rent, &ec));
      steps++;
      ASSERT(steps < 10);
      if (!rent) {
        break;
      }
    }
    cfs_rec_dir_itr_close(rit);
    rit = NULL;

    /* Case B: OOM during frames stack realloc at depth 2 -> 3 (sub2, 2nd dir),
     * verifying child_it is closed without leaking and recovery works */
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_rroot, &rit, &ec));
    steps = 0;
    dirs_seen = 0;
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &rent, &ec));
      ASSERT(rent != NULL);
      steps++;
      ASSERT(steps < 10);
      if (rent->symlink_status.type == cfs_file_type_directory) {
        dirs_seen++;
        if (dirs_seen == 2) {
          break;
        }
      }
    }
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_rec_dir_itr_next(rit, &rent, &ec));
    g_cfs_realloc_fail = 0;
    ASSERT(rent == NULL);
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &rent, &ec));
      steps++;
      ASSERT(steps < 10);
      if (!rent) {
        break;
      }
    }
    cfs_rec_dir_itr_close(rit);

    /* Also verify cfs_copy directory iterator init OOM cleanup */
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_rsub2, CFS_STR("tclnrcpy")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_rsub2));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_copy(&p_rroot, &p_rsub2, cfs_copy_options_recursive, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_rsub2));

    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_rroot));
    cfs_path_destroy(&p_rsub2);
    cfs_path_destroy(&p_rroot);
  }

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  {
    cfs_path p_fsrc = {0};
    cfs_path p_fdst = {0};
    cfs_path p_sym = {0};
    cfs_path p_abs_in = {0};
    cfs_path tmp_out = {0};
    cfs_bool dst_ex = cfs_true;
    const char *old_td = getenv("TMPDIR");
    char saved_td[256];
    int had_td = 0;

    ASSERT_EQ(cfs_errc_success,
              test_write_file("tcfstream_src.txt", "stream_data"));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_fsrc, CFS_STR("tcfstream_src.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_fdst, CFS_STR("tcfstream_dst.txt")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_fdst));

    /* cfs_copy_file ferror failure unlinks partial destination & closes */
    g_cfs_ferror_fail = 1;
    ASSERT_EQ(cfs_errc_io_error,
              cfs_copy_file(&p_fsrc, &p_fdst, cfs_copy_options_none, &ec));
    g_cfs_ferror_fail = 0;
    ASSERT_EQ(cfs_errc_io_error, ec.errc);
    ASSERT_EQ(cfs_errc_success, cfs_exists_path(&p_fdst, &dst_ex, &ec));
    ASSERT_EQ(cfs_false, dst_ex);

    /* cfs_copy_file fclose(out_f) failure unlinks destination & sets ec */
    g_cfs_fclose_fail = 1;
    ASSERT_EQ(cfs_errc_io_error,
              cfs_copy_file(&p_fsrc, &p_fdst, cfs_copy_options_none, &ec));
    g_cfs_fclose_fail = 0;
    ASSERT_EQ(cfs_errc_io_error, ec.errc);
    ASSERT_EQ(cfs_errc_success, cfs_exists_path(&p_fdst, &dst_ex, &ec));
    ASSERT_EQ(cfs_false, dst_ex);

    /* cfs_copy_symlink with NULL destination cleans up temp target path */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_sym, CFS_STR("tcfstream.sym")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_sym));
    ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_fsrc, &p_sym, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_copy_symlink(&p_sym, NULL, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);

    /* cfs_read_symlink OOM sets ec */
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_read_symlink(&p_sym, &out_p, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    ASSERT(out_p.str == NULL);

    /* cfs_absolute rooted path OOM sets ec and cleans out_p */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_abs_in, CFS_STR("/tmp/already_abs")));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_absolute(&p_abs_in, &out_p, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    ASSERT(out_p.str == NULL);

    /* cfs_temp_directory_path frees tmp_out.str on post-assign failure */
    if (old_td) {
      had_td = 1;
      strncpy(saved_td, old_td, sizeof(saved_td) - 1);
      saved_td[sizeof(saved_td) - 1] = '\0';
    }
    setenv("TMPDIR", "tcfstream_src.txt", 1);
    cfs_path_init(&tmp_out);
    ASSERT_EQ(cfs_errc_not_a_directory, cfs_temp_directory_path(&tmp_out, &ec));
    ASSERT_EQ(cfs_errc_not_a_directory, ec.errc);
    ASSERT(tmp_out.str == NULL);
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_temp_directory_path(&tmp_out, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
    ASSERT(tmp_out.str == NULL);
    if (had_td) {
      setenv("TMPDIR", saved_td, 1);
    } else {
      unsetenv("TMPDIR");
    }

    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_sym));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_fsrc));
    cfs_path_destroy(&p_abs_in);
    cfs_path_destroy(&p_sym);
    cfs_path_destroy(&p_fdst);
    cfs_path_destroy(&p_fsrc);
  }
#endif

  cfs_path_destroy(&out_p);
  cfs_path_destroy(&base_p);
  cfs_path_destroy(&rel_p);
  cfs_path_destroy(&empty_str);
  cfs_path_destroy(&empty_null);

  PASS();
}

/**
 * @brief Registers and runs cleanup-label regression tests.
 */
SUITE(cfs_cleanup_suite) { RUN_TEST(cleanup_label_regressions); }

/** @brief Instantiates greatest.h global test runner definitions. */
GREATEST_MAIN_DEFS();

/**
 * \brief Main entry point for the cleanup regression test suite.
 * \param argc Number of command-line arguments.
 * \param argv Array of command-line argument strings.
 * \return Exit status code.
 */
int main(int argc, char **argv) {
  GREATEST_MAIN_BEGIN();
  RUN_SUITE(cfs_cleanup_suite);
  GREATEST_MAIN_END();
}
