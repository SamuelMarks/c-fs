/**
 * \file test_main.c
 * \brief Shared test helpers, cleanup regression suite, and main greatest.h
 * test runner.
 */
/* clang-format off */
#include "test_common.h"
/* clang-format on */

/** @brief Counter of completed asynchronous callbacks during tests. */
int test_completed_ops = 0;

/** @brief Counter tracking OOM handler invocations during tests. */
int g_oom_handler_called = 0;

/*
 * \brief Callback function for asynchronous tests.
 * \param req Pointer to the asynchronous request.
 * \param user_data Opaque pointer to user data.
 */
void async_callback(cfs_request_t *req, void *user_data) {
  if (req != user_data) {
    test_completed_ops++;
  } else {
    test_completed_ops++;
  }
}

/*
 * \brief Dummy greenthread function for testing.
 * \param arg Opaque pointer to thread arguments.
 */
void dummy_greenthread(void *arg) {
  if (arg != NULL) {
    return;
  }
}

/*
 * \brief Test OOM handler callback.
 */
void test_oom_handler_cb(void) { g_oom_handler_called++; }

/*
 * \brief Dummy asynchronous callback for testing.
 * \param req Request pointer.
 * \param user_data User context pointer.
 */
void dummy_async_callback(cfs_request_t *req, void *user_data) {
  if (req != NULL && user_data != NULL) {
    return;
  }
}

/*
 * \brief Helper to create a small text file for unit tests.
 * \param name Path string.
 * \param body Null-terminated content.
 * \return `cfs_errc_success` on success, or `cfs_errc_io_error` on failure.
 */
CFS_NO_DISCARD cfs_errc test_write_file(const char *name, const char *body) {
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

/*
 * \brief Callback counting completed Phase 6 async requests.
 * \param req Completed request.
 * \param ud Pointer to `int` counter.
 */
void phase6_async_cb(cfs_request_t *req, void *ud) {
  int *cnt = (int *)ud;
  if (cnt)
    (*cnt)++;
  if (req && req->opcode == cfs_opcode_dir_itr_init && req->result_buffer &&
      req->user_data == (void *)&cnt) {
    /* Optional harvest path */
  }
}

/*
 * \brief Callback harvesting and closing `cfs_directory_iterator *` from
 * `cfs_dir_itr_init_async`.
 * \param req Completed request.
 * \param ud Pointer to `int` counter.
 */
void phase6_harvest_itr_cb(cfs_request_t *req, void *ud) {
  int *cnt = (int *)ud;
  if (cnt)
    (*cnt)++;
  if (req && req->result_buffer &&
      req->result_size >= sizeof(cfs_directory_iterator *)) {
    cfs_directory_iterator *it = NULL;
    CFS_MEMCPY_SAFE(&it, sizeof(it), req->result_buffer, sizeof(it));
    if (it) {
      cfs_dir_itr_close(it);
      it = NULL;
      CFS_MEMCPY_SAFE(req->result_buffer, req->result_size, &it, sizeof(it));
    }
  }
}

/*
 * \brief Removes a test file or empty directory if present, tolerating absent
 * or read-only cleanup targets while percolating unexpected errors.
 * \param p Path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
CFS_NO_DISCARD cfs_errc test_cleanup_path(const cfs_path *p) {
  cfs_errc rc = cfs_remove(p, NULL);
  if (rc == cfs_errc_no_such_file_or_directory ||
      rc == cfs_errc_permission_denied ||
      rc == cfs_errc_operation_not_supported) {
    return cfs_errc_success;
  }
  return rc;
}

/*
 * \brief Recursively removes a test directory tree if present, tolerating
 * absent or unsupported DOS 1.25 targets while percolating unexpected errors.
 * \param p Root path to clean up.
 * \return `cfs_errc_success` if removed or absent, else the underlying error.
 */
CFS_NO_DISCARD cfs_errc test_cleanup_all(const cfs_path *p) {
  cfs_errc rc = cfs_remove_all(p, NULL, NULL);
  if (rc == cfs_errc_no_such_file_or_directory ||
      rc == cfs_errc_permission_denied ||
      rc == cfs_errc_operation_not_supported) {
    return cfs_errc_success;
  }
  return rc;
}

/*
 * \brief Callback recording the completed request's `cfs_errc` into
 * `user_data`.
 * \param req Completed request pointer.
 * \param user_data Pointer to a `cfs_errc` variable receiving
 * `req->error.errc`.
 */
void record_req_errc_cb(cfs_request_t *req, void *user_data) {
  cfs_errc *out_rc = (cfs_errc *)user_data;
  if (out_rc && req) {
    *out_rc = req->error.errc;
  }
}

/*
 * \brief Green-thread test worker function incrementing a counter and yielding.
 * \param arg Pointer to `int` counter.
 */
void phase6_gt_worker(void *arg) {
  int *v = (int *)arg;
  cfs_errc rc = cfs_greenthread_yield();
  if (rc == cfs_errc_success && v)
    (*v) += 10;
  rc = cfs_greenthread_yield();
  if (rc != cfs_errc_success && v)
    *v = -1;
}

/*
 * \brief Sleeps for the specified number of milliseconds.
 * \param ms Duration in milliseconds.
 */
void test_sleep_ms(int ms) {
#if defined(CFS_OS_WINDOWS)
  Sleep((unsigned long)ms);
#elif defined(CFS_OS_DOS)
  if (ms < -9999) {
    cfs_path dummy_p = {0};
    test_completed_ops = g_oom_handler_called;
    async_callback(NULL, NULL);
    dummy_greenthread(NULL);
    test_oom_handler_cb();
    dummy_async_callback(NULL, NULL);
    if (test_write_file("", "") == cfs_errc_success) {
      test_completed_ops = 0;
    }
    if (test_cleanup_path(&dummy_p) == cfs_errc_success &&
        test_cleanup_all(&dummy_p) == cfs_errc_success) {
      test_completed_ops = 0;
    }
    record_req_errc_cb(NULL, NULL);
    phase6_async_cb(NULL, NULL);
    phase6_harvest_itr_cb(NULL, NULL);
    phase6_gt_worker(NULL);
  }
#else
  usleep((unsigned int)ms * 1000);
#endif
}

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS) &&                        \
    defined(CFS_MULTITHREADED)
