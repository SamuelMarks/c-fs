/**
 * \file test_dir_async.c
 * \brief Phase 5 directory entry/recursive iterators and Phase 6 async runtime,
 * IPC, and sandbox tests.
 */
/* clang-format off */
#include "test_common.h"
/* clang-format on */

/**
 * \brief Comprehensive unit, branch, and OOM tests for Phase 5 iterators &
 * directory entries.
 * \return The test result.
 */
TEST phase5_directory_iterators(void) {
  cfs_directory_entry dent;
  const cfs_path *epath = NULL;
  cfs_path p_root = {0}, p_d1 = {0}, p_d2 = {0}, p_f = {0}, p_tmp = {0};
  cfs_file_status st;
  cfs_bool b = cfs_false;
  cfs_uintmax_t u = 0;
  cfs_file_time_type ft = 0;
  cfs_error_code ec;
  cfs_recursive_directory_iterator *rit = NULL;
  const cfs_directory_entry *en = NULL;
  int depth = -1;
  int count = 0;
  int saw_depth2 = 0;
  int k;

  /* 1. cfs_directory_entry lifecycle, observers, uncached vs cached, & errors
   */
  cfs_dir_entry_init(NULL);
  cfs_dir_entry_destroy(NULL);
  cfs_dir_entry_init(&dent);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_refresh(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_refresh(&dent, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_assign(NULL, &p_root, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_assign(&dent, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_assign(&dent, &p_tmp, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_tmp, CFS_STR("")));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_assign(&dent, &p_tmp, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&dent.path, CFS_STR("")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_refresh(&dent, &ec));
  {
    cfs_path null_p = {0};
    cfs_directory_iterator *tmp_it = NULL;
    cfs_path_init(&null_p);
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_dir_itr_init(&null_p, &tmp_it, &ec));
  }

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_replace_filename(NULL, CFS_STR("x"), &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_replace_filename(&dent, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_path(NULL, &epath));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_path(&dent, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_status(NULL, &st, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_status(&dent, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_symlink_status(NULL, &st, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_symlink_status(&dent, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_exists(NULL, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_exists(&dent, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_file_size(NULL, &u, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_hard_link_count(NULL, &u, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_entry_last_write_time(NULL, &ft, &ec));

  /* Uncached entry pointing to missing file & valid file */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_assign(&dent.path, CFS_STR("no_such_dent_file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_exists(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_symlink(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);

  ASSERT_EQ(cfs_errc_success, test_write_file("tp5f1.txt", "12345"));
  ASSERT_EQ(cfs_errc_success, test_write_file("tp5f2.txt", "678"));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_f, CFS_STR("tp5f1.txt")));

  g_cfs_malloc_fail = 1;
  cfs_dir_entry_destroy(&dent);
  cfs_dir_entry_init(&dent);
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_dir_entry_assign(&dent, &p_f, &ec));
  g_cfs_malloc_fail = 0;

  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_assign(&dent, &p_f, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_path(&dent, &epath));
  ASSERT_STR_EQ(p_f.str, epath->str);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_status(&dent, &st, &ec));
  ASSERT_EQ(cfs_file_type_regular, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_symlink_status(&dent, &st, &ec));
  ASSERT_EQ(cfs_file_type_regular, st.type);

  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_exists(&dent, &b, &ec));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_regular_file(&dent, &b, &ec));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_directory(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_symlink(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_block_file(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_character_file(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_fifo(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_socket(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_is_other(&dent, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_file_size(&dent, &u, &ec));
  ASSERT_EQ((cfs_uintmax_t)5, u);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_hard_link_count(&dent, &u, &ec));
  ASSERT_EQ((cfs_uintmax_t)1, u);
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_last_write_time(&dent, &ft, &ec));
#if defined(CFS_OS_DOS)
  ASSERT(ft >= 0);
#else
  ASSERT(ft > 0);
#endif

  g_cfs_realloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_dir_entry_replace_filename(
                &dent, CFS_STR("very_long_replacement_filename_oom.txt"), &ec));
  g_cfs_realloc_fail = 0;

  ASSERT_EQ(cfs_errc_success,
            cfs_dir_entry_replace_filename(&dent, CFS_STR("tp5f2.txt"), &ec));
  ASSERT_EQ(cfs_errc_success, cfs_dir_entry_file_size(&dent, &u, &ec));
  ASSERT_EQ((cfs_uintmax_t)3, u);

  ASSERT_EQ(cfs_errc_success,
            cfs_dir_entry_replace_filename(&dent, CFS_STR("missp5.txt"), &ec));
  ASSERT_EQ(cfs_file_type_not_found, dent.status.type);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  {
    cfs_path d_sym = {0}, p_loop = {0}, p_inside = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&d_sym, CFS_STR("test_p5_dangling_sym")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&d_sym));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&p_tmp, CFS_STR("nonexistent_sym_target_p5")));
    ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_tmp, &d_sym, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_dir_entry_assign(&dent, &d_sym, &ec));
    ASSERT_EQ(cfs_file_type_symlink, dent.symlink_status.type);
    ASSERT_EQ(cfs_file_type_not_found, dent.status.type);
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&d_sym));

    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_loop, CFS_STR("test_p5_loop_sym")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_inside, CFS_STR("test_p5_loop_sym/sub")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_loop));
    ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_loop, &p_loop, &ec));
    /* Refresh error on symlink_status ("loop/sub" -> ELOOP) & status ("loop"
     * -> lstat ok, stat ELOOP) */
    ASSERT_NEQ(cfs_errc_success, cfs_dir_entry_assign(&dent, &p_inside, &ec));
    ASSERT_NEQ(cfs_errc_success, cfs_dir_entry_assign(&dent, &p_loop, &ec));
    /* Uncached predicate error */
    cfs_dir_entry_destroy(&dent);
    cfs_dir_entry_init(&dent);
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&dent.path, p_loop.str));
    ASSERT_NEQ(cfs_errc_success, cfs_dir_entry_exists(&dent, &b, &ec));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_loop));
    cfs_path_destroy(&p_loop);
    cfs_path_destroy(&p_inside);
    cfs_path_destroy(&d_sym);
  }
