/**
 * \file test_fs_parity.c
 * \brief Exhaustive filesystem branch coverage, std::filesystem Phase 1-3
 * parity, and Phase 4 Win32 tests.
 */
/* clang-format off */
#include "test_common.h"
/* clang-format on */

/**
 * @brief Exercises runtime, IPC, and filesystem short-circuit boolean branches.
 * @return The test result.
 */
TEST exhaustive_branch_coverage_fs(void) {
  cfs_path empty_null = {0};
  cfs_path empty_str = {0};
  cfs_path p = {0}, p2 = {0}, out = {0};
  cfs_bool b = cfs_false;
  cfs_error_code ec;
  cfs_file_status fs;
  cfs_uintmax_t u = 0;
  cfs_size_t sz = 0;
  cfs_runtime_config cfg = {cfs_modality_sync, 0, NULL};
  cfs_runtime_t *rt = NULL;
  cfs_request_t *req = NULL;
  cfs_request_t *req_out = NULL;
  cfs_shm_segment *shm = NULL;
  cfs_named_semaphore *sem = NULL;
  cfs_directory_iterator *dit = NULL;
  cfs_recursive_directory_iterator *rdit = NULL;
  cfs_sandbox_config sbox = {0};
  void *buf = NULL;
  void *addr = NULL;
  int dummy_int = 0;
  FILE *f = NULL;

  cfs_path_init(&empty_null);
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&empty_str, CFS_STR("")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("branch_a.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("branch_b.txt")));

  /* 9. Runtime modes (async, thread_pool_size=0, pthread_create fail, sync
   * cancelled, poll callback=NULL) */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(&cfg, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, &rt, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, &rt, NULL));

  cfg.mode = cfs_modality_async;
  cfg.thread_pool_size = 0;
  cfg.ipc_path = NULL;
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS) &&                        \
    defined(CFS_MULTITHREADED)
  g_cfs_pthread_create_fail = 1;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
  g_cfs_pthread_create_fail = 0;
  cfs_runtime_destroy(rt);
#endif

  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove_async(rt, NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_file_size_async(rt, NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_itr_init_async(rt, NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_cancel_request(rt, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_set_sandbox(rt, NULL));
  cfs_dispatch_request(rt, NULL, NULL, NULL);
  ASSERT_EQ(cfs_errc_success, cfs_remove_async(rt, &p, NULL, NULL));
  test_sleep_ms(50);
  ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
  cfs_runtime_destroy(rt);

  cfg.mode = cfs_modality_sync;
  cfg.thread_pool_size = 0;
  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));

  /* Sync cancelled request + file_size with NULL/undersized buffer */
  ASSERT_EQ(cfs_errc_success, cfs_malloc(sizeof(cfs_request_t), (void **)&req));
  memset(req, 0, sizeof(*req));
  req->ref_count = 1;
  req->cancelled = cfs_true;
  cfs_dispatch_request(rt, req, NULL, NULL);

#if defined(_MSC_VER)
  if (fopen_s(&f, "branch_a.txt", "wb") != 0)
    f = NULL;
#else
  f = fopen("branch_a.txt", "wb");
#endif
  if (f) {
    fwrite("123", 1, 3, f);
    fclose(f);
  }
#if defined(_MSC_VER)
  if (fopen_s(&f, "branch_b.txt", "wb") != 0)
    f = NULL;
#else
  f = fopen("branch_b.txt", "wb");
#endif
  if (f) {
    fwrite("456", 1, 3, f);
    fclose(f);
  }

  ASSERT_EQ(cfs_errc_success, cfs_malloc(sizeof(cfs_request_t), (void **)&req));
  memset(req, 0, sizeof(*req));
  req->ref_count = 1;
  req->opcode = cfs_opcode_file_size;
  ASSERT_EQ(cfs_errc_success, cfs_path_clone(&req->target_path, &p));
  req->result_buffer = NULL;
  req->result_size = 0;
  cfs_dispatch_request(rt, req, NULL, NULL);

  ASSERT_EQ(cfs_errc_success, cfs_malloc(sizeof(cfs_request_t), (void **)&req));
  memset(req, 0, sizeof(*req));
  req->ref_count = 1;
  req->opcode = cfs_opcode_file_size;
  ASSERT_EQ(cfs_errc_success, cfs_path_clone(&req->target_path, &p));
  ASSERT_EQ(cfs_errc_success, cfs_malloc(1, &req->result_buffer));
  req->result_size = 1;
  cfs_dispatch_request(rt, req, NULL, NULL);
  cfs_runtime_destroy(rt);

  /* 10. Refcount > 1 release, IPC / SHM / Sem / Serialize / Deserialize
   * branches */
  ASSERT_EQ(cfs_errc_success, cfs_malloc(sizeof(cfs_request_t), (void **)&req));
  memset(req, 0, sizeof(*req));
  req->ref_count = 1;
  cfs_request_retain(req);
  cfs_request_release(req);
  cfs_request_release(req);

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_message_pipe_create(CFS_STR("p"), NULL));
  memset(&sbox, 0, sizeof(sbox));
  {
    cfs_request_t sreq;
    memset(&sreq, 0, sizeof(sreq));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(&sreq, NULL, &sz));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(&sreq, &buf, NULL));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(&dummy_int, sizeof(dummy_int), NULL));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(&dummy_int, 0, &req_out));
    ASSERT_EQ(cfs_errc_success,
              cfs_deserialize_request(&dummy_int, sizeof(dummy_int), &req_out));
    cfs_request_release(req_out);
  }
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_spawn(CFS_STR("x"), NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_create(16, NULL, &shm));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_create(16, CFS_STR("s"), NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_create(0, CFS_STR("s"), &shm));
  ASSERT_EQ(cfs_errc_success, cfs_shm_create(16, CFS_STR("s_ok"), &shm));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_map(shm, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_shm_map(shm, &addr));
#if !defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_shm_map(shm, &addr));
#else
  cfs_shm_unmap(shm, addr);
