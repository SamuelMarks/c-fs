/**
 * \file test_oom_edge.c
 * \brief OOM fault-injection sweeps, null guards, header interop, and lexical
 * branch coverage tests.
 */
/* clang-format off */
#include "test_common.h"
/* clang-format on */

/**
 * \brief Test case for out_of_memory.
 * \return The test result.
 */
TEST out_of_memory(void) {
  cfs_runtime_t *rt = NULL;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_request_t *req = NULL;
  cfs_path p = {0};
  void *buf = NULL;
  cfs_size_t sz = 0;
  cfs_message_pipe *pipe;
  cfs_process_t *proc;
  cfs_shm_segment *shm;
  cfs_named_semaphore *sem;
  cfs_greenthread_t *gt;
  cfs_greenthread_scheduler *sched;
  cfs_request_t req_dummy;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;

  /* Test cfs_set_oom_handler invocation on malloc, realloc, calloc */
  g_oom_handler_called = 0;
  cfs_set_oom_handler(test_oom_handler_cb);
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_malloc(100, &buf));
  ASSERT_EQ(1, g_oom_handler_called);
  g_cfs_realloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_realloc(NULL, 100, &buf));
  ASSERT_EQ(2, g_oom_handler_called);
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_calloc(10, 10, &buf));
  ASSERT_EQ(3, g_oom_handler_called);
  cfs_set_oom_handler(NULL);

  /* Test cfs_malloc OOM */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_malloc(100, &buf));
  {
    cfs_path p_fresh = {0};
    cfs_path_init(&p_fresh);
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_assign(&p_fresh,
                              CFS_STR("very_long_string_to_force_allocation")));
  }
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_path_generic_string(&p, (cfs_char_t **)&buf));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_file_size_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_message_pipe_create(CFS_STR("pipe"), &pipe));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_process_spawn(CFS_STR("dummy"), &proc));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_shm_create(1024, CFS_STR("shm"), &shm));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_named_semaphore_create(CFS_STR("sem"), 1, &sem));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_greenthread_spawn(NULL, NULL, &gt));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_greenthread_scheduler_init(&sched));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_dir_itr_init_async(rt, &p, NULL, NULL));
  cfs_runtime_destroy(rt);

  memset(&req_dummy, 0, sizeof(req_dummy));
  req_dummy.opcode = cfs_opcode_remove;
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_serialize_request(&req_dummy, &buf, &sz));
  g_cfs_malloc_fail = 0;
  ASSERT_EQ(cfs_errc_success, cfs_serialize_request(&req_dummy, &buf, &sz));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_deserialize_request(buf, sz, &req));
  cfs_free(buf);

  g_cfs_malloc_fail = 0;

  /* Test cfs_realloc OOM */
  g_cfs_realloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_realloc(NULL, 100, &buf));
  g_cfs_realloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_path_assign(&p, CFS_STR("another_long_string_for_realloc")));
  g_cfs_realloc_fail = 0;

  /* Test cfs_calloc OOM */
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_calloc(10, 10, &buf));
  g_cfs_calloc_fail = 0;

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for extreme_edge_cases.
 * \return The test result.
 */
TEST extreme_edge_cases(void) {
  cfs_path p = {0};
  cfs_path out = {0};
  cfs_error_code ec;
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, NULL));

  /* cfs_current_path getcwd failure */
  g_cfs_getcwd_fail = 1;
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_current_path(&out, &ec));
  cfs_path_destroy(&out);
  g_cfs_getcwd_fail = 0;

  /* cfs_read_symlink readlink failure */
  g_cfs_readlink_fail = 1;
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("dummy_symlink_path")));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_read_symlink(&p, &out, &ec));
  cfs_path_destroy(&out);
  g_cfs_readlink_fail = 0;

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for last_mile.
 * \return The test result.
 */