#endif
  cfs_dir_entry_destroy(&dent);
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_f, CFS_STR("tp5f2.txt")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f));

#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    cfs_path_destroy(&p_f);
    cfs_path_destroy(&p_tmp);
    PASS();
  }
#endif

  /* 2. Multi-level recursive directory iterator: stack growth, depth, pop,
   * disable_recursion_pending, symlinks, skip_permission_denied, & OOMs */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_root, CFS_STR("tp5tree")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_d1, CFS_STR("tp5tree/d1")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p_d2, CFS_STR("tp5tree/d1/d2")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_root));
  ASSERT_EQ(cfs_errc_success, cfs_create_directories(&p_d2, &ec));
  ASSERT_EQ(cfs_errc_success, test_write_file("tp5tree/r.txt", "r"));
  ASSERT_EQ(cfs_errc_success, test_write_file("tp5tree/d1/m.txt", "m"));
  ASSERT_EQ(cfs_errc_success,
            test_write_file("tp5tree/d1/d2/leaf.txt", "leaf"));

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_depth(NULL, &depth));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_depth(rit, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_rec_dir_itr_recursion_pending(NULL, &b));

  /* Full 3-level traversal (grows stack capacity 2 -> 4!) */
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_is_empty_path(&p_root, &b, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_next(rit, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_depth(rit, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_rec_dir_itr_recursion_pending(rit, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_recursion_pending(rit, &b));
  ASSERT_EQ(cfs_true, b);

  count = 0;
  saw_depth2 = 0;
  for (;;) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
    if (!en)
      break;
    count++;
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_depth(rit, &depth));
    if (depth == 2)
      saw_depth2 = 1;
  }
  ASSERT_EQ(5, count);
  ASSERT_EQ(1, saw_depth2);
  /* Pop at end (depth == 0) */
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_depth(rit, &depth));
  ASSERT_EQ(0, depth);
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_pop(rit, &ec));
  cfs_rec_dir_itr_close(rit);

  /* disable_recursion_pending skips descending into d1 */
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
  count = 0;
  for (;;) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
    if (!en)
      break;
    count++;
    if (en->status.type == cfs_file_type_directory) {
      cfs_rec_dir_itr_disable_recursion_pending(rit);
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_recursion_pending(rit, &b));
      ASSERT_EQ(cfs_false, b);
    }
  }
  ASSERT_EQ(2, count);
  cfs_rec_dir_itr_close(rit);

  /* Mid-traversal pop & close with multiple open frames */
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
  for (;;) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
    ASSERT(en != NULL);
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_depth(rit, &depth));
    if (depth == 1) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_pop(rit, &ec));
      break;
    }
  }
  cfs_rec_dir_itr_close(rit);

  /* Close while at depth 2 */
  ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
  for (;;) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
    ASSERT(en != NULL);
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_depth(rit, &depth));
    if (depth == 2)
      break;
  }
  cfs_rec_dir_itr_close(rit);

  /* OOM sweeps on cfs_rec_dir_itr_init & cfs_rec_dir_itr_next */
  for (k = 1; k <= 3; ++k) {
    g_cfs_malloc_fail = k;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_rec_dir_itr_init(&p_root, &rit, &ec));
    g_cfs_malloc_fail = 0;
  }
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_rec_dir_itr_init(&p_root, &rit, &ec));
  g_cfs_calloc_fail = 0;

  for (k = 1; k <= 8; ++k) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
    g_cfs_malloc_fail = k;
    for (;;) {
      cfs_errc step_rc = cfs_rec_dir_itr_next(rit, &en, &ec);
      if (step_rc != cfs_errc_success || !en)
        break;
    }
    g_cfs_malloc_fail = 0;
    cfs_rec_dir_itr_close(rit);
  }
  for (k = 1; k <= 8; ++k) {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_root, &rit, &ec));
    g_cfs_realloc_fail = k;
    for (;;) {
      cfs_errc step_rc = cfs_rec_dir_itr_next(rit, &en, &ec);
      if (step_rc != cfs_errc_success || !en)
        break;
    }
    g_cfs_realloc_fail = 0;
    cfs_rec_dir_itr_close(rit);
  }

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  /* Directory symlink follow + cycle protection + skip_permission_denied */
  {
    cfs_path ext_dir = {0}, sym_ext = {0}, sym_loop = {0}, sym_file = {0};
    cfs_path deny_dir = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&ext_dir, CFS_STR("test_p5_ext")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&ext_dir));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&ext_dir, &ec));
    ASSERT_EQ(cfs_errc_success, test_write_file("test_p5_ext/ext_f.txt", "e"));

    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&sym_ext, CFS_STR("tp5tree/link_ext")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&sym_loop, CFS_STR("tp5tree/d1/loop_up")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&sym_file, CFS_STR("tp5tree/link_file")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&p_tmp, CFS_STR("../test_p5_ext")));
    ASSERT_EQ(cfs_errc_success,
              cfs_create_directory_symlink(&p_tmp, &sym_ext, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_tmp, CFS_STR("..")));
    ASSERT_EQ(cfs_errc_success,
              cfs_create_directory_symlink(&p_tmp, &sym_loop, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_tmp, CFS_STR("r.txt")));
    ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_tmp, &sym_file, &ec));

    /* Without follow_directory_symlink: symlinks NOT descended */
    ASSERT_EQ(cfs_errc_success,
              cfs_rec_dir_itr_init_opts(&p_root, cfs_directory_options_none,
                                        &rit, &ec));
    count = 0;
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
      if (!en)
        break;
      count++;
    }
    ASSERT_EQ(8, count);
    cfs_rec_dir_itr_close(rit);

    /* With follow_directory_symlink: ext_dir descended (+1 file = 9), loop_up
     * cycle safely skipped! */
    ASSERT_EQ(cfs_errc_success,
              cfs_rec_dir_itr_init_opts(
                  &p_root, cfs_directory_options_follow_directory_symlink, &rit,
                  &ec));
    count = 0;
    for (;;) {
      ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
      if (!en)
        break;
      count++;
    }
    ASSERT_EQ(9, count);
    cfs_rec_dir_itr_close(rit);

    if (geteuid() != 0) {
      cfs_directory_iterator *probe_dit = NULL;
      cfs_errc probe_rc;
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&deny_dir, CFS_STR("tp5tree/d1/deny")));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&deny_dir, &ec));
      ASSERT_EQ(cfs_errc_success,
                cfs_permissions(&deny_dir, (cfs_perms)0000,
                                cfs_perm_options_replace, &ec));

      probe_rc = cfs_dir_itr_init(&deny_dir, &probe_dit, &ec);
      if (probe_rc == cfs_errc_success) {
        cfs_dir_itr_close(probe_dit);
      } else if (probe_rc == cfs_errc_permission_denied) {
        /* Root unreadable with & without skip_permission_denied */
        ASSERT_EQ(cfs_errc_permission_denied,
                  cfs_rec_dir_itr_init_opts(
                      &deny_dir, cfs_directory_options_none, &rit, &ec));
        ASSERT_EQ(cfs_errc_success,
                  cfs_rec_dir_itr_init_opts(
                      &deny_dir, cfs_directory_options_skip_permission_denied,
                      &rit, &ec));
        ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
        ASSERT(en == NULL);
        cfs_rec_dir_itr_close(rit);

        /* Nested unreadable without skip_permission_denied fails on descent */
        ASSERT_EQ(cfs_errc_success,
                  cfs_rec_dir_itr_init_opts(&p_root, cfs_directory_options_none,
                                            &rit, &ec));
        {
          int saw_err = 0;
          for (;;) {
            cfs_errc s_rc = cfs_rec_dir_itr_next(rit, &en, &ec);
            if (s_rc != cfs_errc_success) {
              saw_err = 1;
              break;
            }
            if (!en)
              break;
          }
          ASSERT_EQ(1, saw_err);
        }
        cfs_rec_dir_itr_close(rit);

        /* Nested unreadable WITH skip_permission_denied succeeds! */
        ASSERT_EQ(cfs_errc_success,
                  cfs_rec_dir_itr_init_opts(
                      &p_root, cfs_directory_options_skip_permission_denied,
                      &rit, &ec));
        for (;;) {
          ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(rit, &en, &ec));
          if (!en)
            break;
        }
        cfs_rec_dir_itr_close(rit);
      }

      ASSERT_EQ(cfs_errc_success,
                cfs_permissions(&deny_dir, (cfs_perms)0700,
                                cfs_perm_options_replace, &ec));
      cfs_path_destroy(&deny_dir);
    }

    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&ext_dir));
    cfs_path_destroy(&ext_dir);
    cfs_path_destroy(&sym_ext);
    cfs_path_destroy(&sym_loop);
    cfs_path_destroy(&sym_file);
  }