#endif
  cfs_shm_unmap(shm, NULL);
  cfs_shm_destroy(shm);

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_named_semaphore_create(CFS_STR("s"), 0, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_named_semaphore_create(NULL, 0, &sem));
  ASSERT_EQ(cfs_errc_success,
            cfs_named_semaphore_create(CFS_STR("s_zero"), 0, &sem));
  ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_try_wait(sem, &b));
  ASSERT_EQ(cfs_false, b);
  cfs_named_semaphore_destroy(sem);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_malloc(8, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_realloc(NULL, 8, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_calloc(1, 8, NULL));

  /* 11. Filesystem operations parameter combinations & status types */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_file_size(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_file_size(&empty_null, &u, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove(&empty_null, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_hard_link_count(&empty_null, &u, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_hard_link_count(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(&empty_null, (cfs_perms)0777,
                            cfs_perm_options_replace, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_equivalent(&empty_null, &p2, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_equivalent(&p, &empty_null, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_equivalent(&p, &p2, NULL, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_equivalent(&p, &p2, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  {
    cfs_path nonex = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&nonex, CFS_STR("nonex_eq_file.txt")));
    ASSERT_NEQ(cfs_errc_success, cfs_equivalent(&p, &nonex, &b, &ec));
    cfs_path_destroy(&nonex);
  }
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_read_symlink(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_read_symlink(&empty_null, &out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_absolute(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_canonical(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_file(&p, NULL, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_file(&empty_null, &p2, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_file(&p, &empty_null, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_copy_file(&p, &p2, cfs_copy_options_update_existing, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_current_path_set(&empty_null, &ec));

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_status(&empty_null, &fs, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_status(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_symlink_status(&empty_null, &fs, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_symlink_status(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_exists_path(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_exists_path(&empty_null, &b, &ec));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_empty_path(&empty_null, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_empty_path(&p, NULL, &ec));

  fs.type = cfs_file_type_none;
  ASSERT_EQ(cfs_errc_success, cfs_status_known(fs, &b));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_exists(fs, &b));
  ASSERT_EQ(cfs_false, b);
  ASSERT_EQ(cfs_errc_success, cfs_is_other(fs, &b));
  fs.type = cfs_file_type_block;
  ASSERT_EQ(cfs_errc_success, cfs_is_block_file(fs, &b));
  ASSERT_EQ(cfs_true, b);
  fs.type = cfs_file_type_fifo;
  ASSERT_EQ(cfs_errc_success, cfs_is_fifo(fs, &b));
  ASSERT_EQ(cfs_true, b);
  fs.type = cfs_file_type_socket;
  ASSERT_EQ(cfs_errc_success, cfs_is_socket(fs, &b));
  ASSERT_EQ(cfs_true, b);
  fs.type = cfs_file_type_symlink;
  ASSERT_EQ(cfs_errc_success, cfs_is_symlink(fs, &b));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_is_other(fs, &b));
  ASSERT_EQ(cfs_false, b);
  fs.type = cfs_file_type_directory;
  ASSERT_EQ(cfs_errc_success, cfs_is_directory(fs, &b));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_is_other(fs, &b));
  ASSERT_EQ(cfs_false, b);
  fs.type = cfs_file_type_regular;
  ASSERT_EQ(cfs_errc_success, cfs_is_regular_file(fs, &b));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_success, cfs_is_other(fs, &b));
  ASSERT_EQ(cfs_false, b);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_directory(&empty_null, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_directory(&empty_str, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directories(&empty_null, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_directories(&empty_str, &ec));
  /* cfs_create_directories when existing node is a regular file (st_ok &&
   * st.type != directory) */
  ASSERT_NEQ(cfs_errc_success, cfs_create_directories(&p, &ec));
  /* cfs_create_directories on single-level dir (parent.length == 0) */
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    cfs_path single_d = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&single_d, CFS_STR("tsngcdir")));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&single_d, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&single_d, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove_all(&single_d, NULL, &ec));
    cfs_path_destroy(&single_d);
  }

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_hard_link(&empty_null, &p2, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_hard_link(&p, &empty_null, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove_all(&empty_null, &sz, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove_all(&empty_str, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rename(&empty_null, &p2, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rename(&p, &empty_null, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_resize_file(&empty_null, 0, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_resize_file(&empty_str, 0, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_space(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_last_write_time(&p, NULL, &ec));

  /* 12. cfs_remove_all child append OOM, recursive child failure, and final
   * remove failure */
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    cfs_path rdir = {0}, rsub = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&rdir, CFS_STR("trmfull")));
#if defined(CFS_OS_DOS)
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&rsub, CFS_STR("trmfull/subchild")));
#else
    ASSERT_EQ(
        cfs_errc_success,
        cfs_path_init_str(
            &rsub, CFS_STR("trmfull/sub_very_long_child_directory_name")));
#endif
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove_all(&rdir, NULL, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&rsub, &ec));
#if !defined(CFS_OS_DOS)
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&rdir, &sz, &ec));
    g_cfs_realloc_fail = 0;
#endif
#if !defined(CFS_OS_WINDOWS)
    g_cfs_malloc_fail = 4;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_remove_all(&rdir, &sz, &ec));
    g_cfs_malloc_fail = 0;
#endif
    ASSERT_EQ(cfs_errc_success, cfs_remove_all(&rdir, &sz, &ec));

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    {
      cfs_path orig_cwd = {0}, dot_cur = {0};
      ASSERT_EQ(cfs_errc_success, cfs_current_path(&orig_cwd, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_create_directories(&rsub, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_current_path_set(&rsub, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&dot_cur, CFS_STR(".")));
      ASSERT_NEQ(cfs_errc_success, cfs_remove_all(&dot_cur, &sz, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_current_path_set(&orig_cwd, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&rdir, &sz, &ec));
      cfs_path_destroy(&dot_cur);
      cfs_path_destroy(&orig_cwd);
    }
#endif
    cfs_path_destroy(&rdir);
    cfs_path_destroy(&rsub);
  }

  /* 13. Directory iterator remaining branches */
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    cfs_path dot_p = {0};
    const cfs_directory_entry *en = NULL;
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&dot_p, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init(&dot_p, &dit, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_next(dit, NULL, &ec));
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_dir_itr_next(dit, &en, &ec));
    g_cfs_malloc_fail = 0;
    cfs_dir_itr_close(dit);

    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&dot_p, &rdit, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_pop(rdit, NULL));
    cfs_rec_dir_itr_close(rdit);
    cfs_path_destroy(&dot_p);
  }

  /* 14. Remaining lexical / has_* / st_dev / root-backslash branches */
  {
    cfs_path q = {0}, q2 = {0};
    cfs_path_remove_filename(&empty_null);
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("rel_no_ext")));
    ASSERT_EQ(cfs_errc_success, cfs_path_has_root_path(&q, &b));
    ASSERT_EQ(cfs_false, b);
    ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&q, &b));
    ASSERT_EQ(cfs_false, b);
    ASSERT_EQ(cfs_errc_success, cfs_path_has_parent_path(&q, &b));
    ASSERT_EQ(cfs_false, b);
    ASSERT_EQ(cfs_errc_success, cfs_path_has_extension(&q, &b));
    ASSERT_EQ(cfs_false, b);
    cfs_path_destroy(&q);

    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("/")));
    ASSERT_EQ(cfs_errc_success, cfs_path_has_relative_path(&q, &b));
    ASSERT_EQ(cfs_false, b);
    ASSERT_EQ(cfs_errc_success, cfs_path_has_filename(&q, &b));
    ASSERT_EQ(cfs_false, b);
    ASSERT_EQ(cfs_errc_success, cfs_path_has_stem(&q, &b));
    ASSERT_EQ(cfs_false, b);
    cfs_path_destroy(&q);

    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR(".x/..")));
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&q, &out));
    cfs_path_destroy(&out);
    cfs_path_destroy(&q);

    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("ab/..")));
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&q, &out));
    cfs_path_destroy(&out);
    cfs_path_destroy(&q);

    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("/..")));
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&q, &out));
    cfs_path_destroy(&out);
    cfs_path_destroy(&q);

    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("/a/x")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q2, CFS_STR("/a\\b\\c")));
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&q, &q2, &out));
    cfs_path_destroy(&out);
    cfs_path_destroy(&q);
    cfs_path_destroy(&q2);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("/dev/null")));
    ASSERT_EQ(cfs_errc_success, cfs_equivalent(&p, &q, &b, &ec));
    ASSERT_EQ(cfs_false, b);
    cfs_path_destroy(&q);