TEST last_mile(void) {
  cfs_runtime_t *rt = NULL;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_path p = {0};
  cfs_path out = {0};
  cfs_request_t req;
  cfs_request_t *req1 = NULL, *req2 = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;

  /* cfs_absolute where getcwd fails */
  g_cfs_getcwd_fail = 1;
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_absolute(&p, &out, &ec));
  cfs_path_destroy(&out);
  g_cfs_getcwd_fail = 0;

  /* invalid opcode execution */
  memset(&req, 0, sizeof(req));
  req.opcode = (cfs_opcode)9999;
  cfs_dispatch_request(NULL, &req, NULL, NULL);

  /* Async errors inside thread pool / queues */
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

  /* Force malloc failures for async variants */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_file_size_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 0;

  /* Add cancelled requests and normal requests to queue, then destroy runtime
   */
  ASSERT_EQ(cfs_errc_success,
            cfs_malloc(sizeof(cfs_request_t), (void **)&req1));
  ASSERT_EQ(cfs_errc_success,
            cfs_malloc(sizeof(cfs_request_t), (void **)&req2));
  if (req1 && req2) {
    memset(req1, 0, sizeof(*req1));
    memset(req2, 0, sizeof(*req2));
    req1->ref_count = 1;
    req2->ref_count = 1;
    req1->cancelled = cfs_true;
    cfs_dispatch_request(rt, req1, NULL, NULL);
    cfs_dispatch_request(rt, req2, NULL, NULL);
  }

  cfs_runtime_destroy(rt);

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for cover_everything.
 * \return The test result.
 */
TEST cover_everything(void) {
  cfs_runtime_t *rt = NULL;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_request_t *req_dyn = NULL;

  cfs_log_debug("testing logger");

  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 0;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

  ASSERT_EQ(cfs_errc_success,
            cfs_malloc(sizeof(cfs_request_t), (void **)&req_dyn));
  if (req_dyn) {
    memset(req_dyn, 0, sizeof(*req_dyn));
    req_dyn->ref_count = 1;
    req_dyn->opcode = (cfs_opcode)9999;
    cfs_dispatch_request(rt, req_dyn, NULL, NULL);
  }

  /* Clean up */
  cfs_runtime_destroy(rt);

  /* Thread pool creation failure */
  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;

  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));
  cfs_runtime_destroy(rt);
  g_cfs_calloc_fail = 0;

  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));
  cfs_runtime_destroy(rt);
  g_cfs_calloc_fail = 0;

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));
  cfs_runtime_destroy(rt);
  g_cfs_malloc_fail = 0;

  {
    cfs_path dot_p = {0};
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    cfs_path tmp_p = {0};
#endif
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&dot_p, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_success, cfs_current_path_set(&dot_p, &ec));
    cfs_path_destroy(&dot_p);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    {
      const char *old_tmpdir = getenv("TMPDIR");
      char saved_tmpdir[1024];
      int had_tmpdir = 0;
      if (old_tmpdir) {
        had_tmpdir = 1;
        strncpy(saved_tmpdir, old_tmpdir, sizeof(saved_tmpdir) - 1);
        saved_tmpdir[sizeof(saved_tmpdir) - 1] = '\0';
      }
      unsetenv("TMPDIR");
      cfs_path_init(&tmp_p);
      ASSERT_EQ(cfs_errc_success, cfs_temp_directory_path(&tmp_p, &ec));
      cfs_path_destroy(&tmp_p);
      if (had_tmpdir) {
        setenv("TMPDIR", saved_tmpdir, 1);
      }
    }
#endif
  }

  PASS();
}

/**
 * \brief Test case for out_of_memory_precise.
 * \return The test result.
 */
TEST out_of_memory_precise(void) {
  cfs_runtime_t *rt = NULL;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_path p = {0};
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;

  g_cfs_malloc_fail = 2; /* Fail allocating work_queue */
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));

  g_cfs_malloc_fail = 3; /* Fail allocating completion_queue */
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_runtime_init(&cfg, &rt, &ec));
  g_cfs_malloc_fail = 0;

  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

  g_cfs_malloc_fail = 2; /* Fail cloning target_path */
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_file_size_async(rt, &p, NULL, NULL));

  g_cfs_malloc_fail = 3; /* Fail allocating result_buffer */
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_file_size_async(rt, &p, NULL, NULL));

  g_cfs_malloc_fail = 0;
  cfs_runtime_destroy(rt);
  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for fix_last_missing.
 * \return The test result.
 */