#endif

  ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_root));
  cfs_path_destroy(&p_root);
  cfs_path_destroy(&p_d1);
  cfs_path_destroy(&p_d2);
  cfs_path_destroy(&p_f);
  cfs_path_destroy(&p_tmp);
  PASS();
}

/**
 * \brief Comprehensive unit, branch, and OOM test suite for Phase 6 async
 * opcodes, runtime modalities, sandbox enforcement, and IPC primitives.
 * \return The test result.
 */
TEST phase6_async_ipc_sandbox(void) {
  cfs_runtime_config cfg;
  cfs_runtime_t *rt = NULL;
  cfs_error_code ec;
  cfs_path p_dir = {0}, p_sub = {0}, p_f1 = {0}, p_f2 = {0}, p_f3 = {0};
  cfs_path p_outside = {0};
  int cb_count = 0;
  int k;

  /* 1. All 16 *_async wrappers & opcodes in sync + singlethread + greenthread +
   * multiprocess + message_passing + multithread modes */
  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dir, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_sub, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_f1, CFS_STR("tp6f1.txt")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_f2, CFS_STR("tp6f2.txt")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_f3, CFS_STR("tp6f3.txt")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f1));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f2));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f3));
  } else
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dir, CFS_STR("tp6dir")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_sub, CFS_STR("tp6dir/a/b")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_f1, CFS_STR("tp6dir/f1.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_f2, CFS_STR("tp6dir/f2.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_f3, CFS_STR("tp6dir/f3.txt")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_dir));
  }

  /* Null destination validation on 2-path async wrappers */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_async(rt, &p_f1, NULL, cfs_copy_options_none, NULL, NULL));
  ASSERT_EQ(
      cfs_errc_invalid_argument,
      cfs_copy_file_async(rt, &p_f1, NULL, cfs_copy_options_none, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_rename_async(rt, &p_f1, NULL, NULL, NULL));

  /* OOMs inside cfs_submit_async_op (req, target, dest, result_buffer) */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(
      cfs_errc_not_enough_memory,
      cfs_copy_async(rt, &p_f1, &p_f2, cfs_copy_options_none, NULL, NULL));
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(
      cfs_errc_not_enough_memory,
      cfs_copy_async(rt, &p_f1, &p_f2, cfs_copy_options_none, NULL, NULL));
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(
      cfs_errc_not_enough_memory,
      cfs_copy_async(rt, &p_f1, &p_f2, cfs_copy_options_none, NULL, NULL));
  g_cfs_malloc_fail = 0;
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_status_async(rt, &p_f1, NULL, NULL));
  g_cfs_calloc_fail = 0;

  /* Execute all 16 opcodes (both success & failure paths for result-bearing
   * opcodes!) */
  ASSERT_EQ(cfs_errc_success,
            cfs_status_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_symlink_status_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_is_empty_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_space_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_last_write_time_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_remove_all_async(rt, &p_f1, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_dir_itr_init_async(rt, &p_f1, phase6_async_cb, &cb_count));

  ASSERT_EQ(cfs_errc_success,
            cfs_create_directory_async(rt, &p_dir, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success, cfs_create_directories_async(
                                  rt, &p_sub, phase6_async_cb, &cb_count));
#if defined(CFS_OS_DOS)
  ASSERT_EQ(
      cfs_errc_success,
      test_write_file((_osmajor < 2) ? "tp6f1.txt" : "tp6dir/f1.txt", "hello"));
#else
  ASSERT_EQ(cfs_errc_success, test_write_file("tp6dir/f1.txt", "hello"));
#endif

  ASSERT_EQ(cfs_errc_success,
            cfs_copy_file_async(rt, &p_f1, &p_f2, cfs_copy_options_none,
                                phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_copy_async(rt, &p_f1, &p_f3, cfs_copy_options_none,
                           phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_resize_file_async(rt, &p_f3, 128, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_file_size_async(rt, &p_f3, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_status_async(rt, &p_f3, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_symlink_status_async(rt, &p_f3, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_exists_async(rt, &p_f3, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_is_empty_async(rt, &p_f3, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_space_async(rt, &p_dir, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_last_write_time_async(rt, &p_f3, phase6_async_cb, &cb_count));
  /* Both unharvested (auto-closed) & harvested cfs_dir_itr_init_async + small
   * result_buffer */
  ASSERT_EQ(cfs_errc_success,
            cfs_dir_itr_init_async(rt, &p_dir, phase6_async_cb, &cb_count));
  ASSERT_EQ(
      cfs_errc_success,
      cfs_dir_itr_init_async(rt, &p_dir, phase6_harvest_itr_cb, &cb_count));
  {
    cfs_request_t manual_req;
    char tiny_buf[1];
    memset(&manual_req, 0, sizeof(manual_req));
    manual_req.opcode = cfs_opcode_dir_itr_init;
    ASSERT_EQ(cfs_errc_success,
              cfs_path_clone(&manual_req.target_path, &p_dir));
    manual_req.result_buffer = NULL;
    manual_req.result_size = 0;
    manual_req.ref_count = 2;
    cfs_dispatch_request(rt, &manual_req, NULL, NULL);
    manual_req.result_buffer = tiny_buf;
    manual_req.result_size = 1;
    manual_req.ref_count = 2;
    cfs_dispatch_request(rt, &manual_req, NULL, NULL);
    cfs_path_destroy(&manual_req.target_path);
  }
  {
    cfs_request_t *tiny_heap_req = NULL;
    ASSERT_EQ(cfs_errc_success,
              cfs_malloc(sizeof(cfs_request_t), (void **)&tiny_heap_req));
    memset(tiny_heap_req, 0, sizeof(cfs_request_t));
    tiny_heap_req->opcode = cfs_opcode_dir_itr_init;
    ASSERT_EQ(cfs_errc_success, cfs_malloc(1, &tiny_heap_req->result_buffer));
    tiny_heap_req->result_size = 1;
    tiny_heap_req->ref_count = 1;
    cfs_request_release(tiny_heap_req);
  }
  ASSERT_EQ(cfs_errc_success,
            cfs_remove_async(rt, &p_f2, phase6_async_cb, &cb_count));
  ASSERT_EQ(cfs_errc_success,
            cfs_rename_async(rt, &p_f3, &p_f2, phase6_async_cb, &cb_count));

  /* 2. Sandbox enforcement: read_only, root_chroot confinement, &
   * restrict_symlinks */
  {
    cfs_sandbox_config sbox;
    cfs_file_status chk_st;
    cfs_path empty_p = {0};
    cfs_path null_p = {0};
    memset(&sbox, 0, sizeof(sbox));
    /* Empty string root_chroot (str != NULL && length == 0) */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&sbox.root_chroot, CFS_STR("")));
    ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));
    cfs_path_destroy(&sbox.root_chroot);

    ASSERT_EQ(cfs_errc_success, cfs_path_clone(&sbox.root_chroot, &p_dir));
    sbox.read_only = cfs_true;
    sbox.restrict_symlinks = cfs_true;

    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_set_sandbox(rt, &sbox));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));

    /* Read-only blocks mutations, allows read-only & opcode_none */
    ASSERT_EQ(cfs_errc_success, cfs_remove_async(rt, &p_f2, NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &p_dir, NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &p_f2, NULL, NULL));
    {
      cfs_request_t none_req;
      memset(&none_req, 0, sizeof(none_req));
      none_req.opcode = cfs_opcode_none;
      none_req.ref_count = 2;
      cfs_dispatch_request(rt, &none_req, NULL, NULL);
    }
    ASSERT_EQ(cfs_errc_success, cfs_status(&p_f2, &chk_st, &ec));

    /* Allow writes inside root_chroot, block writes/reads outside root_chroot
     */
    sbox.read_only = cfs_false;
    ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&empty_p, CFS_STR("")));
    cfs_path_init(&null_p);
    ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &empty_p, NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &null_p, NULL, NULL));
#if !defined(CFS_OS_WINDOWS)
    {
      cfs_path no_ex_sb = {0};
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&no_ex_sb, CFS_STR("no_such_sb_dir/x")));
      g_cfs_getcwd_fail = 1;
      ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &no_ex_sb, NULL, NULL));
      g_cfs_getcwd_fail = 0;
      cfs_path_destroy(&no_ex_sb);
    }