#if !defined(__CYGWIN__)
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&q, CFS_STR("\\")));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&q, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&q, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&q, &ec));
    cfs_path_destroy(&q);
#endif
#endif
  }

  ASSERT_EQ(cfs_errc_success, cfs_remove(&p, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_remove(&p2, &ec));
  cfs_path_destroy(&empty_null);
  cfs_path_destroy(&empty_str);
  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);
  PASS();
}

/**
 * \brief Comprehensive unit, branch, and OOM test suite for Phase 1-3 features.
 * \return The test result.
 */
TEST phase1_to_3_features(void) {
  cfs_error_code ec;
  const char *msg = NULL;
  int ei;
  wchar_t wbuf[32];
  char mbuf[32];
  cfs_size_t req_sz = 0;
  cfs_path p1 = {0}, p2 = {0}, p3 = {0}, out = {0};
  cfs_path_iterator pit;
  cfs_path_element pelem;
  cfs_bool has_el = cfs_false;
  cfs_file_status st;
  cfs_uintmax_t fsz = 0;
  cfs_file_time_type ft = 0;
  int cmp = 0;
  cfs_size_t rem_cnt = 0;

  /* 1. Error messages across all 80 enumerators + out-of-bounds */
  for (ei = -1; ei <= (int)cfs_errc_unknown_error + 2; ++ei) {
    ASSERT_EQ(cfs_errc_success, cfs_error_message((cfs_errc)ei, &msg));
    ASSERT(msg != NULL && msg[0] != '\0');
  }

  /* OS error mapping & errno == 0 fallback in cfs_record_last_error */
#if !defined(CFS_OS_WINDOWS)
  errno = 0;
  g_cfs_getcwd_fail = 1;
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_unknown_error, cfs_current_path(&out, &ec));
  g_cfs_getcwd_fail = 0;
  cfs_path_destroy(&out);
#endif

  /* CFS_REMOVE macro in sync & async runtime modes */
  ASSERT_EQ(cfs_errc_success, test_write_file("test_macro_rm1.txt", "abc"));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p1, CFS_STR("test_macro_rm1.txt")));
  ASSERT_EQ(cfs_errc_success, CFS_REMOVE(NULL, &p1, NULL, NULL));
  ASSERT_NEQ(cfs_errc_success, CFS_REMOVE(NULL, &p1, NULL, NULL));
  {
    cfs_runtime_config rcfg;
    cfs_runtime_t *rt = NULL;
    rcfg.mode = cfs_modality_sync;
    rcfg.thread_pool_size = 0;
    rcfg.ipc_path = NULL;
    ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&rcfg, &rt, &ec));
    ASSERT_EQ(cfs_errc_success, test_write_file("test_macro_rm1.txt", "abc"));
    ASSERT_EQ(cfs_errc_success, CFS_REMOVE(rt, &p1, NULL, NULL));
    cfs_runtime_destroy(rt);

    rcfg.mode = cfs_modality_async;
    rcfg.thread_pool_size = 1;
    ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&rcfg, &rt, &ec));
    ASSERT_EQ(cfs_errc_success, test_write_file("test_macro_rm1.txt", "abc"));
    ASSERT_EQ(cfs_errc_success, CFS_REMOVE(rt, &p1, NULL, NULL));
    test_sleep_ms(30);
    ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
    cfs_runtime_destroy(rt);
  }
  cfs_path_destroy(&p1);

  /* 2. Charset conversions: cfs_mb_to_wide & cfs_wide_to_mb all branches */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_mb_to_wide(NULL, wbuf, 32, &req_sz));
  ASSERT_EQ(0, req_sz);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_mb_to_wide(NULL, wbuf, 32, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_mb_to_wide("hello", NULL, 0, &req_sz));
  ASSERT_EQ(6, req_sz);
  ASSERT_EQ(cfs_errc_success, cfs_mb_to_wide("hello", wbuf, 0, NULL));
  ASSERT_EQ(cfs_errc_result_out_of_range,
            cfs_mb_to_wide("hello", wbuf, 3, &req_sz));
  ASSERT_EQ(cfs_errc_success, cfs_mb_to_wide("hello", wbuf, 32, NULL));

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_wide_to_mb(NULL, mbuf, 32, &req_sz));
  ASSERT_EQ(0, req_sz);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_wide_to_mb(NULL, mbuf, 32, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_wide_to_mb(L"hello", NULL, 0, &req_sz));
  ASSERT_EQ(6, req_sz);
  ASSERT_EQ(cfs_errc_success, cfs_wide_to_mb(L"hello", mbuf, 0, NULL));
  ASSERT_EQ(cfs_errc_result_out_of_range,
            cfs_wide_to_mb(L"hello", mbuf, 3, &req_sz));
  ASSERT_EQ(cfs_errc_success, cfs_wide_to_mb(L"hello", mbuf, 32, NULL));
  ASSERT_STR_EQ("hello", mbuf);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  {
    const char *prev_loc = setlocale(LC_CTYPE, NULL);
    char saved_loc[64];
    const char bad_utf8[] = {(char)0xFF, (char)0xFE, '\0'};
    wchar_t bad_wide[2];
    saved_loc[0] = '\0';
    if (prev_loc) {
      strncpy(saved_loc, prev_loc, sizeof(saved_loc) - 1);
      saved_loc[sizeof(saved_loc) - 1] = '\0';
    }
    if (setlocale(LC_CTYPE, "en_US.UTF-8") || setlocale(LC_CTYPE, "C.UTF-8") ||
        setlocale(LC_CTYPE, "UTF-8")) {
      ASSERT_EQ(cfs_errc_illegal_byte_sequence,
                cfs_mb_to_wide(bad_utf8, wbuf, 32, &req_sz));
      ASSERT_EQ(0, req_sz);
      ASSERT_EQ(cfs_errc_illegal_byte_sequence,
                cfs_mb_to_wide(bad_utf8, wbuf, 32, NULL));
    }
    ASSERT(setlocale(LC_CTYPE, "C") != NULL);
    bad_wide[0] = (wchar_t)0xD800u;
    bad_wide[1] = (wchar_t)0;
    ASSERT_EQ(cfs_errc_illegal_byte_sequence,
              cfs_wide_to_mb(bad_wide, mbuf, 32, &req_sz));
    ASSERT_EQ(0, req_sz);
    ASSERT_EQ(cfs_errc_illegal_byte_sequence,
              cfs_wide_to_mb(bad_wide, mbuf, 32, NULL));
    if (saved_loc[0] != '\0') {
      ASSERT(setlocale(LC_CTYPE, saved_loc) != NULL);
    } else {
      ASSERT(setlocale(LC_CTYPE, "C") != NULL);
    }
  }