TEST fix_last_missing(void) {
  cfs_runtime_t *rt = NULL;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_path p = {0};
  cfs_request_t *req1;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_async(rt, &p, NULL, NULL));

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_file_size_async(rt, &p, NULL, NULL));

  g_cfs_malloc_fail = 0;

  ASSERT_EQ(cfs_errc_success,
            cfs_malloc(sizeof(cfs_request_t), (void **)&req1));
  if (req1) {
    memset(req1, 0, sizeof(*req1));
    req1->ref_count = 1;
    req1->cancelled = cfs_true;
    cfs_dispatch_request(rt, req1, NULL, NULL);
    test_sleep_ms(100);
  }

  cfs_runtime_destroy(rt);

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for missing_lines_coverage.
 * \return The test result.
 */
TEST missing_lines_coverage(void) {
  cfs_path p = {0}, res = {0};
  cfs_char_t dest[10];
  cfs_request_t *req_out;

  ASSERT_EQ(cfs_errc_success, cfs_strncpy(dest, CFS_STR("abc"), 5, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_strcmp(CFS_STR("a"), CFS_STR("b"), NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_strncmp(CFS_STR("a"), CFS_STR("b"), 1, NULL));

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_success, cfs_path_concat(&p, CFS_STR("")));
  cfs_path_destroy(&p);

  cfs_path_init(&p);
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_concat(&p, CFS_STR("xyz")));
  g_cfs_malloc_fail = 0;
  cfs_path_destroy(&p);

  cfs_path_init(&p);
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&p, CFS_STR("abc")));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&p, CFS_STR("")));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&p, CFS_STR("/def")));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc\\")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&p, CFS_STR("\\def")));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("a")));
  g_cfs_realloc_fail = 1;
  ASSERT_EQ(
      cfs_errc_not_enough_memory,
      cfs_path_append(
          &p, CFS_STR("a_very_long_string_that_exceeds_initial_capacity_xyz")));
  g_cfs_realloc_fail = 0;
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, NULL));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_filename(&p, NULL));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc.txt")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_extension(&p, NULL));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc/def")));
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &res));
  cfs_path_destroy(&p);
  cfs_path_destroy(&res);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc.txt")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_stem(&p, NULL));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc/")));
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &res));
  cfs_path_destroy(&p);
  cfs_path_destroy(&res);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("file")));
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &res));
  cfs_path_destroy(&p);
  cfs_path_destroy(&res);

  {
    FILE *f = NULL;
#if defined(_MSC_VER)
    if (fopen_s(&f, "test_rem.txt", "w") != 0)
      f = NULL;
#else
    f = fopen("test_rem.txt", "w");
#endif
    if (f) {
      fclose(f);
      f = NULL;
    }
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("test_rem.txt")));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&p, NULL));
    cfs_path_destroy(&p);
  }

  {
    int dummy_buf[1] = {0};
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_deserialize_request(dummy_buf, sizeof(dummy_buf), &req_out));
    g_cfs_malloc_fail = 0;
  }

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_greenthread_spawn(NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_greenthread_scheduler_init(NULL));

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR(".")));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(
      cfs_errc_not_enough_memory,
      cfs_dir_itr_init_async((cfs_runtime_t *)(void *)&p, &p, NULL, NULL));
  g_cfs_malloc_fail = 0;
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_lexically_relative(&p, &p, NULL));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("abc")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_absolute(&p, NULL));
  cfs_path_destroy(&p);

  PASS();
}

/**
 * \brief Test case for missing_lines_coverage_async.
 * \return The test result.
 */
TEST missing_lines_coverage_async(void) {
  cfs_runtime_config cfg;
  cfs_runtime_t *rt;
  cfs_path p = {0};

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, NULL));
  ASSERT_EQ(cfs_errc_success,
            cfs_remove_async(rt, &p, dummy_async_callback, NULL));
  cfs_runtime_destroy(rt);

  cfg.mode = cfs_modality_singlethread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, NULL));
  ASSERT_EQ(cfs_errc_success,
            cfs_remove_async(rt, &p, dummy_async_callback, NULL));
  cfs_runtime_destroy(rt);

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, NULL));

  {
    cfs_request_t *reqs[200];
    int j;
    for (j = 0; j < 200; j++) {
      ASSERT_EQ(cfs_errc_success,
                cfs_malloc(sizeof(cfs_request_t), (void **)&reqs[j]));
      if (reqs[j]) {
        memset(reqs[j], 0, sizeof(*reqs[j]));
        reqs[j]->opcode = cfs_opcode_remove;
        cfs_dispatch_request(rt, reqs[j], NULL, NULL);
        ASSERT_EQ(cfs_errc_success, cfs_cancel_request(rt, reqs[j]));
      }
    }
  }

  test_sleep_ms(100);

  cfs_runtime_destroy(rt);
  cfs_path_destroy(&p);

  PASS();
}