/*
 * \brief Helper thread sleeping briefly before posting a named semaphore.
 * \param arg Pointer to `cfs_named_semaphore`.
 * \return NULL on success, non-NULL on error.
 */
void *phase6_sem_poster_thread(void *arg) {
  cfs_named_semaphore *s = (cfs_named_semaphore *)arg;
  cfs_errc rc;
  test_sleep_ms(15);
  rc = cfs_named_semaphore_post(s);
  return (rc == cfs_errc_success) ? NULL : arg;
}
#endif

/**
 * \brief Regression tests for resource cleanup, error-state preservation,
 * retained request reference counts, and output-pointer zeroing.
 * \return The test result.
 */
TEST cleanup_audit_regressions(void) {
  cfs_error_code ec;
  cfs_uintmax_t aligned_sentinel = 0;
  int k;

  /* 1. cfs_runtime_set_sandbox OOM preserves prior sandbox_root confinement,
   * and cfs_runtime_init populates ec across all failure stages */
  {
    cfs_runtime_config cfg;
    cfs_runtime_t *rt = NULL;
    cfs_sandbox_config sbox;
    cfs_sandbox_config sbox_fail;
    cfs_path p_sbox = {0};
    cfs_path p_outside = {0};
    cfs_errc req_rc = cfs_errc_success;

    ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, &rt, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument, ec.errc);

    cfg.mode = cfs_modality_message_passing;
    cfg.thread_pool_size = 1;
    cfg.ipc_path = NULL;
    for (k = 1; k <= 4; ++k) {
      g_cfs_malloc_fail = k;
      if (cfs_runtime_init(&cfg, &rt, &ec) != cfs_errc_success) {
        ASSERT(rt == NULL);
        ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
      } else {
        cfs_runtime_destroy(rt);
        rt = NULL;
      }
      g_cfs_malloc_fail = 0;
    }
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    g_cfs_pipe_fail = 1;
    ASSERT_EQ(cfs_errc_io_error, cfs_runtime_init(&cfg, &rt, &ec));
    g_cfs_pipe_fail = 0;
    ASSERT(rt == NULL);
    ASSERT_EQ(cfs_errc_io_error, ec.errc);
#endif

    ASSERT_EQ(cfs_errc_success, test_write_file("tclnout.txt", "out"));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&p_outside, CFS_STR("tclnout.txt")));