#endif

  /* 3. cfs_path_iterator & component-wise cfs_path_compare */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_itr_init(&p1, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_itr_next(NULL, &pelem, &has_el));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_itr_next(&pit, NULL, &has_el));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_itr_next(&pit, &pelem, NULL));

  ASSERT_EQ(cfs_errc_success, cfs_path_itr_init(NULL, &pit));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_false, has_el);

  cfs_path_init(&p1);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_init(&p1, &pit));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_false, has_el);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("///")));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_init(&p1, &pit));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_true, has_el);
  ASSERT_EQ(1, pelem.length);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_false, has_el);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("/a//b//")));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_init(&p1, &pit));
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_true, has_el);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(1, pelem.length);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(1, pelem.length);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_true, has_el);
  ASSERT_EQ(0, pelem.length);
  ASSERT_EQ(cfs_errc_success, cfs_path_itr_next(&pit, &pelem, &has_el));
  ASSERT_EQ(cfs_false, has_el);

  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("a///b")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("a/b")));
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p1, &p2, &cmp));
  ASSERT_EQ(0, cmp);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("/a")));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("\\a")));
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p1, &p2, &cmp));
  ASSERT_EQ(0, cmp);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("aa")));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("ab")));
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p1, &p2, &cmp));
  ASSERT(cmp < 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p2, &p1, &cmp));
  ASSERT(cmp > 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("a")));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("aa")));
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p1, &p2, &cmp));
  ASSERT(cmp < 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p2, &p1, &cmp));
  ASSERT(cmp > 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p1, CFS_STR("/x")));
  ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p2, CFS_STR("ab")));
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p1, &p2, &cmp));
  ASSERT(cmp != 0);
  cfs_path_destroy(&p1);
  cfs_path_destroy(&p2);

  /* 4. cfs_status_from_mode & cfs_file_size on directory */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_status_from_mode(0, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode(0, &st));
  ASSERT_EQ(cfs_file_type_unknown, st.type);
#if !defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFREG, &st));
  ASSERT_EQ(cfs_file_type_regular, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFDIR, &st));
  ASSERT_EQ(cfs_file_type_directory, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFCHR, &st));
  ASSERT_EQ(cfs_file_type_character, st.type);
#if defined(S_IFLNK) && (S_IFLNK != 0)
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFLNK, &st));
  ASSERT_EQ(cfs_file_type_symlink, st.type);
#endif
#if defined(S_IFBLK) && (S_IFBLK != 0)
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFBLK, &st));
  ASSERT_EQ(cfs_file_type_block, st.type);
#endif
#if defined(S_IFIFO) && (S_IFIFO != 0)
  ASSERT_EQ(cfs_errc_success, cfs_status_from_mode((unsigned int)S_IFIFO, &st));
  ASSERT_EQ(cfs_file_type_fifo, st.type);
#endif
#if defined(S_IFSOCK) && (S_IFSOCK != 0)
  ASSERT_EQ(cfs_errc_success,
            cfs_status_from_mode((unsigned int)S_IFSOCK, &st));
  ASSERT_EQ(cfs_file_type_socket, st.type);
#endif
#endif

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p1, CFS_STR(".")));
  ASSERT_EQ(cfs_errc_is_a_directory, cfs_file_size(&p1, &fsz, &ec));
  ASSERT_EQ(cfs_errc_is_a_directory, ec.errc);
  cfs_path_destroy(&p1);

  /* 5. cfs_permissions (replace, add, remove, nofollow) & timestamps &
   * create_directory_attr */
  ASSERT_EQ(cfs_errc_success, test_write_file("tp3perm.txt", "hello"));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p1, CFS_STR("tp3perm.txt")));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(&p1, (cfs_perms)cfs_perms_owner_all,
                            (cfs_perm_options)64, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(&p1, (cfs_perms)cfs_perms_owner_all,
                            (cfs_perm_options)(cfs_perm_options_replace |
                                               cfs_perm_options_add),
                            &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_permissions(&p1, (cfs_perms)cfs_perms_owner_read,
                            cfs_perm_options_remove, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_permissions(
                &p1, (cfs_perms)(cfs_perms_owner_read | cfs_perms_owner_write),
                cfs_perm_options_add, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_permissions(
                &p1, (cfs_perms)(cfs_perms_owner_read | cfs_perms_owner_write),
                (cfs_perm_options)(cfs_perm_options_replace |
                                   cfs_perm_options_nofollow),
                &ec));

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("nexperm.txt")));
  ASSERT_NEQ(cfs_errc_success,
             cfs_permissions(&p2, (cfs_perms)cfs_perms_owner_read,
                             cfs_perm_options_add, &ec));
  ASSERT_NEQ(cfs_errc_success,
             cfs_permissions(&p2, (cfs_perms)cfs_perms_owner_read,
                             (cfs_perm_options)(cfs_perm_options_replace |
                                                cfs_perm_options_nofollow),
                             &ec));

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p3, CFS_STR("tp3psym.txt")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p3));
  ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p1, &p3, &ec));
  ASSERT_EQ(cfs_errc_operation_not_supported,
            cfs_permissions(&p3, (cfs_perms)cfs_perms_owner_all,
                            (cfs_perm_options)(cfs_perm_options_replace |
                                               cfs_perm_options_nofollow),
                            &ec));
  ASSERT_EQ(cfs_errc_success, cfs_remove(&p3, &ec));
  cfs_path_destroy(&p3);
#endif

  /* cfs_last_write_time_set */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_last_write_time_set(NULL, 100, &ec));
  cfs_path_init(&p3);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_last_write_time_set(&p3, 100, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_last_write_time_set(&p2, 100, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_last_write_time_set(&p1, (cfs_file_time_type)1700000000L, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_last_write_time(&p1, &ft, &ec));
#if !defined(CFS_OS_DOS)
  ASSERT_EQ((cfs_file_time_type)1700000000L, ft);
#endif

  /* cfs_create_directory_attr */
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_attr(NULL, &p1, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_attr(&p1, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_attr(&p3, &p1, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_attr(&p1, &p3, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_create_directory_attr(&p1, &p2, &ec));
  ASSERT_EQ(cfs_errc_not_a_directory, cfs_create_directory_attr(&p2, &p1, &ec));
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2)
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&p3, CFS_STR("tasrc_d")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p3));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p3, &ec));
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&out, CFS_STR("tadst_d")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&out));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory_attr(&out, &p3, &ec));
    ASSERT_NEQ(cfs_errc_success, cfs_create_directory_attr(&out, &p3, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&out, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&p3, &ec));
    cfs_path_destroy(&out);
  }
  cfs_path_destroy(&p3);

  /* cfs_temp_directory_path env chain & validation */