/**
 * \brief Test case for branch_coverage_nulls.
 * \return The test result.
 */
TEST branch_coverage_nulls(void) {
  cfs_path p = {0};
  cfs_path empty_p = {0};
  cfs_bool b;
  cfs_runtime_config cfg;
  cfs_runtime_t *rt = NULL;
  const cfs_char_t *cstr;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));
  cfs_path_init(&empty_p);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, NULL, NULL));
  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, NULL));

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_remove_async(NULL, NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_file_size_async(NULL, NULL, NULL, NULL));
  cfs_dispatch_request(NULL, NULL, NULL, NULL);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_cancel_request(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_itr_init_async(NULL, NULL, NULL, NULL));

  cfs_runtime_destroy(rt);

#if defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_utf8_to_utf16("test", NULL, 0, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_utf16_to_utf8(L"test", NULL, 0, NULL));
#endif
  ASSERT_EQ(cfs_errc_success, cfs_mb_to_wide("test", NULL, 0, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_wide_to_mb(L"test", NULL, 0, NULL));

  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&p, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(NULL, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&empty_p, &cstr));

  cfs_path_clear(NULL);
  cfs_path_clear(&empty_p);

  cfs_path_swap(NULL, NULL);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_append(NULL, NULL));

  {
    cfs_path dummy_out = {0};
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_filename(NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_path_filename(&empty_p, &dummy_out));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_extension(NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_path_extension(&empty_p, &dummy_out));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_stem(NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_path_stem(&empty_p, &dummy_out));
  }

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_message_pipe_create(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_serialize_request(NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_deserialize_request(NULL, 0, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_spawn(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_create(0, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_map(NULL, NULL));
  cfs_shm_unmap(NULL, NULL);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_named_semaphore_create(NULL, 0, NULL));
  cfs_greenthread_scheduler_destroy(NULL);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_file(NULL, NULL, cfs_copy_options_none, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_absolute(NULL, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&empty_p, &b));

  {
    cfs_path tmp = {0};
    cfs_path_init(&tmp);
    ASSERT_EQ(cfs_errc_success, cfs_temp_directory_path(&tmp, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_current_path(&tmp, NULL));
    cfs_path_destroy(&tmp);
  }

  cfs_path_destroy(&p);
  cfs_path_destroy(&empty_p);
  PASS();
}

/**
 * \brief Test case for edge_cases_and_oom.
 * \return The test result.
 */
TEST edge_cases_and_oom(void) {
  cfs_path p, out;
  cfs_bool b;
  cfs_directory_iterator *it;
  cfs_recursive_directory_iterator *rit;
  cfs_error_code ec;
#if !defined(CFS_OS_WINDOWS)
  const cfs_directory_entry *entry;
#endif

  /* null checks */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_name(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_directory(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_relative_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_parent_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_filename(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_stem(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_extension(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_root_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_root_name(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_root_directory(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_relative_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_parent_path(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_filename(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_stem(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_has_extension(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_absolute(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_relative(NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_lexically_normal(NULL, NULL));

  /* empty paths */
  cfs_path_init(&p);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_relative_path(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_path(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_relative_path(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_parent_path(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_filename(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_stem(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_extension(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));

  /* lexically normal specific */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_assign(&p, CFS_STR("a/../b/./c/../../d/..")));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("../../..")));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("/a/..")));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("a/b/...")));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);

  /* oom tests */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_assign(&p, CFS_STR("/root/dir/file.ext")));

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_root_directory(&p, &out));
  g_cfs_malloc_fail = 0;

  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_root_path(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_relative_path(&p, &out));
  g_cfs_calloc_fail = 0;

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_parent_path(&p, &out));
  g_cfs_malloc_fail = 0;

  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_filename(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_stem(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_extension(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_lexically_normal(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_path_replace_extension(&p, CFS_STR("old")));
  g_cfs_calloc_fail = 0;

  ASSERT_EQ(cfs_errc_success,
            cfs_path_replace_filename(&p, CFS_STR("new.txt")));
  cfs_path_remove_filename(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("C:/root/dir")));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p, &b));

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("/C:")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR(".")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("..")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("C:/")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  cfs_path_destroy(&out);
  cfs_path_remove_filename(&p);
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("C:/root/")));
  cfs_path_remove_filename(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("C:/root/dir")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("/file.ext")));
  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_extension(&p, &out));
  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_stem(&p, &out));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_filename(&p, &out));
  g_cfs_calloc_fail = 0;

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("")));
  cfs_path_remove_filename(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("/")));
  cfs_path_remove_filename(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("//host")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  cfs_path_destroy(&out);
  cfs_path_remove_filename(&p);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("/")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  cfs_path_destroy(&out);
  cfs_path_remove_filename(&p);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR(".a")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("a")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("ab")));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR(".")));
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p, CFS_STR("..")));
  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &out));
  cfs_path_destroy(&out);

  {
    char fmt_buf[64];
    cfs_uintmax_t uval = (cfs_uintmax_t)12345;
    cfs_file_time_type sval = (cfs_file_time_type)-6789;
    CFS_SPRINTF_1_SAFE(fmt_buf, sizeof(fmt_buf), CFS_UNUM_FORMAT, uval);
    ASSERT_STR_EQ("12345", fmt_buf);
    CFS_SPRINTF_1_SAFE(fmt_buf, sizeof(fmt_buf), CFS_NUM_FORMAT, sval);
    ASSERT_STR_EQ("-6789", fmt_buf);
  }

  cfs_path_destroy(&p);