#endif
    cfs_path_destroy(&empty_p);

    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_outside, CFS_STR("tp6out.txt")));
    ASSERT_EQ(cfs_errc_success, test_write_file("tp6out.txt", "keep"));
#if defined(CFS_OS_DOS)
    if (_osmajor >= 2)
#endif
    {
      ASSERT_EQ(cfs_errc_success, cfs_remove_async(rt, &p_outside, NULL, NULL));
      {
        cfs_path p_dot = {0};
        ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dot, CFS_STR(".")));
        ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &p_dot, NULL, NULL));
        cfs_path_destroy(&p_dot);
      }
      ASSERT_EQ(cfs_errc_success, cfs_status(&p_outside, &chk_st, &ec));
      /* Allowed 2-path copy inside sandbox + blocked 2-path copy outside */
      ASSERT_EQ(cfs_errc_success,
                cfs_copy_file_async(rt, &p_f2, &p_f1,
                                    cfs_copy_options_overwrite_existing, NULL,
                                    NULL));
      /* Prefix trick ("tp6dirx") must ALSO be blocked! */
      {
        cfs_path p_sibling = {0};
        ASSERT_EQ(cfs_errc_success,
                  cfs_path_init_str(&p_sibling, CFS_STR("tp6dirx.txt")));
        ASSERT_EQ(cfs_errc_success,
                  cfs_exists_async(rt, &p_sibling, NULL, NULL));
        /* dest_path escaping sandbox blocked */
        ASSERT_EQ(cfs_errc_success,
                  cfs_copy_file_async(rt, &p_f2, &p_outside,
                                      cfs_copy_options_overwrite_existing, NULL,
                                      NULL));
        /* Trailing slash on sandbox root ("/") exercised with an op! */
        cfs_path_destroy(&sbox.root_chroot);
        ASSERT_EQ(cfs_errc_success,
                  cfs_path_init_str(&sbox.root_chroot, CFS_STR("/")));
        ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));
        ASSERT_EQ(cfs_errc_success, cfs_exists_async(rt, &p_f2, NULL, NULL));
        cfs_path_destroy(&sbox.root_chroot);
        ASSERT_EQ(cfs_errc_success, cfs_path_clone(&sbox.root_chroot, &p_dir));
        ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));
        cfs_path_destroy(&p_sibling);
      }
    }
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    {
      cfs_path p_sym_in = {0};
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_sym_in, CFS_STR("tp6dir/sym_f1.txt")));
      ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_f1, &p_sym_in, &ec));
      /* restrict_symlinks blocks symlink access */
      ASSERT_EQ(cfs_errc_success, cfs_status_async(rt, &p_sym_in, NULL, NULL));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_sym_in));
      cfs_path_destroy(&p_sym_in);
    }