#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  {
    const char *old_td = getenv("TMPDIR");
    char saved_td[256];
    int had_td = 0;
    if (old_td) {
      had_td = 1;
      strncpy(saved_td, old_td, sizeof(saved_td) - 1);
      saved_td[sizeof(saved_td) - 1] = '\0';
    }
    setenv("TMPDIR", "", 1);
    setenv("TMP", ".", 1);
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_success, cfs_temp_directory_path(&out, &ec));
    setenv("TMPDIR", "tp3perm.txt", 1);
    ASSERT_EQ(cfs_errc_not_a_directory, cfs_temp_directory_path(&out, &ec));
    g_cfs_malloc_fail = 1;
    cfs_path_destroy(&out);
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_temp_directory_path(&out, &ec));
    g_cfs_malloc_fail = 0;
    unsetenv("TMP");
    if (had_td) {
      setenv("TMPDIR", saved_td, 1);
    } else {
      unsetenv("TMPDIR");
    }
    cfs_path_destroy(&out);
  }
#endif

  /* 6. cfs_weakly_canonical, cfs_relative, cfs_proximate, lexically_relative &
   * lexically_proximate + OOMs */
  cfs_path_init(&p3);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_weakly_canonical(&p1, NULL, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_weakly_canonical(&p3, &out, &ec));
  ASSERT_EQ(0, out.length);
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_weakly_canonical(&p1, &out, &ec));
  ASSERT(out.length > 0);
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_assign(&p3, CFS_STR("./missing_wc_a/../missing_wc_b/")));
  ASSERT_EQ(cfs_errc_success, cfs_weakly_canonical(&p3, &out, &ec));
  ASSERT(out.length > 0);
  cfs_path_destroy(&out);

  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&p3, &out, &ec));
  g_cfs_malloc_fail = 2;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&p3, &out, &ec));
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&p3, &out, &ec));
  g_cfs_malloc_fail = 4;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&p3, &out, &ec));
  g_cfs_malloc_fail = 0;
#if !defined(CFS_OS_WINDOWS)
  {
    cfs_path no_ex_rel = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&no_ex_rel, CFS_STR("no_such_wc_root/leaf")));
    g_cfs_getcwd_fail = 1;
    ASSERT_NEQ(cfs_errc_success, cfs_weakly_canonical(&no_ex_rel, &out, &ec));
    g_cfs_getcwd_fail = 0;
    g_cfs_malloc_fail = 3;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_weakly_canonical(&no_ex_rel, &out, &ec));
    g_cfs_malloc_fail = 0;
    cfs_path_destroy(&no_ex_rel);
  }
#endif

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_proximate(NULL, &p1, &out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_proximate(&p1, NULL, &out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_proximate(&p1, &p2, NULL, &ec));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_proximate(&p2, &p3, &out, &ec));
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_proximate(&p1, &p3, &out, &ec));
  g_cfs_malloc_fail = 0;

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_relative(&p1, NULL, &out, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_relative(&p1, &p2, NULL, &ec));
  g_cfs_malloc_fail = 1;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_relative(&p2, &p3, &out, &ec));
  g_cfs_malloc_fail = 3;
  ASSERT_EQ(cfs_errc_not_enough_memory, cfs_relative(&p1, &p3, &out, &ec));
  g_cfs_malloc_fail = 0;

  {
    cfs_path lr_a = {0}, lr_b = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&lr_a, CFS_STR("/a/b")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&lr_b, CFS_STR("c/d")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&lr_a, &lr_b, &out));
    ASSERT_EQ(0, out.length);
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_proximate(&lr_a, &lr_b, &out));
    ASSERT_STR_EQ(lr_a.str, out.str);
    cfs_path_destroy(&out);
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_lexically_proximate(&lr_a, &lr_b, &out));
    g_cfs_malloc_fail = 0;

    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_a, CFS_STR("a/./b/")));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_b, CFS_STR("a/c/../d/..")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&lr_a, &lr_b, &out));
    ASSERT_STR_EQ(CFS_STR("b"), out.str);
    cfs_path_destroy(&out);

    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_b, CFS_STR("../x")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&lr_a, &lr_b, &out));
    ASSERT_EQ(0, out.length);
    cfs_path_destroy(&out);

    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_a, CFS_STR("a/b")));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_b, CFS_STR("a/b")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_relative(&lr_a, &lr_b, &out));
    ASSERT_STR_EQ(CFS_STR("."), out.str);
    cfs_path_destroy(&out);

    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_a, CFS_STR("a/b/c")));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&lr_b, CFS_STR("a/d")));
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_path_lexically_relative(&lr_a, &lr_b, &out));
    ASSERT(out.str == NULL);
    g_cfs_realloc_fail = 0;
    cfs_path_destroy(&lr_a);
    cfs_path_destroy(&lr_b);
  }
  cfs_path_destroy(&p3);

  /* 7. cfs_copy_file & cfs_copy full semantics + OOMs */
  {
    cfs_path c_src = {0}, c_dst = {0}, c_dir1 = {0}, c_dir2 = {0}, c_sub = {0};
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&c_src, CFS_STR("tp3perm.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&c_dst, CFS_STR("tp3cdst.txt")));
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&c_dst));

    /* Self-copy error */
    ASSERT_EQ(cfs_errc_file_exists,
              cfs_copy_file(&c_src, &c_src, cfs_copy_options_overwrite_existing,
                            &ec));
    ASSERT_EQ(
        cfs_errc_file_exists,
        cfs_copy(&c_src, &c_src, cfs_copy_options_overwrite_existing, &ec));

    /* Directory source in copy_file & directory target in copy_file */
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&c_dir1, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_copy_file(&c_dir1, &c_dst, cfs_copy_options_none, &ec));
    ASSERT_EQ(cfs_errc_is_a_directory,
              cfs_copy_file(&c_src, &c_dir1, cfs_copy_options_none, &ec));
    cfs_path_destroy(&c_dir1);

    /* update_existing: newer dest skipped, older dest overwritten */
    ASSERT_EQ(cfs_errc_success,
              cfs_copy_file(&c_src, &c_dst, cfs_copy_options_none, &ec));
    ASSERT_EQ(
        cfs_errc_success,
        cfs_last_write_time_set(&c_src, (cfs_file_time_type)1700000000L, &ec));
    ASSERT_EQ(
        cfs_errc_success,
        cfs_last_write_time_set(&c_dst, (cfs_file_time_type)1700000500L, &ec));
    ASSERT_EQ(
        cfs_errc_success,
        cfs_copy_file(&c_src, &c_dst, cfs_copy_options_update_existing, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_last_write_time(&c_dst, &ft, &ec));
#if defined(CFS_OS_DOS)
    if (_osmajor >= 2)
#endif
    {
      ASSERT_EQ((cfs_file_time_type)1700000500L, ft);
    }

    ASSERT_EQ(
        cfs_errc_success,
        cfs_last_write_time_set(&c_src, (cfs_file_time_type)1700001000L, &ec));
    ASSERT_EQ(
        cfs_errc_success,
        cfs_copy_file(&c_src, &c_dst, cfs_copy_options_update_existing, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&c_dst, &ec));

    /* cfs_copy: directories_only on file */
    ASSERT_EQ(cfs_errc_success,
              cfs_copy(&c_src, &c_dst, cfs_copy_options_directories_only, &ec));

    /* cfs_copy: file -> file, OOMs, symlinks, hardlinks */
    g_cfs_malloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory,
              cfs_copy(&c_src, &c_dst, cfs_copy_options_none, &ec));
    g_cfs_malloc_fail = 0;
    ASSERT_EQ(cfs_errc_success,
              cfs_copy(&c_src, &c_dst, cfs_copy_options_none, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&c_dst, &ec));

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    ASSERT_EQ(
        cfs_errc_success,
        cfs_copy(&c_src, &c_dst, cfs_copy_options_create_hard_links, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_remove(&c_dst, &ec));
    ASSERT_EQ(cfs_errc_success,
              cfs_copy(&c_src, &c_dst, cfs_copy_options_create_symlinks, &ec));
    {
      cfs_path sym_dup = {0};
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&sym_dup, CFS_STR("test_p3_sym_dup.txt")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&sym_dup));
      ASSERT_EQ(
          cfs_errc_success,
          cfs_copy(&c_dst, &sym_dup, cfs_copy_options_skip_symlinks, &ec));
      ASSERT_EQ(
          cfs_errc_success,
          cfs_copy(&c_dst, &sym_dup, cfs_copy_options_copy_symlinks, &ec));
      ASSERT_EQ(
          cfs_errc_file_exists,
          cfs_copy(&c_dst, &sym_dup, cfs_copy_options_copy_symlinks, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove(&sym_dup, &ec));
      cfs_path_destroy(&sym_dup);
    }
    ASSERT_EQ(cfs_errc_success, cfs_remove(&c_dst, &ec));