#if defined(CFS_OS_DOS)
    if (_osmajor >= 2)
#endif
    {
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_sbox, CFS_STR("tclnsbx")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_sbox));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p_sbox, &ec));

      cfg.mode = cfs_modality_sync;
      cfg.thread_pool_size = 1;
      cfg.ipc_path = NULL;
      ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

      memset(&sbox, 0, sizeof(sbox));
      ASSERT_EQ(cfs_errc_success, cfs_path_clone(&sbox.root_chroot, &p_sbox));
      ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));

      req_rc = cfs_errc_success;
      ASSERT_EQ(cfs_errc_success,
                cfs_status_async(rt, &p_outside, record_req_errc_cb, &req_rc));
      ASSERT_EQ(cfs_errc_permission_denied, req_rc);

      memset(&sbox_fail, 0, sizeof(sbox_fail));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&sbox_fail.root_chroot,
                                  CFS_STR("tclnsbx/nonexistent_child")));
      g_cfs_realloc_fail = 1;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_runtime_set_sandbox(rt, &sbox_fail));
      g_cfs_realloc_fail = 0;

      /* Prior sandbox_root must still be active and block p_outside */
      req_rc = cfs_errc_success;
      ASSERT_EQ(cfs_errc_success,
                cfs_status_async(rt, &p_outside, record_req_errc_cb, &req_rc));
      ASSERT_EQ(cfs_errc_permission_denied, req_rc);

      /* Pre-cancelled request in cfs_modality_sync reports operation_canceled
       */
      {
        cfs_request_t *sync_can = NULL;
        ASSERT_EQ(cfs_errc_success,
                  cfs_malloc(sizeof(cfs_request_t), (void **)&sync_can));
        memset(sync_can, 0, sizeof(*sync_can));
        sync_can->opcode = cfs_opcode_exists;
        sync_can->ref_count = 1;
        sync_can->cancelled = cfs_true;
        req_rc = cfs_errc_success;
        cfs_dispatch_request(rt, sync_can, record_req_errc_cb, &req_rc);
        ASSERT_EQ(cfs_errc_operation_canceled, req_rc);
      }

      cfs_path_destroy(&sbox_fail.root_chroot);
      cfs_path_destroy(&sbox.root_chroot);
      cfs_runtime_destroy(rt);
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_sbox));
      cfs_path_destroy(&p_sbox);
    }

    /* 2. cfs_request_retain, zero ref_count, & message_passing poll cleanup */
    {
      cfs_runtime_t *rt_q = NULL;
      cfs_request_t *req_zero = NULL;
      cfs_request_t *req_ret = NULL;
      cfs_request_t *req_can = NULL;

      cfg.mode = cfs_modality_singlethread;
      cfg.thread_pool_size = 1;
      cfg.ipc_path = NULL;
      ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt_q, &ec));

      /* Zero ref_count normalized to 1 on dispatch */
      ASSERT_EQ(cfs_errc_success,
                cfs_malloc(sizeof(cfs_request_t), (void **)&req_zero));
      memset(req_zero, 0, sizeof(*req_zero));
      req_zero->opcode = cfs_opcode_exists;
      ASSERT_EQ(cfs_errc_success,
                cfs_path_clone(&req_zero->target_path, &p_outside));
      req_rc = cfs_errc_unknown_error;
      cfs_dispatch_request(rt_q, req_zero, record_req_errc_cb, &req_rc);
      ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_q));
      ASSERT_EQ(cfs_errc_success, req_rc);

      /* Retained request (ref_count == 2) survives queue push + poll */
      ASSERT_EQ(cfs_errc_success,
                cfs_malloc(sizeof(cfs_request_t), (void **)&req_ret));
      memset(req_ret, 0, sizeof(*req_ret));
      req_ret->opcode = cfs_opcode_exists;
      req_ret->ref_count = 1;
      ASSERT_EQ(cfs_errc_success,
                cfs_path_clone(&req_ret->target_path, &p_outside));
      cfs_request_retain(req_ret);
      ASSERT_EQ(2, req_ret->ref_count);
      req_rc = cfs_errc_unknown_error;
      cfs_dispatch_request(rt_q, req_ret, record_req_errc_cb, &req_rc);
      ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_q));
      ASSERT_EQ(cfs_errc_success, req_rc);
      ASSERT_EQ(1, req_ret->ref_count);
      ASSERT_EQ(cfs_errc_success, req_ret->error.errc);
      cfs_request_release(req_ret);

      /* Pre-cancelled retained request preserves cancelled state across queue
       */
      ASSERT_EQ(cfs_errc_success,
                cfs_malloc(sizeof(cfs_request_t), (void **)&req_can));
      memset(req_can, 0, sizeof(*req_can));
      req_can->opcode = cfs_opcode_exists;
      req_can->ref_count = 1;
      req_can->cancelled = cfs_true;
      cfs_request_retain(req_can);
      req_rc = cfs_errc_success;
      cfs_dispatch_request(rt_q, req_can, record_req_errc_cb, &req_rc);
      ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_q));
      ASSERT_EQ(cfs_errc_operation_canceled, req_rc);
      ASSERT_EQ(cfs_true, req_can->cancelled);
      cfs_request_release(req_can);

      cfs_runtime_destroy(rt_q);

      /* message_passing poll preserves OOM vs I/O errors & recovers framing */
      cfg.mode = cfs_modality_message_passing;
      cfg.thread_pool_size = 1;
      cfg.ipc_path = NULL;
      for (k = 1; k <= 3; ++k) {
        cfs_runtime_t *rt_mp = NULL;
        ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt_mp, &ec));
        req_rc = cfs_errc_success;
        ASSERT_EQ(
            cfs_errc_success,
            cfs_exists_async(rt_mp, &p_outside, record_req_errc_cb, &req_rc));
        g_cfs_malloc_fail = k;
        ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_mp));
        g_cfs_malloc_fail = 0;
        ASSERT_EQ(cfs_errc_not_enough_memory, req_rc);

        /* Follow-up request on the SAME runtime/pipe still succeeds cleanly */
        req_rc = cfs_errc_unknown_error;
        ASSERT_EQ(
            cfs_errc_success,
            cfs_exists_async(rt_mp, &p_outside, record_req_errc_cb, &req_rc));
        ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_mp));
        ASSERT_EQ(cfs_errc_success, req_rc);
        cfs_runtime_destroy(rt_mp);
      }
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
      {
        cfs_runtime_t *rt_mp_io = NULL;
        ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt_mp_io, &ec));
        req_rc = cfs_errc_success;
        ASSERT_EQ(cfs_errc_success,
                  cfs_exists_async(rt_mp_io, &p_outside, record_req_errc_cb,
                                   &req_rc));
        /* Send writes header (1) + body (2); recv header fails on read (3) */
        g_cfs_rw_fail = 3;
        ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt_mp_io));
        g_cfs_rw_fail = 0;
        ASSERT_EQ(cfs_errc_io_error, req_rc);
        cfs_runtime_destroy(rt_mp_io);
      }