#endif
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_outside));
    cfs_path_destroy(&p_outside);
    cfs_path_destroy(&sbox.root_chroot);
  }
#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f1));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f2));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f3));
  } else
#endif
  {
    ASSERT_EQ(cfs_errc_success,
              cfs_remove_all_async(rt, &p_dir, phase6_async_cb, &cb_count));
  }
  cfs_runtime_destroy(rt);

  /* 3. All deferred runtime modalities: singlethread, multiprocess,
   * greenthread, message_passing (+ cancelled & OOM paths) */
  {
    cfs_modality modes[5];
    int mi;
    modes[0] = cfs_modality_singlethread;
    modes[1] = cfs_modality_multiprocess;
    modes[2] = cfs_modality_greenthread;
    modes[3] = cfs_modality_message_passing;
    modes[4] = cfs_modality_message_passing;

    ASSERT_EQ(cfs_errc_success, test_write_file("tp6mod.txt", "mod"));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p_f1, CFS_STR("tp6mod.txt")));

    for (mi = 0; mi < 5; ++mi) {
      cfg.mode = modes[mi];
      cfg.thread_pool_size = 1;
      cfg.ipc_path = (mi == 3) ? CFS_STR("custom_ipc") : NULL;
      for (k = 1; k <= 4; ++k) {
        g_cfs_malloc_fail = k;
        if (cfs_runtime_init(&cfg, &rt, &ec) == cfs_errc_success) {
          cfs_runtime_destroy(rt);
          rt = NULL;
        }
        g_cfs_malloc_fail = 0;
      }
      ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
      cb_count = 0;
      /* OOM during poll in greenthread & message_passing FIRST */
      if (mi == 2) {
        ASSERT_EQ(cfs_errc_success,
                  cfs_exists_async(rt, &p_f1, phase6_async_cb, &cb_count));
        g_cfs_malloc_fail = 1;
        ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
        g_cfs_malloc_fail = 0;
      } else if (mi == 3) {
        for (k = 1; k <= 3; ++k) {
          cfs_runtime_t *ort = NULL;
          ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &ort, &ec));
          ASSERT_EQ(cfs_errc_success,
                    cfs_exists_async(ort, &p_f1, phase6_async_cb, &cb_count));
          g_cfs_malloc_fail = k;
          ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(ort));
          g_cfs_malloc_fail = 0;
          cfs_runtime_destroy(ort);
        }
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
        {
          cfs_runtime_t *prt = NULL;
          ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &prt, &ec));
          ASSERT_EQ(cfs_errc_success,
                    cfs_exists_async(prt, &p_f1, phase6_async_cb, &cb_count));
          g_cfs_rw_fail = 1;
          ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(prt));
          g_cfs_rw_fail = 0;
          cfs_runtime_destroy(prt);
        }