#endif

    /* cfs_copy: directory tree (shallow & recursive & file into directory) */
#if defined(CFS_OS_DOS)
    if (_osmajor >= 2)
#endif
    {
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&c_dir1, CFS_STR("tp3csrc")));
      ASSERT_EQ(
          cfs_errc_success,
          cfs_path_init_str(&c_sub, CFS_STR("tp3csrc/nested_a/nested_b")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&c_dir2, CFS_STR("tp3cdst")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&c_dir1));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&c_dir2));
      ASSERT_EQ(cfs_errc_success, cfs_create_directories(&c_sub, &ec));
      ASSERT_EQ(cfs_errc_success, test_write_file("tp3csrc/top.txt", "top"));
      ASSERT_EQ(
          cfs_errc_success,
          test_write_file("tp3csrc/nested_a/nested_b/inner.txt", "inner"));

      /* Copy file into existing directory */
      ASSERT_EQ(cfs_errc_success,
                cfs_copy(&c_src, &c_sub, cfs_copy_options_none, &ec));
      g_cfs_calloc_fail = 1;
      ASSERT_EQ(
          cfs_errc_not_enough_memory,
          cfs_copy(&c_src, &c_sub, cfs_copy_options_overwrite_existing, &ec));
      g_cfs_calloc_fail = 0;
      g_cfs_malloc_fail = 1;
      ASSERT_EQ(
          cfs_errc_not_enough_memory,
          cfs_copy(&c_src, &c_sub, cfs_copy_options_overwrite_existing, &ec));
      g_cfs_malloc_fail = 0;
      g_cfs_realloc_fail = 1;
      ASSERT_EQ(
          cfs_errc_not_enough_memory,
          cfs_copy(&c_src, &c_sub, cfs_copy_options_overwrite_existing, &ec));
      g_cfs_realloc_fail = 0;

      /* Directory error branches */
      ASSERT_EQ(
          cfs_errc_is_a_directory,
          cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_create_symlinks, &ec));
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&c_dir1, &c_src, cfs_copy_options_none, &ec));

      /* Shallow copy & recursive copy */
      ASSERT_EQ(cfs_errc_success,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_none, &ec));
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_none, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));

      ASSERT_EQ(
          cfs_errc_success,
          cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_directories_only, &ec));
      ASSERT_EQ(cfs_errc_success,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));

      /* OOMs inside directory cfs_copy */
#if !defined(CFS_OS_WINDOWS)
      g_cfs_malloc_fail = 1;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      g_cfs_malloc_fail = 0;
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));
      g_cfs_malloc_fail = 2;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      g_cfs_malloc_fail = 0;
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));
      g_cfs_malloc_fail = 3;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      g_cfs_malloc_fail = 0;
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));
      g_cfs_realloc_fail = 1;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      g_cfs_realloc_fail = 0;
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));
      g_cfs_realloc_fail = 2;
      ASSERT_EQ(cfs_errc_not_enough_memory,
                cfs_copy(&c_dir1, &c_dir2, cfs_copy_options_recursive, &ec));
      g_cfs_realloc_fail = 0;
      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir2, &rem_cnt, &ec));
#endif

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
      {
        cfs_path c_f1 = {0};
        ASSERT_EQ(cfs_errc_success,
                  cfs_path_init_str(&c_f1, CFS_STR("/dev/null")));
        ASSERT_EQ(cfs_errc_operation_not_supported,
                  cfs_copy(&c_f1, &c_dst, cfs_copy_options_none, &ec));
        cfs_path_destroy(&c_f1);
      }