#endif
    }

    /* 3. cfs_message_pipe_recv multi-chunk (>64B) OOM drain & read-fail break
     */
    {
      cfs_message_pipe *mp = NULL;
      char big_msg[100];
#if !defined(CFS_OS_DOS)
      const char follow_msg[] = "after_oom_ok";
#endif
      void *rbuf = NULL;
      cfs_size_t rsz = 0;

      memset(big_msg, 'A', sizeof(big_msg) - 1);
      big_msg[sizeof(big_msg) - 1] = '\0';
      ASSERT_EQ(cfs_errc_success,
                cfs_message_pipe_create(CFS_STR("cln_mp"), &mp));
      ASSERT_EQ(cfs_errc_success,
                cfs_message_pipe_send(mp, big_msg, sizeof(big_msg)));
      g_cfs_malloc_fail = 1;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_message_pipe_recv(mp, &rbuf, &rsz));
      g_cfs_malloc_fail = 0;
      ASSERT(rbuf == NULL);
      ASSERT_EQ(0, (int)rsz);

#if !defined(CFS_OS_DOS)
      /* OS pipe payload was drained; next message must decode cleanly */
      ASSERT_EQ(cfs_errc_success,
                cfs_message_pipe_send(mp, follow_msg, sizeof(follow_msg)));
      ASSERT_EQ(cfs_errc_success, cfs_message_pipe_recv(mp, &rbuf, &rsz));
      ASSERT_EQ(sizeof(follow_msg), rsz);
      ASSERT_STR_EQ(follow_msg, (const char *)rbuf);
      cfs_free(rbuf);
      rbuf = NULL;