#if !defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("/")));
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_dir_itr_init(&p, &it, &ec));
    g_cfs_malloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_rec_dir_itr_init(&p, &rit, &ec));
    g_cfs_malloc_fail = 0;

    ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init(&p, &it, &ec));
    if (it) {
      while (cfs_dir_itr_next(it, &entry, &ec) == 0 && entry != NULL) {
      }
      ASSERT_EQ((const void *)NULL, (const void *)entry);
      ASSERT_EQ(cfs_errc_success, cfs_dir_itr_next(it, &entry, &ec));
      ASSERT_EQ((const void *)NULL, (const void *)entry);
      cfs_dir_itr_close(it);
    }
  }

  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("/this_dir_does_not_exist_123456")));
  ASSERT_NEQ(cfs_errc_success, cfs_dir_itr_init(&p, &it, &ec));
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_init(NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_next(NULL, NULL, NULL));
#endif

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("/")));
  ASSERT_EQ(cfs_errc_success, cfs_path_relative_path(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&p, &b));
  cfs_path_destroy(&p);

  {
    cfs_path p2 = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("C:/root/dir")));
    ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p2, &b));
    cfs_path_destroy(&p2);
  }
  {
    cfs_path p2 = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("/file.ext")));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_parent_path(&p2, &out));
    g_cfs_malloc_fail = 0;
    cfs_path_destroy(&p2);
  }
  {
    cfs_path p2 = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("/file.ext")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_replace_filename(
                  &p2, CFS_STR("very_long_name_to_exceed_capacity.txt")));
    g_cfs_realloc_fail = 0;
    cfs_path_destroy(&p2);
  }
  {
    cfs_path p2 = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("file")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_replace_extension(&p2, CFS_STR("ext")));
    g_cfs_realloc_fail = 0;
    cfs_path_destroy(&p2);
  }
  {
    cfs_path p2 = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("file")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_replace_extension(&p2, CFS_STR(".ext")));
    g_cfs_realloc_fail = 0;
    ASSERT_STR_EQ(CFS_STR("file"), p2.str);
    cfs_path_destroy(&p2);
  }

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR(".")));
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_dir_itr_init(&p, &it, &ec));
    g_cfs_malloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_rec_dir_itr_init(&p, &rit, &ec));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_rec_dir_itr_init(&p, &rit, &ec));
    g_cfs_malloc_fail = 0;
  }
  cfs_path_destroy(&p);

  PASS();
}