#endif

      ASSERT_EQ(cfs_errc_success, cfs_remove_all(&c_dir1, &rem_cnt, &ec));
    }
    cfs_path_destroy(&c_src);
    cfs_path_destroy(&c_dst);
    cfs_path_destroy(&c_dir1);
    cfs_path_destroy(&c_dir2);
    cfs_path_destroy(&c_sub);
  }

  ASSERT_EQ(cfs_errc_success, cfs_remove(&p1, &ec));
  {
    cfs_path empty_s = {0}, null_s = {0}, pa = {0}, pb = {0};
    cfs_path_init(&null_s);
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&empty_s, CFS_STR("")));

    /* Empty non-NULL string branches */
    ASSERT_EQ(cfs_errc_success, cfs_path_itr_init(&empty_s, &pit));
    ASSERT_EQ(cfs_errc_success, cfs_weakly_canonical(&empty_s, &out, &ec));
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_permissions(&empty_s, (cfs_perms)cfs_perms_owner_all,
                              cfs_perm_options_replace, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_last_write_time_set(&empty_s, 100, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_create_directory_attr(&empty_s, &empty_s, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&pa, CFS_STR(".")));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_create_directory_attr(&pa, &empty_s, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_proximate(&null_s, &pa, &out, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_relative(&null_s, &pa, &out, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_copy(&pa, NULL, cfs_copy_options_none, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_copy(&null_s, &pa, cfs_copy_options_none, &ec));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_copy(&pa, &null_s, cfs_copy_options_none, &ec));

    /* cfs_path_compare: shorter vs longer element list & '/' vs 'x' */
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pa, CFS_STR("/usr/local")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&pb, CFS_STR("/usr/local/bin")));
    ASSERT_EQ(cfs_errc_success, cfs_path_compare(&pa, &pb, &cmp));
    ASSERT(cmp < 0);
    ASSERT_EQ(cfs_errc_success, cfs_path_compare(&pb, &pa, &cmp));
    ASSERT(cmp > 0);
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pa, CFS_STR("/a")));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pb, CFS_STR("x/a")));
    ASSERT_EQ(cfs_errc_success, cfs_path_compare(&pa, &pb, &cmp));
    ASSERT(cmp != 0);

    /* cfs_weakly_canonical: root '/' + missing children & realloc OOMs */
    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&pa, CFS_STR("/nonexistent_wc_root_1/sub_2")));
    ASSERT_EQ(cfs_errc_success, cfs_weakly_canonical(&pa, &out, &ec));
    cfs_path_destroy(&out);
    g_cfs_realloc_fail = 1;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&pa, &out, &ec));
    g_cfs_realloc_fail = 2;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&pa, &out, &ec));
    g_cfs_realloc_fail = 3;
    ASSERT_EQ(cfs_errc_not_enough_memory, cfs_weakly_canonical(&pa, &out, &ec));
    g_cfs_realloc_fail = 0;

    /* cfs_path_lexically_relative & proximate edge cases */
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pa, CFS_STR("a/b")));
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pb, CFS_STR("a/dd/.x/..y")));
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&pa, &pb, &out));
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pb, CFS_STR("/abs")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_lexically_proximate(&empty_s, &pb, &out));
    ASSERT_EQ(0, out.length);
    cfs_path_destroy(&out);

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
    /* cfs_temp_directory_path nonexistent TMPDIR */
    {
      const char *old_td = getenv("TMPDIR");
      char saved_td[256];
      int had_td = 0;
      if (old_td) {
        had_td = 1;
        strncpy(saved_td, old_td, sizeof(saved_td) - 1);
        saved_td[sizeof(saved_td) - 1] = '\0';
      }
      setenv("TMPDIR", "nonexistent_tmp_dir_99999", 1);
      cfs_path_init(&out);
      ASSERT_EQ(cfs_errc_not_a_directory, cfs_temp_directory_path(&out, &ec));
      cfs_path_destroy(&out);
      if (had_td) {
        setenv("TMPDIR", saved_td, 1);
      } else {
        unsetenv("TMPDIR");
      }
    }

    /* cfs_copy_file !out_f + cfs_copy remaining symlink/overwrite/dir branches
     */
    ASSERT_EQ(cfs_errc_success,
              test_write_file("test_p3_extra_src.txt", "extra"));
    ASSERT_EQ(cfs_errc_success,
              test_write_file("test_p3_extra_dst.txt", "old"));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&pa, CFS_STR("test_p3_extra_src.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&pb, CFS_STR("no_such_dir_xyz/out.txt")));
    ASSERT_NEQ(cfs_errc_success,
               cfs_copy_file(&pa, &pb, cfs_copy_options_none, &ec));

    ASSERT_EQ(cfs_errc_success,
              cfs_path_assign(&pb, CFS_STR("test_p3_extra_dst.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_copy(&pa, &pb, cfs_copy_options_overwrite_existing, &ec));

    {
      cfs_path sym_p = {0}, d1 = {0}, d2 = {0}, brk_sym = {0};
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&sym_p, CFS_STR("test_p3_extra_sym.txt")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&sym_p));
      ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&pa, &sym_p, &ec));
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&sym_p, &pb, cfs_copy_options_create_symlinks, &ec));
      ASSERT_EQ(cfs_errc_success, test_cleanup_path(&pb));
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&sym_p, &pb, cfs_copy_options_create_symlinks, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_remove(&sym_p, &ec));

      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&d1, CFS_STR("test_p3_ex_d1")));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&d2, CFS_STR("test_p3_ex_d2")));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d1));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d2));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&d1, &ec));
      ASSERT_EQ(cfs_errc_success, cfs_create_directory(&d2, &ec));
      ASSERT_EQ(cfs_errc_success, test_write_file("test_p3_ex_d1/f.txt", "1"));
      ASSERT_EQ(cfs_errc_success, test_write_file("test_p3_ex_d2/f.txt", "2"));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_init_str(&brk_sym, CFS_STR("test_p3_ex_d1/dangling")));
      ASSERT_EQ(cfs_errc_success, cfs_path_assign(&pb, CFS_STR("missing_tgt")));
      ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&pb, &brk_sym, &ec));

      /* Existing to_dir OOMs at dir_itr_init, dir_itr_next, child_from,
       * child_to
       */
      for (ei = 1; ei <= 8; ++ei) {
        g_cfs_malloc_fail = ei;
        ASSERT_NEQ(cfs_errc_success,
                   cfs_copy(&d1, &d2, cfs_copy_options_none, &ec));
        g_cfs_malloc_fail = 0;
      }
      for (ei = 1; ei <= 6; ++ei) {
        g_cfs_realloc_fail = ei;
        ASSERT_NEQ(cfs_errc_success,
                   cfs_copy(&d1, &d2, cfs_copy_options_none, &ec));
        g_cfs_realloc_fail = 0;
      }

      /* Shallow & recursive copy hit dangling (!child_ok) & existing
       * destination error */
      ASSERT_EQ(cfs_errc_file_exists,
                cfs_copy(&d1, &d2, cfs_copy_options_none, &ec));
      ASSERT_NEQ(cfs_errc_success,
                 cfs_copy(&d1, &d2, cfs_copy_options_recursive, &ec));
      ASSERT_EQ(cfs_errc_success,
                cfs_path_assign(&pb, CFS_STR("no_such_parent_xyz/sub_dst")));
      ASSERT_NEQ(cfs_errc_success,
                 cfs_copy(&d1, &pb, cfs_copy_options_none, &ec));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d1));
      ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d2));
      cfs_path_destroy(&sym_p);
      cfs_path_destroy(&d1);
      cfs_path_destroy(&d2);
      cfs_path_destroy(&brk_sym);
    }
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&pa));
#endif
    cfs_path_destroy(&empty_s);
    cfs_path_destroy(&null_s);
    cfs_path_destroy(&pa);
    cfs_path_destroy(&pb);
  }
  cfs_path_destroy(&p1);
  cfs_path_destroy(&p2);
  PASS();
}