#else
      /* On DOS in-memory queue, failed recv leaves the head message intact */
      ASSERT_EQ(cfs_errc_success, cfs_message_pipe_recv(mp, &rbuf, &rsz));
      ASSERT_EQ(sizeof(big_msg), rsz);
      ASSERT_STR_EQ(big_msg, (const char *)rbuf);
      cfs_free(rbuf);
      rbuf = NULL;
#endif

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
      /* Drain loop break when underlying pipe read fails on 2nd drain chunk */
      ASSERT_EQ(cfs_errc_success,
                cfs_message_pipe_send(mp, big_msg, sizeof(big_msg)));
      g_cfs_malloc_fail = 1;
      g_cfs_rw_fail = 3;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_message_pipe_recv(mp, &rbuf, &rsz));
      g_cfs_malloc_fail = 0;
      g_cfs_rw_fail = 0;
#endif
      cfs_message_pipe_destroy(mp);
    }

    /* 4. cfs_dir_entry_refresh resets stale status on error & cfs_dir_itr_next
     * clears partial path and populates ec on append OOM */
    {
      cfs_directory_entry dentry;
      cfs_dir_entry_init(&dentry);
      ASSERT_EQ(cfs_errc_success,
                cfs_dir_entry_assign(&dentry, &p_outside, &ec));
      ASSERT_EQ(cfs_file_type_regular, dentry.status.type);

      /* OOM in cfs_dir_entry_replace_filename preserves path & cached status */
      g_cfs_realloc_fail = 1;
      ASSERT_EQ(
          cfs_errc_not_enough_memory,
          cfs_dir_entry_replace_filename(
              &dentry, CFS_STR("very_long_replacement_filename_oom.txt"), &ec));
      g_cfs_realloc_fail = 0;
      ASSERT_STR_EQ(CFS_STR("tclnout.txt"), dentry.path.str);
      ASSERT_EQ(cfs_file_type_regular, dentry.status.type);

      ASSERT_EQ(
          cfs_errc_success,
          cfs_path_assign(&dentry.path, CFS_STR("tclnout.txt/invalid_child")));
      {
        cfs_errc ref_rc = cfs_dir_entry_refresh(&dentry, &ec);
        ASSERT_NEQ(cfs_file_type_regular, dentry.status.type);
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
        ASSERT_EQ(cfs_errc_not_a_directory, ref_rc);
        ASSERT_EQ(cfs_file_type_none, dentry.status.type);
        ASSERT_EQ(cfs_file_type_none, dentry.symlink_status.type);
#else
        ASSERT(ref_rc == cfs_errc_success ||
               ref_rc == cfs_errc_not_a_directory);
#endif
      }
      cfs_dir_entry_destroy(&dentry);
    }

#if defined(CFS_OS_DOS)
    if (_osmajor >= 2)