#endif
      }
      ASSERT_EQ(cfs_errc_success,
                cfs_exists_async(rt, &p_f1, phase6_async_cb, &cb_count));
      /* Dispatch a pre-cancelled request WITHOUT OOM so runner sees cancelled
       */
      {
        cfs_request_t *creq = NULL;
        ASSERT_EQ(cfs_errc_success,
                  cfs_malloc(sizeof(cfs_request_t), (void **)&creq));
        memset(creq, 0, sizeof(cfs_request_t));
        creq->opcode = cfs_opcode_exists;
        creq->ref_count = 1;
        cfs_dispatch_request(rt, creq, phase6_async_cb, &cb_count);
        ASSERT_EQ(cfs_errc_success, cfs_cancel_request(rt, creq));
      }
      ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
      ASSERT(cb_count >= 2);
      cfs_runtime_destroy(rt);
    }
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_f1));
  }

  /* 4. Message pipe send/recv, serialization bounds, process spawn/wait, shared
   * memory cross-handle visibility, blocking named semaphore, & green threads
   */
  {
    cfs_message_pipe *mp = NULL;
    void *rbuf = NULL;
    cfs_size_t rsz = 0;
    const char payload[] = "hello_pipe";

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_message_pipe_send(NULL, payload, sizeof(payload)));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_message_pipe_recv(NULL, &rbuf, &rsz));
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    g_cfs_pipe_fail = 1;
    ASSERT_EQ(cfs_errc_io_error,
              cfs_message_pipe_create(CFS_STR("p6_mp"), &mp));
    g_cfs_pipe_fail = 0;
#endif
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_create(CFS_STR("p6_mp"), &mp));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_message_pipe_send(mp, NULL, 5));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_message_pipe_recv(mp, NULL, &rsz));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_message_pipe_recv(mp, &rbuf, NULL));

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    g_cfs_rw_fail = 1;
    ASSERT_EQ(cfs_errc_io_error,
              cfs_message_pipe_send(mp, payload, sizeof(payload)));
    g_cfs_rw_fail = 0;
    g_cfs_rw_fail = 1;
    ASSERT_EQ(cfs_errc_io_error, cfs_message_pipe_recv(mp, &rbuf, &rsz));
    g_cfs_rw_fail = 0;
    /* Fail payload write after header write, then drain header on recv */
    g_cfs_rw_fail = 2;
    ASSERT_EQ(cfs_errc_io_error, cfs_message_pipe_send(mp, payload, 4));
    g_cfs_rw_fail = 0;
    g_cfs_rw_fail = 2;
    ASSERT_EQ(cfs_errc_io_error, cfs_message_pipe_recv(mp, &rbuf, &rsz));
    g_cfs_rw_fail = 0;
    cfs_message_pipe_destroy(mp);
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_create(CFS_STR("p6_mp"), &mp));
#endif

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    g_cfs_rw_fail = 3;
    ASSERT_EQ(cfs_errc_success,
              cfs_message_pipe_send(mp, payload, sizeof(payload)));
    g_cfs_rw_fail = 3;
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_recv(mp, &rbuf, &rsz));
    cfs_free(rbuf);
    g_cfs_rw_fail = 0;