/**
 * \brief Tests multi-header coexistence (`NO_DISCARD` pre-definition and
 * before/after foreign `no_discard.h` inclusion).
 * \return The test result.
 */
TEST header_interoperability(void) {
  cfs_bool empty = cfs_false;

  ASSERT_EQ(cfs_errc_success, cfs_test_interop_predef(&empty));
  ASSERT_EQ(cfs_true, empty);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_test_interop_predef(NULL));

  ASSERT_EQ(cfs_errc_success, cfs_test_interop_before(&empty));
  ASSERT_EQ(cfs_false, empty);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_test_interop_before(NULL));

  ASSERT_EQ(cfs_errc_success, cfs_test_interop_after(&empty));
  ASSERT_EQ(cfs_false, empty);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_test_interop_after(NULL));

  PASS();
}

/**
 * \brief Covers all newly percolated OOM and error paths across `cfs.h`.
 * \return The test result.
 */
TEST additional_percolation_oom_coverage(void) {
  cfs_path p = {0}, p2 = {0}, out = {0};
  cfs_bool b = cfs_false;
  cfs_error_code ec;
  cfs_runtime_config cfg;
  cfs_runtime_t *rt = NULL;
  cfs_shm_segment *shm = NULL;
#if !defined(CFS_OS_WINDOWS)
  void *addr = NULL;
#endif
  void *buf = NULL;
  cfs_size_t sz = 0;
  cfs_request_t req;
  cfs_request_t *req_out = NULL;
  FILE *f = NULL;

  /* 1. Sync file_size_async on existing and non-existing files */
#if defined(_MSC_VER)
  if (fopen_s(&f, "test_async_sz.txt", "wb") != 0)
    f = NULL;
#else
  f = fopen("test_async_sz.txt", "wb");
#endif
  if (f) {
    fwrite("abcde", 1, 5, f);
    fclose(f);
    f = NULL;
  }
  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 0;
  cfg.ipc_path = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("test_async_sz.txt")));
  ASSERT_EQ(cfs_errc_success,
            cfs_file_size_async(rt, &p, dummy_async_callback, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_remove_async(rt, &p, NULL, NULL));
  ASSERT_EQ(cfs_errc_success,
            cfs_file_size_async(rt, &p, dummy_async_callback, NULL));

  /* 2. Async clone OOM on remove_async and dir_itr_init_async */
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_dir_itr_init_async(rt, &p, NULL, NULL));
  g_cfs_malloc_fail = 0;
  cfs_runtime_destroy(rt);
  cfs_path_destroy(&p);

  /* 3. Deserialize OOM on target_path and dest_path */
  memset(&req, 0, sizeof(req));
  req.opcode = cfs_opcode_copy_file;
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&req.target_path, CFS_STR("t_path")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&req.dest_path, CFS_STR("d_path")));
  ASSERT_EQ(cfs_errc_success, cfs_serialize_request(&req, &buf, &sz));
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_deserialize_request(buf, sz, &req_out));
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_deserialize_request(buf, sz, &req_out));
  g_cfs_malloc_fail = 0;
  cfs_free(buf);
  cfs_path_destroy(&req.target_path);
  cfs_path_destroy(&req.dest_path);

  /* 4. cfs_shm_map OOM */
  ASSERT_EQ(cfs_errc_success, cfs_shm_create(64, CFS_STR("shm_oom"), &shm));
#if !defined(CFS_OS_WINDOWS)
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_shm_map(shm, &addr));
  g_cfs_calloc_fail = 0;