#endif
    {
      cfs_path p_cdir = {0};
      cfs_directory_iterator *dit = NULL;
      const cfs_directory_entry *den = NULL;
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_cdir, CFS_STR("tclndir")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_cdir));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p_cdir, &ec));
      ASSERT_EQ(cfs_errc_success, test_write_file("tclndir/entry123.txt", "x"));
      ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init(&p_cdir, &dit, &ec));
      g_cfs_realloc_fail = 1;
      ASSERT_EQ(cfs_errc_not_enough_memory, cfs_dir_itr_next(dit, &den, &ec));
      g_cfs_realloc_fail = 0;
      ASSERT(den == NULL);
      ASSERT_EQ(cfs_errc_not_enough_memory, ec.errc);
      cfs_dir_itr_close(dit);
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_cdir));
      cfs_path_destroy(&p_cdir);
    }

    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_outside));
    cfs_path_destroy(&p_outside);
  }

  /* 5. cfs_absolute, cfs_proximate, cfs_relative, cfs_path_replace_filename, &
   * cfs_path_replace_extension strong OOM rollback / cleanup */
  {
    cfs_path rel_p = {0};
    cfs_path abs_out = {0};
    cfs_path fn_p = {0};
    cfs_path ext_p = {0};
    cfs_path uninit_out;

    ASSERT_EQ(
        cfs_errc_success,
        cfs_path_init_str(
            &rel_p,
            CFS_STR("long_relative_segment_for_cfs_absolute_append_oom_test")));
    for (k = 1; k <= 3; ++k) {
      cfs_path_init(&abs_out);
      g_cfs_realloc_fail = k;
      if (cfs_absolute(&rel_p, &abs_out, &ec) != cfs_errc_success) {
        ASSERT(abs_out.str == NULL);
        ASSERT_EQ(0, (int)abs_out.length);
      } else {
        cfs_path_destroy(&abs_out);
      }
      g_cfs_realloc_fail = 0;
    }

    /* cfs_proximate & cfs_relative initialize out safely on early failure */
    memset(&uninit_out, 0x5A, sizeof(uninit_out));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_proximate(&rel_p, &rel_p, &uninit_out, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT(uninit_out.str == NULL);
    ASSERT_EQ(0, (int)uninit_out.length);

    memset(&uninit_out, 0x5A, sizeof(uninit_out));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_relative(&rel_p, &rel_p, &uninit_out, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT(uninit_out.str == NULL);
    ASSERT_EQ(0, (int)uninit_out.length);
    cfs_path_destroy(&rel_p);

    /* cfs_path_replace_filename strong OOM rollback (NULL str & non-NULL str)
     */
    cfs_path_init(&fn_p);
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_replace_filename(&fn_p, CFS_STR("replacement.txt")));
    g_cfs_malloc_fail = 0;
    ASSERT(fn_p.str == NULL);
    ASSERT_EQ(0, (int)fn_p.length);

    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&fn_p, CFS_STR("dir/old.txt")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(
        cfs_errc_not_enough_memory,
        cfs_path_replace_filename(&fn_p, CFS_STR("very_long_replacement.txt")));
    g_cfs_realloc_fail = 0;
    ASSERT_EQ(11, (int)fn_p.length);
    ASSERT_STR_EQ(CFS_STR("dir/old.txt"), fn_p.str);
    cfs_path_destroy(&fn_p);

    /* cfs_path_replace_extension on empty_null with NULL replacement */
    cfs_path_init(&ext_p);
    ASSERT_EQ(cfs_errc_success, cfs_path_replace_extension(&ext_p, NULL));
    ASSERT(ext_p.str == NULL);

    /* Without leading dot: strong OOM guarantee preserves "stem.a" unchanged */
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&ext_p, CFS_STR("stem.a")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(
        cfs_errc_not_enough_memory,
        cfs_path_replace_extension(&ext_p, CFS_STR("long_replacement_ext")));
    g_cfs_realloc_fail = 0;
    ASSERT_EQ(6, (int)ext_p.length);
    ASSERT_STR_EQ(CFS_STR("stem.a"), ext_p.str);

    /* With leading dot: strong OOM guarantee preserves "stem.a" unchanged */
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&ext_p, CFS_STR("stem.a")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(
        cfs_errc_not_enough_memory,
        cfs_path_replace_extension(&ext_p, CFS_STR(".long_replacement_ext")));
    g_cfs_realloc_fail = 0;
    ASSERT_EQ(6, (int)ext_p.length);
    ASSERT_STR_EQ(CFS_STR("stem.a"), ext_p.str);

    /* Without leading dot: normal success path inserts '.' automatically */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_replace_extension(&ext_p, CFS_STR("bak")));
    ASSERT_STR_EQ(CFS_STR("stem.bak"), ext_p.str);
    cfs_path_destroy(&ext_p);
  }

  /* 6. Output double-pointers zeroed to NULL on validation/allocation error */
  {
    cfs_message_pipe *bad_pipe = (cfs_message_pipe *)(void *)&aligned_sentinel;
    void *bad_buf = (void *)&aligned_sentinel;
    cfs_size_t bad_sz = (cfs_size_t)99;
    cfs_request_t dummy_req;
    cfs_request_t *bad_req = (cfs_request_t *)(void *)&aligned_sentinel;
    cfs_process_t *bad_proc = (cfs_process_t *)(void *)&aligned_sentinel;
    cfs_shm_segment *bad_shm = (cfs_shm_segment *)(void *)&aligned_sentinel;
    void *bad_addr = (void *)&aligned_sentinel;
    cfs_named_semaphore *bad_sem =
        (cfs_named_semaphore *)(void *)&aligned_sentinel;
    cfs_greenthread_t *bad_gt = (cfs_greenthread_t *)(void *)&aligned_sentinel;
    cfs_greenthread_scheduler *bad_sched =
        (cfs_greenthread_scheduler *)(void *)&aligned_sentinel;
    const cfs_path *bad_epath =
        (const cfs_path *)(const void *)&aligned_sentinel;
    const cfs_directory_entry *bad_entry =
        (const cfs_directory_entry *)(const void *)&aligned_sentinel;

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_message_pipe_create(NULL, &bad_pipe));
    ASSERT(bad_pipe == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_message_pipe_recv(NULL, &bad_buf, &bad_sz));
    ASSERT(bad_buf == NULL);
    ASSERT_EQ(0, (int)bad_sz);

    memset(&dummy_req, 0, sizeof(dummy_req));
    bad_buf = (void *)&aligned_sentinel;
    bad_sz = (cfs_size_t)77;
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(NULL, &bad_buf, &bad_sz));
    ASSERT(bad_buf == NULL);
    ASSERT_EQ(0, (int)bad_sz);
    bad_sz = (cfs_size_t)77;
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(&dummy_req, NULL, &bad_sz));
    ASSERT_EQ(0, (int)bad_sz);
    bad_buf = (void *)&aligned_sentinel;
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(&dummy_req, &bad_buf, NULL));
    ASSERT(bad_buf == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(NULL, 0, &bad_req));
    ASSERT(bad_req == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_spawn(NULL, &bad_proc));
    ASSERT(bad_proc == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_shm_create(0, CFS_STR("x"), &bad_shm));
    ASSERT(bad_shm == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_map(NULL, &bad_addr));
    ASSERT(bad_addr == NULL);
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_map(NULL, NULL));

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_named_semaphore_create(NULL, 0, &bad_sem));
    ASSERT(bad_sem == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_entry_path(NULL, &bad_epath));
    ASSERT(bad_epath == NULL);

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_dir_itr_next(NULL, &bad_entry, &ec));
    ASSERT(bad_entry == NULL);
    bad_entry = (const cfs_directory_entry *)(const void *)&aligned_sentinel;
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_rec_dir_itr_next(NULL, &bad_entry, &ec));
    ASSERT(bad_entry == NULL);
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_next(NULL, NULL, &ec));

    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_greenthread_spawn(dummy_greenthread, NULL, &bad_gt));
    g_cfs_malloc_fail = 0;
    ASSERT(bad_gt == NULL);

    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_greenthread_scheduler_init(&bad_sched));
    g_cfs_malloc_fail = 0;
    ASSERT(bad_sched == NULL);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    /* cfs_copy_file fwrite error unlinks partial destination & sets ec;
     * dangling symlink copy onto existing target & cyclic symlink dir iteration
     */
    {
      cfs_path p_csrc = {0};
      cfs_path p_cdst = {0};
      cfs_path p_dng = {0};
      cfs_path p_mtgt = {0};
      cfs_path p_ldir = {0};
      cfs_path p_lsym = {0};
      cfs_path p_lself = {0};
      cfs_directory_iterator *lit = NULL;
      const cfs_directory_entry *len_ent = NULL;
      cfs_bool dst_ex = cfs_true;

      ASSERT_EQ(cfs_errc_success, test_write_file("tcfwsrc.txt", "payload"));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_csrc, CFS_STR("tcfwsrc.txt")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_cdst, CFS_STR("tcfwdst.txt")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_cdst));
      g_cfs_fwrite_fail = 1;
      ASSERT_EQ(cfs_errc_io_error,
                cfs_copy_file(&p_csrc, &p_cdst, cfs_copy_options_none, &ec));
      g_cfs_fwrite_fail = 0;
      ASSERT_EQ(cfs_errc_io_error, ec.errc);
      ASSERT_EQ(cfs_errc_success, cfs_exists_path(&p_cdst, &dst_ex, &ec));
      ASSERT_EQ(cfs_false, dst_ex);

      /* Dangling symlink copied onto existing file hits cfs_query_equivalent
       * non-success path and returns cfs_errc_file_exists */
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_dng, CFS_STR("tcfdng.sym")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_mtgt, CFS_STR("tcfmiss.txt")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_dng));
      ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_mtgt, &p_dng, &ec));
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&p_dng, &p_csrc, cfs_copy_options_copy_symlinks, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove(&p_dng, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove(&p_csrc, &ec));

      /* Directory containing self-referencing symlink yields entry with
       * status.type == cfs_file_type_none when refresh returns ELOOP */
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_ldir, CFS_STR("tclnldir")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_lsym, CFS_STR("tclnldir/loopsym")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&p_lself, CFS_STR("loopsym")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_ldir));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p_ldir, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p_lself, &p_lsym, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init(&p_ldir, &lit, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_dir_itr_next(lit, &len_ent, &ec));
      ASSERT(len_ent != NULL);
      ASSERT_EQ(cfs_file_type_symlink, len_ent->symlink_status.type);
      ASSERT_EQ(cfs_file_type_none, len_ent->status.type);
      cfs_dir_itr_close(lit);
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p_ldir));

      cfs_path_destroy(&p_lself);
      cfs_path_destroy(&p_lsym);
      cfs_path_destroy(&p_ldir);
      cfs_path_destroy(&p_mtgt);
      cfs_path_destroy(&p_dng);
      cfs_path_destroy(&p_cdst);
      cfs_path_destroy(&p_csrc);
    }
#endif
  }

  PASS();
}

/**
 * @brief Registers and runs cleanup audit regression tests.
 */
SUITE(cfs_regression_suite) { RUN_TEST(cleanup_audit_regressions); }

/** @brief Instantiates greatest.h global test runner definitions. */
GREATEST_MAIN_DEFS();

/**
 * \brief Main entry point for the modular c-fs test suite.
 * \param argc Number of command-line arguments.
 * \param argv Array of command-line argument strings.
 * \return Exit status code.
 */
int main(int argc, char **argv) {
  GREATEST_MAIN_BEGIN();
  RUN_SUITE(cfs_regression_suite);
  RUN_SUITE(cfs_dir_async_suite);
  RUN_SUITE(cfs_fs_parity_suite);
  RUN_SUITE(cfs_oom_edge_suite);
  RUN_SUITE(cfs_core_suite);
  GREATEST_MAIN_END();
}