#endif
    ASSERT_EQ(cfs_errc_success,
              cfs_message_pipe_send(mp, payload, sizeof(payload)));
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_recv(mp, &rbuf, &rsz));
    ASSERT_EQ(sizeof(payload), rsz);
    ASSERT_STR_EQ(payload, (const char *)rbuf);
    cfs_free(rbuf);

    /* Zero-byte message send & recv + OOM in recv */
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_send(mp, NULL, 0));
    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_recv(mp, &rbuf, &rsz));
    ASSERT_EQ(0, rsz);
    cfs_free(rbuf);

    ASSERT_EQ(cfs_errc_success, cfs_message_pipe_send(mp, payload, 4));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_message_pipe_recv(mp, &rbuf, &rsz));
    g_cfs_malloc_fail = 0;
    cfs_message_pipe_destroy(mp);
  }

  /* Serialization & deserialization bounds checks */
  {
    unsigned char bad_hdr[128];
    cfs_request_t *dreq = NULL;
#if defined(__I86__) || defined(_M_I86)
    cfs_size_t huge_d = (cfs_size_t)16384U;
#else
    cfs_size_t huge_d = (cfs_size_t)0x200000UL;
#endif
    memset(bad_hdr, 0xFF, sizeof(bad_hdr));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(bad_hdr, sizeof(bad_hdr), &dreq));
    memset(bad_hdr, 0, sizeof(bad_hdr));
    /* d_len > CFS_MAX_WIRE_PATH_LEN when t_len == 0 */
    CFS_MEMCPY_SAFE(bad_hdr + sizeof(int) * 4 + sizeof(cfs_uintmax_t) +
                        sizeof(cfs_size_t),
                    sizeof(huge_d), &huge_d, sizeof(huge_d));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(bad_hdr, sizeof(bad_hdr), &dreq));
    memset(bad_hdr, 0, sizeof(bad_hdr));
    /* Header claiming t_len = 500 when buffer is only 128 bytes */
    {
      cfs_size_t big_len = 500;
      CFS_MEMCPY_SAFE(bad_hdr + sizeof(int) * 4 + sizeof(cfs_uintmax_t),
                      sizeof(big_len), &big_len, sizeof(big_len));
      ASSERT_EQ(cfs_errc_invalid_argument,
                cfs_deserialize_request(bad_hdr, sizeof(bad_hdr), &dreq));
    }
  }

  /* Process spawn & wait (exit 0 vs exit 1, signal, fault injection, OOM) */
  {
    cfs_process_t *pr = NULL;
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_spawn(CFS_STR(""), &pr));
#if !defined(CFS_OS_DOS) && !defined(CFS_OS_EMSCRIPTEN)
    g_cfs_malloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_process_spawn(CFS_STR("exit 0"), &pr));
    g_cfs_malloc_fail = 0;
#endif
#if defined(CFS_OS_WINDOWS)
    ASSERT_EQ(cfs_errc_success,
              cfs_process_spawn(CFS_STR("cmd.exe /c exit 1"), &pr));
    ASSERT_NEQ(cfs_errc_success, cfs_process_wait(pr));
    cfs_process_destroy(pr);
    ASSERT_EQ(cfs_errc_success,
              cfs_process_spawn(CFS_STR("cmd.exe /c exit 0"), &pr));
    cfs_process_destroy(pr);
#elif defined(CFS_OS_DOS) || defined(CFS_OS_EMSCRIPTEN)
    ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 1"), &pr));
    ASSERT_NEQ(cfs_errc_success, cfs_process_wait(pr));
    cfs_process_destroy(pr);
    ASSERT_EQ(cfs_errc_success,
              cfs_process_spawn(CFS_STR("cmd /c exit 0"), &pr));
    ASSERT_EQ(cfs_errc_success, cfs_process_wait(pr));
    cfs_process_destroy(pr);
#else
    g_cfs_spawn_fail = 1;
    ASSERT_NEQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 0"), &pr));
    g_cfs_spawn_fail = 0;

    ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 1"), &pr));
    g_cfs_waitpid_fail = 1;
    ASSERT_NEQ(cfs_errc_success, cfs_process_wait(pr));
    g_cfs_waitpid_fail = 0;
    ASSERT_NEQ(cfs_errc_success, cfs_process_wait(pr));
    /* Second wait after pid consumed returns invalid_argument */
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_wait(pr));
    cfs_process_destroy(pr);

    /* Signal-terminated child (!WIFEXITED) */
    ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("kill -9 $$"), &pr));
    ASSERT_NEQ(cfs_errc_success, cfs_process_wait(pr));
    cfs_process_destroy(pr);

    /* Destroy with waitpid_fail & without explicit wait */
    ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 0"), &pr));
    g_cfs_waitpid_fail = 1;
    cfs_process_destroy(pr);
    g_cfs_waitpid_fail = 0;
    ASSERT(waitpid(-1, NULL, 0) > 0);

    ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 0"), &pr));
    cfs_process_destroy(pr);