/**
 * \brief Cross-platform & Windows Win32 native parity tests (Phase 4).
 * \return The test result.
 */
TEST phase4_windows_parity(void) {
  cfs_path f_orig = {0}, f_hl = {0}, f_other = {0}, f_ren = {0};
  cfs_path d_src = {0}, sym_f = {0}, sym_d = {0}, out = {0}, missing = {0};
  cfs_error_code ec;
  cfs_uintmax_t nlink = 0, sz = 0;
  cfs_bool eq = cfs_false;
  cfs_space_info spc;
  cfs_file_status st;
  cfs_errc rc;

  ASSERT_EQ(cfs_errc_success, test_write_file("tp4orig.txt", "hello_world"));
  ASSERT_EQ(cfs_errc_success, test_write_file("tp4oth.txt", "different"));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&f_orig, CFS_STR("tp4orig.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&f_hl, CFS_STR("tp4hl.txt")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&f_other, CFS_STR("tp4oth.txt")));
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&missing, CFS_STR("tp4miss.txt")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&f_hl));

  /* Distinct files on same drive must NOT be equivalent */
  ASSERT_EQ(cfs_errc_success, cfs_equivalent(&f_orig, &f_other, &eq, &ec));
  ASSERT_EQ(cfs_false, eq);

  /* Hard link creation, link count == 2, and equivalence == true */
  ASSERT_EQ(cfs_errc_success, cfs_hard_link_count(&f_orig, &nlink, &ec));
  ASSERT_EQ((cfs_uintmax_t)1, nlink);
#if defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_operation_not_supported,
            cfs_create_hard_link(&f_orig, &f_hl, &ec));
#else
  ASSERT_EQ(cfs_errc_success, cfs_create_hard_link(&f_orig, &f_hl, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_hard_link_count(&f_orig, &nlink, &ec));
  ASSERT_EQ((cfs_uintmax_t)2, nlink);
  ASSERT_EQ(cfs_errc_success, cfs_equivalent(&f_orig, &f_hl, &eq, &ec));
  ASSERT_EQ(cfs_true, eq);
  ASSERT_EQ(cfs_errc_success, cfs_remove(&f_hl, &ec));
#endif

  /* Resize file: grow & shrink */
  ASSERT_EQ(cfs_errc_success, cfs_resize_file(&f_orig, 4096, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_file_size(&f_orig, &sz, &ec));
  ASSERT_EQ((cfs_uintmax_t)4096, sz);
  ASSERT_EQ(cfs_errc_success, cfs_resize_file(&f_orig, 3, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_file_size(&f_orig, &sz, &ec));
  ASSERT_EQ((cfs_uintmax_t)3, sz);
  ASSERT_NEQ(cfs_errc_success, cfs_resize_file(&missing, 10, &ec));

  /* Atomic rename over an existing destination file */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&f_ren, CFS_STR("tp4oth.txt")));
#if defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&f_ren));
#endif
  ASSERT_EQ(cfs_errc_success, cfs_rename(&f_orig, &f_ren, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_file_size(&f_ren, &sz, &ec));
  ASSERT_EQ((cfs_uintmax_t)3, sz);

  /* cfs_space on a regular file path & nonexistent path */
  ASSERT_EQ(cfs_errc_success, cfs_space(&f_ren, &spc, &ec));
  ASSERT(spc.capacity > 0);
  ASSERT_NEQ(cfs_errc_success, cfs_space(&missing, &spc, &ec));

  /* cfs_canonical: nonexistent must fail, existing must succeed */
  cfs_path_init(&out);
  ASSERT_NEQ(cfs_errc_success, cfs_canonical(&missing, &out, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_canonical(&f_ren, &out, &ec));
  ASSERT(out.length > 0);
  cfs_path_destroy(&out);

  /* Symlink status & symlink creation/reading */
  ASSERT_NEQ(cfs_errc_success, cfs_symlink_status(&missing, &st, &ec));
  ASSERT_EQ(cfs_file_type_not_found, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_symlink_status(&f_ren, &st, &ec));
  ASSERT_EQ(cfs_file_type_regular, st.type);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&sym_f, CFS_STR("tp4symf.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&d_src, CFS_STR("tp4dsrc")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&sym_d, CFS_STR("tp4symd")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&sym_f));
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2) {
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d_src));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&sym_d));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&d_src, &ec));
  }
#else
  ASSERT_EQ(cfs_errc_success, test_cleanup_all(&d_src));
  ASSERT_EQ(cfs_errc_success, test_cleanup_all(&sym_d));
  ASSERT_EQ(cfs_errc_success, cfs_create_directory(&d_src, &ec));
#endif

  rc = cfs_create_symlink(&f_ren, &sym_f, &ec);
  if (rc == cfs_errc_success) {
    ASSERT_EQ(cfs_errc_success, cfs_symlink_status(&sym_f, &st, &ec));
    ASSERT_EQ(cfs_file_type_symlink, st.type);
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_success, cfs_read_symlink(&sym_f, &out, &ec));
    ASSERT(out.length > 0);
    cfs_path_destroy(&out);
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&sym_f));
  }
  rc = cfs_create_directory_symlink(&d_src, &sym_d, &ec);
  if (rc == cfs_errc_success) {
    ASSERT_EQ(cfs_errc_success, cfs_symlink_status(&sym_d, &st, &ec));
    ASSERT_EQ(cfs_file_type_symlink, st.type);
    ASSERT_EQ(cfs_errc_success, test_cleanup_path(&sym_d));
  }
  cfs_path_init(&out);
  ASSERT_NEQ(cfs_errc_success, cfs_read_symlink(&f_ren, &out, &ec));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&d_src));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&f_ren));
  cfs_path_destroy(&f_orig);
  cfs_path_destroy(&f_hl);
  cfs_path_destroy(&f_other);
  cfs_path_destroy(&f_ren);
  cfs_path_destroy(&d_src);
  cfs_path_destroy(&sym_f);
  cfs_path_destroy(&sym_d);
  cfs_path_destroy(&missing);
  PASS();
}

/**
 * @brief Registers and runs filesystem branch coverage, Phase 1-3, and Phase 4
 * tests.
 */
SUITE(cfs_fs_parity_suite) {
  RUN_TEST(phase4_windows_parity);
  RUN_TEST(phase1_to_3_features);
  RUN_TEST(exhaustive_branch_coverage_fs);
}