#endif
  cfs_shm_destroy(shm);

  /* 5. cfs_path_stem OOM on "." and cfs_path_has_* OOM */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR(".")));
  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_stem(&p, &out));
  g_cfs_calloc_fail = 0;
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("/dir/sub/file.txt")));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_has_parent_path(&p, &b));
  g_cfs_malloc_fail = 0;
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_has_filename(&p, &b));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_has_stem(&p, &b));
  g_cfs_calloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_has_extension(&p, &b));
  g_cfs_calloc_fail = 0;
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_relative(&p, NULL));

  /* 6. cfs_path_lexically_normal & cfs_path_lexically_relative OOM */
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_lexically_normal(&p, &out));
  g_cfs_malloc_fail = 0;

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p2, CFS_STR("/dir/other/leaf")));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory,
            cfs_path_lexically_relative(&p, &p2, &out));
  g_cfs_malloc_fail = 0;
  cfs_path_destroy(&p2);
  cfs_path_destroy(&p);

  /* 7. cfs_absolute OOM on POSIX */
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("rel_child")));
  cfs_path_init(&out);
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_absolute(&p, &out, &ec));
  g_cfs_malloc_fail = 0;
  g_cfs_realloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_absolute(&p, &out, &ec));
  g_cfs_realloc_fail = 0;
  cfs_path_destroy(&out);
  cfs_path_destroy(&p);
#endif

  /* 8. Empty directory & 0-byte file in cfs_is_empty_path + OOMs */
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("temptydr")));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove_all(&p, &sz, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_is_empty_path(&p, &b, &ec));
    ASSERT_EQ(cfs_true, b);
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_is_empty_path(&p, &b, &ec));
#if !defined(CFS_OS_WINDOWS)
    g_cfs_malloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_is_empty_path(&p, &b, &ec));
#endif
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_success, cfs_remove(&p, &ec));
    cfs_path_destroy(&p);
  }

#if defined(_MSC_VER)
  if (fopen_s(&f, "tzerocov.txt", "wb") != 0)
    f = NULL;
#else
  f = fopen("tzerocov.txt", "wb");
#endif
  if (f) {
    fclose(f);
    f = NULL;
  }
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("tzerocov.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_is_empty_path(&p, &b, &ec));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_remove(&p, &ec));
  cfs_path_destroy(&p);

  /* 9. cfs_create_directories & cfs_remove_all OOMs */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("tcdoom1/tcdoom2/leaf")));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_create_directories(&p, &ec));
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_create_directories(&p, &ec));
  g_cfs_malloc_fail = 0;
  cfs_path_destroy(&p);

#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("trmoomdr")));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove_all(&p, &sz, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p, &ec));
#if defined(_MSC_VER)
    if (fopen_s(&f, "trmoomdr/item_with_very_long_filename_for_realloc.txt",
                "wb") != 0)
      f = NULL;
#elif defined(CFS_OS_DOS)
    f = fopen("trmoomdr/item1.txt", "wb");
#else
    f = fopen("trmoomdr/item_with_very_long_filename_for_realloc.txt", "wb");
#endif
    if (f) {
      fclose(f);
      f = NULL;
    }
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&p, &sz, &ec));
#if !defined(CFS_OS_WINDOWS)
    g_cfs_malloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&p, &sz, &ec));
    g_cfs_malloc_fail = 3;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&p, &sz, &ec));
#endif
    g_cfs_malloc_fail = 0;
#if !defined(CFS_OS_DOS)
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&p, &sz, &ec));
    g_cfs_realloc_fail = 0;
#endif
    ASSERT_EQ(cfs_errc_success, cfs_remove_all(&p, &sz, &ec));
    cfs_path_destroy(&p);
  }

  /* 10. cfs_copy_symlink error when destination already exists */
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
#if defined(_MSC_VER)
  if (fopen_s(&f, "test_cs_src.txt", "wb") != 0)
    f = NULL;
#else
  f = fopen("test_cs_src.txt", "wb");
#endif
  if (f) {
    fclose(f);
    f = NULL;
  }
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("test_cs_src.txt")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p2, CFS_STR("test_cs_lnk.txt")));
  remove("test_cs_lnk.txt");
  ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p, &p2, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_copy_symlink(&p2, &p, &ec));
  remove("test_cs_lnk.txt");
  remove("test_cs_src.txt");
  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);
#endif

  PASS();
}

/**
 * @brief Exercises lexical and string short-circuit boolean branches and edge
 * cases.
 * @return The test result.
 */