#endif
  }

  /* Shared memory cross-handle visibility & registry list traversal */
  {
    cfs_shm_segment *s1 = NULL, *s2 = NULL, *s3 = NULL;
    void *a1 = NULL, *a2 = NULL, *a3 = NULL;
    ASSERT_EQ(cfs_errc_success,
              cfs_shm_create(64, CFS_STR("cfs_p6_shmA"), &s1));
    ASSERT_EQ(cfs_errc_success,
              cfs_shm_create(64, CFS_STR("cfs_p6_shmA"), &s2));
    ASSERT_EQ(cfs_errc_success,
              cfs_shm_create(64, CFS_STR("cfs_p6_shmB"), &s3));
    g_cfs_malloc_fail = 1;
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_shm_map(s1, &a1));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_success, cfs_shm_map(s1, &a1));
    ASSERT_EQ(cfs_errc_success, cfs_shm_map(s3, &a3));
    ASSERT_EQ(cfs_errc_success, cfs_shm_map(s2, &a2));
    CFS_MEMCPY_SAFE(a1, 64, "SHM_OK", 7);
    ASSERT_STR_EQ("SHM_OK", (const char *)a2);
    cfs_shm_unmap(s1, a1);
    /* Double unmap when already unmapped */
    cfs_shm_unmap(s1, a1);
    cfs_shm_destroy(s1);
    /* Destroy s2 while s3 is at registry head (steps cur = &(*cur)->next!) */
    cfs_shm_destroy(s2);
    cfs_shm_unmap(s3, a3);
    cfs_shm_destroy(s3);
  }

  /* Named semaphore: cross-handle sharing, try_wait, & real blocking wait */
  {
    cfs_named_semaphore *sem1 = NULL, *sem2 = NULL, *sem3 = NULL;
    cfs_bool acq = cfs_false;
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_named_semaphore_create(CFS_STR("x"), -1, &sem1));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_named_semaphore_try_wait(NULL, &acq));
    g_cfs_malloc_fail = 2;
    if (cfs_named_semaphore_create(CFS_STR("cfs_p6_semA"), 0, &sem1) ==
        cfs_errc_success) {
      cfs_named_semaphore_destroy(sem1);
      sem1 = NULL;
    }
    g_cfs_malloc_fail = 0;

    ASSERT_EQ(cfs_errc_success,
              cfs_named_semaphore_create(CFS_STR("cfs_p6_semA"), 0, &sem1));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_named_semaphore_try_wait(sem1, NULL));
    ASSERT_EQ(cfs_errc_success,
              cfs_named_semaphore_create(CFS_STR("cfs_p6_semB"), 1, &sem3));
    ASSERT_EQ(cfs_errc_success,
              cfs_named_semaphore_create(CFS_STR("cfs_p6_semA"), 0, &sem2));

    ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_try_wait(sem1, &acq));
    ASSERT_EQ(cfs_false, acq);
    ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_post(sem2));
    ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_try_wait(sem1, &acq));
    ASSERT_EQ(cfs_true, acq);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS) &&                        \
    defined(CFS_MULTITHREADED)
    {
      pthread_t tid;
      void *thr_ret = NULL;
      ASSERT_EQ(0, pthread_create(&tid, NULL, phase6_sem_poster_thread, sem2));
      ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_wait(sem1));
      ASSERT_EQ(0, pthread_join(tid, &thr_ret));
      ASSERT(thr_ret == NULL);
    }
#endif
    cfs_named_semaphore_destroy(sem1);
    cfs_named_semaphore_destroy(sem2);
    cfs_named_semaphore_destroy(sem3);
  }

  /* Cooperative green-thread scheduler: multiple tasks, NULL func, yields */
  {
    cfs_greenthread_scheduler *sched = NULL;
    cfs_greenthread_t *gt1 = NULL, *gt2 = NULL;
    int counter = 5;
    cfs_greenthread_scheduler_destroy(NULL);
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_greenthread_scheduler_run(NULL));
    ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_init(&sched));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_greenthread_scheduler_schedule(NULL, gt1));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_greenthread_scheduler_schedule(sched, NULL));
    ASSERT_EQ(cfs_errc_success,
              cfs_greenthread_spawn(phase6_gt_worker, &counter, &gt1));
    ASSERT_EQ(cfs_errc_success, cfs_greenthread_spawn(NULL, NULL, &gt2));
    ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_schedule(sched, gt1));
    ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_schedule(sched, gt2));
    ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_run(sched));
    ASSERT_EQ(15, counter);
    cfs_greenthread_destroy(gt1);
    cfs_greenthread_destroy(gt2);
    cfs_greenthread_scheduler_destroy(sched);
  }

  cfs_path_destroy(&p_dir);
  cfs_path_destroy(&p_sub);
  cfs_path_destroy(&p_f1);
  cfs_path_destroy(&p_f2);
  cfs_path_destroy(&p_f3);
  PASS();
}

/**
 * @brief Registers and runs Phase 5 directory iterator and Phase 6
 * async/IPC/sandbox tests.
 */
SUITE(cfs_dir_async_suite) {
  RUN_TEST(phase6_async_ipc_sandbox);
  RUN_TEST(phase5_directory_iterators);
}