TEST exhaustive_branch_coverage(void) {
  cfs_path empty_null = {0};
  cfs_path empty_str = {0};
  cfs_path p = {0}, p2 = {0}, out = {0};
  cfs_bool b = cfs_false;
  cfs_char_t cbuf[16];
  cfs_char_t *gstr = NULL;

  cfs_path_init(&empty_null);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&empty_str, CFS_STR("")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("branch_a.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("branch_b.txt")));

  /* 1. Clone empty_null (src->str == NULL) */
  ASSERT_EQ(cfs_errc_success, cfs_path_clone(&out, &empty_null));
  cfs_path_destroy(&out);

  /* 2. All path decomposition / query functions with empty_str (p->str != NULL,
   * p->length == 0) */
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&empty_str, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_relative_path(&empty_str, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&empty_str, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_path(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_relative_path(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_parent_path(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_filename(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_stem(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_extension(&empty_str, &b));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&empty_str, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&empty_null, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&empty_null, &out));

  /* 3. cfs_path_stem OOM on no-dot filename */
  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_stem(&p2, &out));
  g_cfs_calloc_fail = 0;
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&out, CFS_STR("no_dot_file")));
  g_cfs_calloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_path_stem(&out, &empty_null));
  g_cfs_calloc_fail = 0;
  cfs_path_destroy(&out);
  cfs_path_init(&empty_null);

  /* 4. cfs_path_make_preferred & cfs_path_generic_string with empty_null */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_make_preferred(&empty_null));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_generic_string(&empty_null, &gstr));

  /* 5. cfs_path_append separator combinations & NULL source */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_append(&p, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("dir/")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&out, CFS_STR("leaf")));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("dir")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&out, CFS_STR("\\leaf")));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("\\leading")));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&out, &b));
  cfs_path_destroy(&out);

  /* 6. cfs_path_replace_filename(p, NULL) & cfs_path_replace_extension(p, NULL
   * / "" / ".ext") */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("dir/file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_replace_filename(&out, NULL));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_replace_extension(&out, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_path_replace_extension(&out, CFS_STR("")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_replace_extension(&empty_null, CFS_STR(".z")));
  cfs_path_destroy(&empty_null);
  cfs_path_init(&empty_null);
  cfs_path_destroy(&out);

  /* 7. cfs_path_lexically_relative edge cases */
  {
    cfs_path base_trail = {0}, sub_p = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&base_trail, CFS_STR("/a/b/")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&sub_p, CFS_STR("/a/b/c")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&base_trail, &sub_p, &out));
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&p, &empty_null, &out));
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&p, &empty_str, &out));
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_path_lexically_relative(&empty_null, &p, &out));
    cfs_path_destroy(&base_trail);
    cfs_path_destroy(&sub_p);
  }

  /* 8. String functions with NULL out / truncation */
  ASSERT_EQ(cfs_errc_success, cfs_strcpy(cbuf, CFS_STR("hi"), NULL));
  ASSERT_EQ(cfs_errc_success, cfs_strncpy(cbuf, CFS_STR("abcdef"), 3, NULL));
  cbuf[3] = CFS_CHAR('\0');
  ASSERT_EQ(cfs_errc_success, cfs_strcat(cbuf, CFS_STR("z"), NULL));
  ASSERT_EQ(cfs_errc_success, cfs_make_error_code_from_os(1, NULL));

  cfs_path_destroy(&empty_null);
  cfs_path_destroy(&empty_str);
  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);
  PASS();
}

/**
 * @brief Registers and runs OOM fault-injection, interop, and edge-case tests.
 */
SUITE(cfs_oom_edge_suite) {
  RUN_TEST(header_interoperability);
  RUN_TEST(exhaustive_branch_coverage);
  RUN_TEST(additional_percolation_oom_coverage);
  RUN_TEST(edge_cases_and_oom);
  RUN_TEST(missing_lines_coverage);
  RUN_TEST(branch_coverage_nulls);
  RUN_TEST(missing_lines_coverage_async);
  RUN_TEST(fix_last_missing);
  RUN_TEST(out_of_memory_precise);
  RUN_TEST(cover_everything);
  RUN_TEST(last_mile);
  RUN_TEST(extreme_edge_cases);
  RUN_TEST(out_of_memory);
}
