/**
 * \file test_core_ops.c
 * \brief Core path, string, memory, error, iterator, IPC, and file operation
 * tests.
 */
/* clang-format off */
#include "test_common.h"
/* clang-format on */

/**
 * \brief Test case for path_initialization.
 * \return The test result.
 */
TEST path_initialization(void) {
  cfs_path p = {0};
  cfs_path_init(&p);
  {
    cfs_bool empty;
    ASSERT_EQ(cfs_errc_success, cfs_path_is_empty(&p, &empty));
    ASSERT_EQ(1, empty);
  }

  ASSERT_EQ(
      cfs_errc_success,
      cfs_path_init_str(&p, CFS_STR("test") PATH_SEP_STR CFS_STR("path")));
  {
    cfs_bool empty;
    ASSERT_EQ(cfs_errc_success, cfs_path_is_empty(&p, &empty));
    ASSERT_EQ(0, empty);
  }
  {
    const cfs_char_t *c_str;
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&p, &c_str));
    ASSERT_EQ(
        cfs_errc_success,
        cfs_strcmp(CFS_STR("test") PATH_SEP_STR CFS_STR("path"), c_str, &cmp));
    ASSERT_EQ(0, cmp);
  }

  cfs_path_destroy(&p);
  {
    cfs_bool empty;
    ASSERT_EQ(cfs_errc_success, cfs_path_is_empty(&p, &empty));
    ASSERT_EQ(1, empty);
  }
  PASS();
}

/**
 * \brief Test case for path_appending.
 * \return The test result.
 */
TEST path_appending(void) {
  cfs_path p = {0};
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dir")));
  ASSERT_EQ(cfs_errc_success, cfs_path_append(&p, CFS_STR("file.txt")));

  {
    const cfs_char_t *c_str;
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&p, &c_str));
    ASSERT_EQ(cfs_errc_success,
              cfs_strcmp(CFS_STR("dir") PATH_SEP_STR CFS_STR("file.txt"), c_str,
                         &cmp));
    ASSERT_EQ(0, cmp);
  }

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for root_path_decomposition.
 * \return The test result.
 */
TEST root_path_decomposition(void) {
  cfs_path p = {0}, out = {0};
  cfs_bool b;
  int cmp;
  const cfs_char_t *cstr;

  cfs_path_init(&out);

#if defined(CFS_OS_WINDOWS) || defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("C:\\Windows")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("C:"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &b));
  ASSERT_EQ(1, b);
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("\\Windows")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR(""), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &b));
  ASSERT_EQ(0, b);
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("\\\\server\\share\\file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success,
            cfs_strcmp(cstr, CFS_STR("\\\\server\\share"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("\\"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &b));
  ASSERT_EQ(1, b);
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("\\\\?\\C:\\file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("\\\\?\\C:"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("\\\\.\\COM1")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("\\\\.\\COM1"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);
  cfs_path_destroy(&p);
#else
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("/usr/bin")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR(""), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("/"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &b));
  ASSERT_EQ(1, b);
  cfs_path_destroy(&p);
#endif

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("/usr/bin")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(cstr, CFS_STR("/"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&p);
#else
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("\\\\server\\share\\file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&p, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&out, &cstr));
  ASSERT_EQ(cfs_errc_success,
            cfs_strcmp(cstr, CFS_STR("\\\\server\\share\\"), &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_destroy(&p);
#endif

  cfs_path_destroy(&out);
  PASS();
}

/**
 * \brief Test case for path_decomposition.
 * \return The test result.
 */
TEST path_decomposition(void) {
  cfs_path p = {0}, res = {0};
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("dir") PATH_SEP_STR CFS_STR("subdir")
                                      PATH_SEP_STR CFS_STR("file.txt")));

  ASSERT_EQ(cfs_errc_success, cfs_path_filename(&p, &res));
  {
    const cfs_char_t *c_str;
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&res, &c_str));
    ASSERT_EQ(cfs_errc_success, cfs_strcmp(CFS_STR("file.txt"), c_str, &cmp));
    ASSERT_EQ(0, cmp);
  }
  cfs_path_destroy(&res);

  ASSERT_EQ(cfs_errc_success, cfs_path_extension(&p, &res));
  {
    const cfs_char_t *c_str;
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&res, &c_str));
    ASSERT_EQ(cfs_errc_success, cfs_strcmp(CFS_STR(".txt"), c_str, &cmp));
    ASSERT_EQ(0, cmp);
  }
  cfs_path_destroy(&res);

  ASSERT_EQ(cfs_errc_success, cfs_path_stem(&p, &res));
  {
    const cfs_char_t *c_str;
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_path_c_str(&res, &c_str));
    ASSERT_EQ(cfs_errc_success, cfs_strcmp(CFS_STR("file"), c_str, &cmp));
    ASSERT_EQ(0, cmp);
  }
  cfs_path_destroy(&res);

  cfs_path_destroy(&p);
  PASS();
}

/* Step 45. Write multithreading test cases simulating concurrent file creations
 */
/**
 * \brief Test case for thread_pool_async_validation.
 * \return The test result.
 */
TEST thread_pool_async_validation(void) {
  cfs_runtime_config config;
  cfs_runtime_t *rt;
  cfs_path p = {0};
  cfs_error_code ec;
  int i;

  config.mode = cfs_modality_multithread;
  config.thread_pool_size = 4;
  config.ipc_path = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&config, &rt, &ec));
  ASSERT_NEQ(NULL, rt);

  test_completed_ops = 0;

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("dummy_test_file.txt")));

  for (i = 0; i < 100; i++) {
    ASSERT_EQ(cfs_errc_success, cfs_remove_async(rt, &p, async_callback, NULL));
  }

  ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
  for (i = 0; i < 100 && test_completed_ops < 100; i++) {
    test_sleep_ms(5);
    ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(rt));
  }
  ASSERT_EQ(100, test_completed_ops);

  cfs_path_destroy(&p);
  cfs_runtime_destroy(rt);
  PASS();
}

/**
 * \brief Test case for greenthread_scheduler_validation.
 * \return The test result.
 */
TEST greenthread_scheduler_validation(void) {
  cfs_greenthread_scheduler *sched = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_init(&sched));
  ASSERT_NEQ(NULL, sched);

  ASSERT_EQ(cfs_errc_success, cfs_greenthread_scheduler_run(sched));

  cfs_greenthread_scheduler_destroy(sched);
  PASS();
}

/**
 * \brief Test case for memory_allocation.
 * \return The test result.
 */
TEST memory_allocation(void) {
  void *ptr = NULL;
  ASSERT_EQ(0, cfs_malloc(1024, &ptr));
  ASSERT_NEQ(NULL, ptr);
  ASSERT_EQ(0, cfs_realloc(ptr, 2048, &ptr));
  ASSERT_NEQ(NULL, ptr);
  cfs_free(ptr);

  ASSERT_EQ(0, cfs_calloc(10, 10, &ptr));
  ASSERT_NEQ(NULL, ptr);
  cfs_free(ptr);
  PASS();
}

/**
 * \brief Test case for string_handling.
 * \return The test result.
 */
TEST string_handling(void) {
  cfs_char_t buf[100];
  cfs_size_t len;
  cfs_char_t *out = NULL;
  ASSERT_EQ(cfs_errc_success, cfs_strcpy(buf, CFS_STR("Hello"), &out));
  ASSERT_EQ(cfs_errc_success, cfs_strlen(buf, &len));
  ASSERT_EQ(5, len);

  ASSERT_EQ(cfs_errc_success, cfs_strcat(buf, CFS_STR(" World"), &out));
  ASSERT_EQ(cfs_errc_success, cfs_strlen(buf, &len));
  ASSERT_EQ(11, len);

  {
    int cmp;
    ASSERT_EQ(cfs_errc_success, cfs_strcmp(buf, CFS_STR("Hello World"), &cmp));
    ASSERT_EQ(0, cmp);
    ASSERT_EQ(cfs_errc_success, cfs_strncmp(buf, CFS_STR("Hello W"), 7, &cmp));
    ASSERT_EQ(0, cmp);
  }
  PASS();
}

/**
 * \brief Test case for path_utilities.
 * \return The test result.
 */
TEST path_utilities(void) {
  cfs_path p = {0};
  cfs_path p2 = {0};
  cfs_char_t *gen_str = NULL;

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("dir/subdir\\file.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_path_make_preferred(&p));
  ASSERT_EQ(cfs_errc_success, cfs_path_generic_string(&p, &gen_str));
  if (gen_str)
    cfs_free(gen_str);

  cfs_path_clear(&p);
  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("first")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("second")));
  cfs_path_swap(&p, &p2);
  ASSERT_EQ(cfs_errc_success, cfs_path_concat(&p, CFS_STR("_part")));

  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_make_preferred(NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_generic_string(NULL, &gen_str));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_generic_string(&p, NULL));
  cfs_path_clear(NULL);
  cfs_path_swap(NULL, &p2);
  cfs_path_swap(&p, NULL);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_concat(NULL, CFS_STR("a")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_concat(&p, NULL));

  PASS();
}

/**
 * \brief Test case for path_decomposition_more.
 * \return The test result.
 */
TEST path_decomposition_more(void) {
  cfs_path p = {0}, out = {0};
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("/usr/local/bin/test.exe")));

  ASSERT_EQ(cfs_errc_success, cfs_path_root_name(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_root_directory(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_root_path(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_relative_path(&p, &out));
  cfs_path_destroy(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(&p, &out));
  cfs_path_destroy(&out);

  ASSERT_EQ(cfs_errc_success,
            cfs_path_replace_filename(&p, CFS_STR("new.exe")));
  ASSERT_EQ(cfs_errc_success, cfs_path_replace_extension(&p, CFS_STR(".bin")));

  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_name(NULL, &out));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_directory(NULL, &out));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_root_path(NULL, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_relative_path(NULL, &out));
  ASSERT_EQ(cfs_errc_success, cfs_path_parent_path(NULL, &out));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_replace_filename(NULL, CFS_STR("")));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_replace_extension(NULL, CFS_STR("")));

  PASS();
}

/**
 * \brief Test case for path_queries.
 * \return The test result.
 */
TEST path_queries(void) {
  cfs_path p = {0};
  cfs_bool out_bool;
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("/usr/local/bin/test.exe")));

  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_path(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_relative_path(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_parent_path(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_filename(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_stem(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_extension(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_relative(&p, &out_bool));

  cfs_path_destroy(&p);

  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_path(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_name(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_root_directory(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_relative_path(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_parent_path(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_filename(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_stem(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_has_extension(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(NULL, &out_bool));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_relative(NULL, &out_bool));

  PASS();
}

/**
 * \brief Test case for path_lexical.
 * \return The test result.
 */
TEST path_lexical(void) {
  cfs_path p = {0}, base = {0}, out = {0};
  int cmp = 0;
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p, CFS_STR("/usr/local/bin/test.exe")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&base, CFS_STR("/usr/local/")));

  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p, &base, &cmp));
  ASSERT(cmp > 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&base, &p, &cmp));
  ASSERT(cmp < 0);
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&p, &p, &cmp));
  ASSERT_EQ(0, cmp);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_compare(&out, &out, &cmp));
  ASSERT_EQ(0, cmp);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(&p, &out));
  cfs_path_destroy(&out);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&p, &base, &out));
  cfs_path_destroy(&out);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_proximate(&p, &base, &out));
  cfs_path_destroy(&out);

  cfs_path_destroy(&p);
  cfs_path_destroy(&base);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_compare(NULL, NULL, &cmp));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_compare(&p, NULL, &cmp));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_compare(&p, &base, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_normal(NULL, &out));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_lexically_relative(NULL, &base, &out));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_path_lexically_proximate(NULL, &base, &out));

  PASS();
}

/**
 * \brief Test case for dir_iterators.
 * \return The test result.
 */
TEST dir_iterators(void) {
  cfs_directory_iterator *itr = NULL;
  cfs_path p = {0};
  const cfs_directory_entry *out_entry = NULL;
  cfs_error_code ec;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR(".")));

#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_operation_not_supported,
              cfs_dir_itr_init(&p, &itr, &ec));
  } else
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init(&p, &itr, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_dir_itr_next(itr, &out_entry, &ec));
    cfs_dir_itr_close(itr);
  }

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_init(NULL, &itr, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_init(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_next(NULL, &out_entry, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_dir_itr_next(NULL, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_itr_next(NULL, &out_entry, NULL));
  cfs_dir_itr_close(NULL);

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for rec_dir_iterators.
 * \return The test result.
 */
TEST rec_dir_iterators(void) {
  cfs_recursive_directory_iterator *itr = NULL;
  cfs_path p = {0};
  const cfs_directory_entry *out_entry = NULL;
  cfs_error_code ec;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR(".")));

#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_operation_not_supported,
              cfs_rec_dir_itr_init(&p, &itr, &ec));
  } else
#endif
  {
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p, &itr, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(itr, &out_entry, &ec));
    cfs_rec_dir_itr_disable_recursion_pending(itr);
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_next(itr, &out_entry, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_pop(itr, &ec));
    cfs_rec_dir_itr_close(itr);
  }

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_init(NULL, &itr, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_init(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_rec_dir_itr_next(NULL, &out_entry, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_next(NULL, NULL, &ec));
  cfs_rec_dir_itr_disable_recursion_pending(NULL);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rec_dir_itr_pop(NULL, &ec));
  cfs_rec_dir_itr_close(NULL);

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for file_queries.
 * \return The test result.
 */
TEST file_queries(void) {
  cfs_path p = {0}, p2 = {0}, p_out = {0};
  cfs_file_status s;
  cfs_bool b;
  cfs_error_code ec;
  cfs_size_t sz;
  cfs_space_info spc;
  cfs_file_time_type ft;
  cfs_uintmax_t count;
  cfs_perms perms = (cfs_perms)0;

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("nofq_1")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("nofq_2")));

  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_status(&p, &s, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_symlink_status(&p, &s, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_status_known(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_exists(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_exists_path(&p, &b, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_is_block_file(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_character_file(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_directory(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_fifo(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_other(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_regular_file(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_socket(s, &b));
  ASSERT_EQ(cfs_errc_success, cfs_is_symlink(s, &b));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_is_empty_path(&p, &b, &ec));

#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_operation_not_supported, cfs_create_directory(&p, &ec));
  } else
#endif
  {
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p));
    ASSERT_EQ(cfs_errc_success, test_cleanup_all(&p2));
    ASSERT_EQ(cfs_errc_success, cfs_create_directory(&p, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&p, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_create_hard_link(&p, &p2, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_create_symlink(&p, &p2, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p2, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument,
               cfs_create_directory_symlink(&p, &p2, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p2, &ec));

    ASSERT_EQ(cfs_errc_success, cfs_remove_all(&p, &sz, &ec));
  }
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_rename(&p, &p2, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_resize_file(&p, 1024, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_space(&p, &spc, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_last_write_time(&p, &ft, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_hard_link_count(&p, &count, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(&p, perms, (cfs_perm_options)0, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_equivalent(&p, &p2, &b, &ec));

  cfs_path_init(&p_out);
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_read_symlink(&p, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_absolute(&p, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_canonical(&p, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_weakly_canonical(&p, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_EQ(cfs_errc_success, cfs_proximate(&p, &p2, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_EQ(cfs_errc_success, cfs_relative(&p, &p2, &p_out, &ec));
  cfs_path_destroy(&p_out);

  cfs_path_init(&p_out);
  ASSERT_EQ(cfs_errc_success, cfs_temp_directory_path(&p_out, &ec));
  cfs_path_destroy(&p_out);

  ASSERT_NEQ(cfs_errc_invalid_argument,
             cfs_copy(&p, &p2, cfs_copy_options_none, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_copy_symlink(&p, &p2, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument,
             cfs_copy_file(&p, &p2, cfs_copy_options_none, &ec));

  ASSERT_EQ(cfs_errc_success, cfs_current_path(&p_out, &ec));
  cfs_path_destroy(&p_out);
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_current_path_set(&p, &ec));

  cfs_path_remove_filename(&p);

  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);

  PASS();
}

/**
 * \brief Test case for string_and_errors.
 * \return The test result.
 */
TEST string_and_errors(void) {
  wchar_t dest_w[100];
  char dest_c[100];
  cfs_size_t out_req;
  cfs_error_code ec;
  const char *msg = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_mb_to_wide("test", dest_w, 100, &out_req));
  ASSERT_EQ(5, out_req);
  ASSERT_EQ(cfs_errc_success, cfs_wide_to_mb(L"test", dest_c, 100, &out_req));
  ASSERT_EQ(5, out_req);
  ASSERT_STR_EQ("test", dest_c);

#if defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_make_error_code_from_os(2, &ec));
  ASSERT_EQ(2, ec.value);
#else
  ASSERT_EQ(cfs_errc_success, cfs_make_error_code_from_os(ENOENT, &ec));
  ASSERT_EQ(ENOENT, ec.value);
#endif
  ASSERT_EQ(cfs_errc_no_such_file_or_directory, ec.errc);
  ASSERT_EQ(cfs_errc_success, cfs_make_error_code_from_os(30000, &ec));
  ASSERT_EQ(cfs_errc_unknown_error, ec.errc);
  ASSERT_EQ(cfs_errc_success, cfs_make_error_code_from_os(0, &ec));
  ASSERT_EQ(cfs_errc_success, ec.errc);
  ASSERT_EQ(cfs_errc_success, cfs_get_last_error(&ec));
  ASSERT_EQ(cfs_errc_success, cfs_error_message(cfs_errc_success, &msg));
  ASSERT(msg != NULL);
  ASSERT_EQ(cfs_errc_success,
            cfs_error_message(cfs_errc_no_such_file_or_directory, &msg));
  ASSERT(msg != NULL);

  ASSERT_NEQ(cfs_errc_success, cfs_mb_to_wide(NULL, dest_w, 100, &out_req));
  ASSERT_NEQ(cfs_errc_success, cfs_wide_to_mb(NULL, dest_c, 100, &out_req));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_error_message(cfs_errc_success, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_get_last_error(NULL));

  PASS();
}

/**
 * \brief Test case for ipc_and_processes.
 * \return The test result.
 */
TEST ipc_and_processes(void) {
  cfs_message_pipe *pipe = NULL;
  cfs_process_t *proc = NULL;
  cfs_shm_segment *shm = NULL;
  cfs_named_semaphore *sem = NULL;
  void *addr = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_message_pipe_create(CFS_STR("pipe"), &pipe));
  ASSERT(pipe != NULL);
  cfs_message_pipe_destroy(pipe);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_message_pipe_create(NULL, &pipe));
  cfs_message_pipe_destroy(NULL);

#if defined(CFS_OS_WINDOWS)
  ASSERT_NEQ(cfs_errc_invalid_argument,
             cfs_process_spawn(CFS_STR("nonexistent_exe_12345"), &proc));
  ASSERT_EQ(cfs_errc_success,
            cfs_process_spawn(CFS_STR("cmd.exe /c exit 0"), &proc));
#else
  ASSERT_EQ(cfs_errc_success, cfs_process_spawn(CFS_STR("exit 0"), &proc));
#endif
  ASSERT_EQ(cfs_errc_success, cfs_process_wait(proc));
  cfs_process_destroy(proc);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_spawn(NULL, &proc));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_process_wait(NULL));
  cfs_process_destroy(NULL);

  ASSERT_EQ(cfs_errc_success, cfs_shm_create(1024, CFS_STR("shm"), &shm));
  ASSERT_EQ(cfs_errc_success, cfs_shm_map(shm, &addr));
  ASSERT(addr != NULL);
  cfs_shm_unmap(shm, addr);
  cfs_shm_destroy(shm);

  ASSERT_EQ(cfs_errc_success, cfs_shm_create(1024, CFS_STR("shm2"), &shm));
  ASSERT_EQ(cfs_errc_success, cfs_shm_map(shm, &addr));
  cfs_shm_destroy(shm);

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_create(0, NULL, &shm));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_shm_map(NULL, &addr));
  cfs_shm_unmap(NULL, addr);
  cfs_shm_destroy(NULL);

  ASSERT_EQ(cfs_errc_success,
            cfs_named_semaphore_create(CFS_STR("sem"), 1, &sem));
  ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_wait(sem));
  ASSERT_EQ(cfs_errc_success, cfs_named_semaphore_post(sem));
  cfs_named_semaphore_destroy(sem);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_named_semaphore_create(NULL, 1, &sem));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_named_semaphore_wait(NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_named_semaphore_post(NULL));
  cfs_named_semaphore_destroy(NULL);

  PASS();
}

/**
 * \brief Test case for greenthreads_and_utils.
 * \return The test result.
 */
TEST greenthreads_and_utils(void) {
  cfs_greenthread_t *gt = NULL;
  cfs_request_t *req = NULL;
  cfs_request_t *req_ptr = NULL;
  void *buf;
  cfs_size_t sz;
  cfs_runtime_t *rt;
  cfs_runtime_config cfg;
  cfs_error_code ec;
  cfs_path p = {0};
  cfs_sandbox_config sbox = {0};
  int cmp = 0;

  cfg.mode = cfs_modality_multithread;
  cfg.thread_pool_size = 1;
  cfg.ipc_path = NULL;

  ASSERT_EQ(cfs_errc_success, cfs_runtime_init(&cfg, &rt, &ec));

  dummy_greenthread(NULL);

  ASSERT_EQ(cfs_errc_success,
            cfs_greenthread_spawn(dummy_greenthread, NULL, &gt));
  ASSERT_EQ(cfs_errc_success, cfs_greenthread_yield());
  cfs_greenthread_destroy(gt);

  ASSERT_EQ(cfs_errc_success, cfs_greenthread_spawn(NULL, NULL, &gt));
  cfs_greenthread_destroy(NULL);
  cfs_greenthread_destroy(gt);

  ASSERT_EQ(cfs_errc_success, cfs_malloc(sizeof(cfs_request_t), (void **)&req));
  if (req) {
    memset(req, 0, sizeof(cfs_request_t));
    cfs_request_retain(req);
    ASSERT_EQ(cfs_errc_success, cfs_cancel_request(rt, req));
    ASSERT_EQ(cfs_true, req->cancelled);
    ASSERT_EQ(cfs_errc_invalid_argument, cfs_cancel_request(NULL, req));

    /* Test serialization with empty paths */
    ASSERT_EQ(cfs_errc_success, cfs_serialize_request(req, &buf, &sz));
    ASSERT_EQ(cfs_errc_success, cfs_deserialize_request(buf, sz, &req_ptr));
    cfs_free(buf);
    cfs_request_release(req_ptr);

    /* Test serialization with non-empty target_path and dest_path */
    req->opcode = cfs_opcode_copy_file;
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&req->target_path, CFS_STR("src_file.txt")));
    ASSERT_EQ(cfs_errc_success,
              cfs_path_init_str(&req->dest_path, CFS_STR("dst_file.txt")));
    ASSERT_EQ(cfs_errc_success, cfs_serialize_request(req, &buf, &sz));
    ASSERT_EQ(cfs_errc_success, cfs_deserialize_request(buf, sz, &req_ptr));
    ASSERT_EQ(cfs_opcode_copy_file, req_ptr->opcode);
    ASSERT_EQ(cfs_errc_success,
              cfs_path_compare(&req->target_path, &req_ptr->target_path, &cmp));
    ASSERT_EQ(0, cmp);
    ASSERT_EQ(cfs_errc_success,
              cfs_path_compare(&req->dest_path, &req_ptr->dest_path, &cmp));
    ASSERT_EQ(0, cmp);
    cfs_free(buf);
    cfs_request_release(req_ptr);

    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_serialize_request(NULL, &buf, &sz));
    ASSERT_EQ(cfs_errc_invalid_argument,
              cfs_deserialize_request(NULL, sz, &req_ptr));

    cfs_request_release(req);
  }

  cfs_set_oom_handler(NULL);
  ASSERT_EQ(cfs_errc_success, cfs_runtime_set_sandbox(rt, &sbox));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_set_sandbox(NULL, &sbox));

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));
  ASSERT_EQ(cfs_errc_success, cfs_file_size_async(rt, &p, NULL, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_dir_itr_init_async(rt, &p, NULL, NULL));

  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_file_size_async(NULL, &p, NULL, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_dir_itr_init_async(NULL, &p, NULL, NULL));

  cfs_path_destroy(&p);
  cfs_runtime_destroy(rt);

  PASS();
}

/**
 * \brief Test case for exhaustive_nulls.
 * \return The test result.
 */
TEST exhaustive_nulls(void) {
  cfs_path p = {0};
  int out_int;
  cfs_size_t out_sz;
  cfs_uintmax_t out_u;
  cfs_space_info out_spc;
  cfs_file_time_type out_ft;
  cfs_bool b;
  cfs_char_t buf[10] = {0};
  cfs_char_t *out_str;
  cfs_runtime_t *rt = NULL;
  cfs_error_code ec;
  cfs_path out_p = {0};

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummy")));

  /* cfs_path nulls */
  cfs_path_init(NULL);
  cfs_path_destroy(NULL);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_clone(NULL, &p));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_clone(&p, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_c_str(&p, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_assign(NULL, CFS_STR("")));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_append(NULL, CFS_STR("")));
  ASSERT_EQ(cfs_errc_success, cfs_path_is_empty(NULL, &b));
  ASSERT_EQ(cfs_true, b);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_is_empty(&p, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_path_filename(NULL, &out_p));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_extension(NULL, &out_p));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_path_stem(NULL, &out_p));
  cfs_path_remove_filename(NULL);

  /* cfs_string nulls */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strlen(NULL, &out_sz));
  ASSERT_EQ(0, out_sz);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strlen(CFS_STR(""), NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strcpy(NULL, CFS_STR(""), &out_str));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strcpy(buf, NULL, &out_str));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_strncpy(NULL, CFS_STR(""), 5, &out_str));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strncpy(buf, NULL, 5, &out_str));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strcat(NULL, CFS_STR(""), &out_str));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_strcat(buf, NULL, &out_str));
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(NULL, NULL, &out_int));
  ASSERT_EQ(0, out_int);
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(NULL, CFS_STR(""), &out_int));
  ASSERT_EQ(-1, out_int);
  ASSERT_EQ(cfs_errc_success, cfs_strcmp(CFS_STR(""), NULL, &out_int));
  ASSERT_EQ(1, out_int);
  ASSERT_EQ(cfs_errc_success, cfs_strncmp(NULL, NULL, 5, &out_int));
  ASSERT_EQ(0, out_int);
  ASSERT_EQ(cfs_errc_success, cfs_strncmp(NULL, CFS_STR(""), 5, &out_int));
  ASSERT_EQ(-1, out_int);
  ASSERT_EQ(cfs_errc_success, cfs_strncmp(CFS_STR(""), NULL, 5, &out_int));
  ASSERT_EQ(1, out_int);

  /* File nulls */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_file_size(NULL, &out_u, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_file_size(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_space(NULL, &out_spc, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_last_write_time(NULL, &out_ft, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_hard_link_count(NULL, &out_u, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(NULL, (cfs_perms)0, (cfs_perm_options)0, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_equivalent(NULL, &p, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_equivalent(&p, NULL, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_status(NULL, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_symlink_status(NULL, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_exists_path(NULL, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_empty_path(NULL, &b, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_directory(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_directories(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_hard_link(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_create_hard_link(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_symlink(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_create_directory_symlink(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_remove_all(NULL, &out_sz, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rename(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_rename(&p, NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_resize_file(NULL, 0, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_temp_directory_path(NULL, &ec));

  /* Path copy/abs nulls */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_absolute(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_canonical(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_weakly_canonical(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_read_symlink(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_relative(NULL, &p, &out_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_proximate(NULL, &p, &out_p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy(NULL, &p, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_copy_symlink(NULL, &p, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_copy_file(NULL, &p, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_current_path(NULL, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_current_path_set(NULL, &ec));

  /* Runtime nulls */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, &rt, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_runtime_init(NULL, NULL, &ec));
  cfs_dispatch_request(NULL, NULL, NULL, NULL);
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_remove_async(NULL, NULL, NULL, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_runtime_poll(NULL));
  cfs_request_retain(NULL);
  cfs_request_release(NULL);

  /* Others */
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_malloc(0, NULL));
  cfs_free(NULL);
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_realloc(NULL, 0, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_calloc(0, 0, NULL));

  cfs_path_destroy(&p);
  PASS();
}

/**
 * \brief Test case for real_file_operations.
 * \return The test result.
 */
TEST real_file_operations(void) {
  FILE *f;
  cfs_path p = {0};
  cfs_path p_dir = {0};
  cfs_path p_nested = {0};
  cfs_path p_copy = {0};
  cfs_path p_link = {0};
#if !defined(CFS_OS_DOS)
  cfs_path p_dev = {0};
#endif
  cfs_file_status st;
  cfs_error_code ec;
  cfs_uintmax_t size;
  cfs_space_info spc;
  cfs_file_time_type ft;
  cfs_uintmax_t links;
  cfs_perms perms = 0;
  cfs_bool is_empty;
  cfs_size_t rem_count = 0;
  cfs_path p_renamed = {0};
  cfs_recursive_directory_iterator *rit = NULL;

#if defined(_MSC_VER)
  if (fopen_s(&f, "treal1.txt", "w") != 0)
    f = NULL;
#else
  f = fopen("treal1.txt", "w");
#endif
  if (f) {
    fprintf(f, "test data");
    fclose(f);
  }

  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("treal1.txt")));

  ASSERT_EQ(cfs_errc_success, cfs_status(&p, &st, &ec));
  ASSERT_EQ(cfs_file_type_regular, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_symlink_status(&p, &st, &ec));
  ASSERT_EQ(cfs_file_type_regular, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_file_size(&p, &size, &ec));
  ASSERT_EQ(9, size);
  ASSERT_EQ(cfs_errc_success, cfs_space(&p, &spc, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_last_write_time(&p, &ft, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_hard_link_count(&p, &links, &ec));
  ASSERT_EQ(cfs_errc_invalid_argument,
            cfs_permissions(&p, perms, (cfs_perm_options)0, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_is_empty_path(&p, &is_empty, &ec));
  ASSERT_EQ(cfs_false, is_empty);

  /* Test copy_file and copy_options */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p_copy, CFS_STR("trealcp.txt")));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p_copy, NULL));
  ASSERT_EQ(cfs_errc_success,
            cfs_copy_file(&p, &p_copy, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_file_exists,
            cfs_copy_file(&p, &p_copy, cfs_copy_options_none, &ec));
  ASSERT_EQ(cfs_errc_success,
            cfs_copy_file(&p, &p_copy, cfs_copy_options_skip_existing, &ec));
  ASSERT_EQ(
      cfs_errc_success,
      cfs_copy_file(&p, &p_copy, cfs_copy_options_overwrite_existing, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_remove(&p_copy, NULL));

  /* Test copy_file error paths */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dir, CFS_STR(".")));
  ASSERT_NEQ(
      cfs_errc_success,
      cfs_copy_file(&p, &p_dir, cfs_copy_options_overwrite_existing, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_status(&p_dir, &st, &ec));
  ASSERT_EQ(cfs_file_type_directory, st.type);
#if defined(CFS_OS_DOS)
  if (_osmajor >= 2) {
    ASSERT_EQ(cfs_errc_success, cfs_is_empty_path(&p_dir, &is_empty, &ec));
    ASSERT_EQ(cfs_false, is_empty);
  }
#else
  ASSERT_EQ(cfs_errc_success, cfs_is_empty_path(&p_dir, &is_empty, &ec));
  ASSERT_EQ(cfs_false, is_empty);
#endif

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dev, CFS_STR("/dev/null")));
  ASSERT_EQ(cfs_errc_success, cfs_status(&p_dev, &st, &ec));
  ASSERT_EQ(cfs_file_type_character, st.type);
  ASSERT_EQ(cfs_errc_success, cfs_is_other(st, &is_empty));
  ASSERT_EQ(cfs_true, is_empty);
  cfs_path_destroy(&p_dev);

  /* Test hard link & resize_file */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p_link, CFS_STR("trealhl.txt")));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p_link, NULL));
  ASSERT_EQ(cfs_errc_success, cfs_create_hard_link(&p, &p_link, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_create_hard_link(&p, &p_link, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_remove(&p_link, NULL));
  cfs_path_destroy(&p_link);
#endif
#if !defined(CFS_OS_WINDOWS)
  ASSERT_EQ(cfs_errc_success, cfs_resize_file(&p, 4, &ec));
#endif

  /* Test create_directory, create_directories, create_directory_symlink,
   * remove_all */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p_nested, CFS_STR("tdir_a/tdir_b")));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_link, CFS_STR("tdir_a")));
#if defined(CFS_OS_DOS)
  if (_osmajor < 2) {
    ASSERT_EQ(cfs_errc_operation_not_supported,
              cfs_create_directory(&p_link, &ec));
  } else
#endif
  {
    ASSERT_NEQ(cfs_errc_invalid_argument,
               cfs_remove_all(&p_link, &rem_count, NULL));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&p_nested, &ec));
    ASSERT_EQ(cfs_errc_success, cfs_create_directories(&p_nested, &ec));
    ASSERT_NEQ(cfs_errc_success, cfs_create_directory(&p_nested, &ec));

#if !defined(CFS_OS_DOS)
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p_dev, CFS_STR("tdirsym")));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p_dev, NULL));
    ASSERT_EQ(cfs_errc_success,
              cfs_create_directory_symlink(&p_link, &p_dev, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_symlink_status(&p_dev, &st, &ec));
    ASSERT_NEQ(cfs_errc_invalid_argument, cfs_remove(&p_dev, NULL));
    cfs_path_destroy(&p_dev);
#endif

    ASSERT_EQ(cfs_errc_success, cfs_rec_dir_itr_init(&p_link, &rit, &ec));
    cfs_rec_dir_itr_close(rit);

    ASSERT_EQ(cfs_errc_success, cfs_remove_all(&p_link, &rem_count, &ec));
    ASSERT(rem_count >= 2);
    ASSERT_NEQ(cfs_errc_success, cfs_remove_all(&p_link, &rem_count, &ec));
  }

  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p_renamed, CFS_STR("trealrn.txt")));
  ASSERT_EQ(cfs_errc_success, test_cleanup_path(&p_renamed));
  ASSERT_EQ(cfs_errc_success, cfs_rename(&p, &p_renamed, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_rename(&p, &p_renamed, &ec));
  ASSERT_NEQ(cfs_errc_success, cfs_resize_file(&p, 4, &ec));
  ASSERT_NEQ(cfs_errc_success,
             cfs_copy_file(&p, &p_copy, cfs_copy_options_none, &ec));

  ASSERT_EQ(cfs_errc_success, cfs_remove(&p_renamed, &ec));

  cfs_path_destroy(&p);
  cfs_path_destroy(&p_dir);
  cfs_path_destroy(&p_nested);
  cfs_path_destroy(&p_copy);
  cfs_path_destroy(&p_link);
  cfs_path_destroy(&p_renamed);
  PASS();
}

/**
 * \brief Test case for more_coverage.
 * \return The test result.
 */
TEST more_coverage(void) {
  cfs_file_status s;
  cfs_path p = {0}, p2 = {0}, p3 = {0}, p4 = {0}, out = {0};
  cfs_error_code ec;
  cfs_bool b;
  cfs_perms perms = (cfs_perms)0777;
  FILE *f;

  memset(&s, 0, sizeof(s));

  ASSERT_EQ(cfs_errc_invalid_argument, cfs_status_known(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_exists(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_block_file(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_character_file(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_directory(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_fifo(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_other(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_regular_file(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_socket(s, NULL));
  ASSERT_EQ(cfs_errc_invalid_argument, cfs_is_symlink(s, NULL));

  /* cfs_permissions with replace so it tries chmod and fails */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("dummynex.txt")));
  ASSERT_NEQ(cfs_errc_success,
             cfs_permissions(&p, perms, cfs_perm_options_replace, &ec));

/* cfs_equivalent success branch */
#if defined(_MSC_VER)
  if (fopen_s(&f, "testeq1.txt", "w") != 0)
    f = NULL;
#else
  f = fopen("testeq1.txt", "w");
#endif
  if (f) {
    fclose(f);
  }
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("testeq1.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_equivalent(&p2, &p2, &b, &ec));

  /* cfs_read_symlink success branch */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p3, CFS_STR("testeqs.txt")));
#if defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_operation_not_supported,
            cfs_create_symlink(&p2, &p3, &ec));
#else
  ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p2, &p3, &ec));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_read_symlink(&p3, &out, &ec));
  cfs_path_destroy(&out);
#endif

  /* cfs_absolute already absolute */
  ASSERT_EQ(cfs_errc_success,
            cfs_path_init_str(&p4, CFS_STR("/absolute/path")));
  ASSERT_EQ(cfs_errc_success, cfs_absolute(&p4, &out, &ec));
  cfs_path_destroy(&out);
  cfs_path_destroy(&p4);

  /* Canonical on absolute path */
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p4, CFS_STR("/dev/null")));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_canonical(&p4, &out, &ec));
  cfs_path_destroy(&out);
  cfs_path_destroy(&p4);

  remove("testeq1.txt");
  remove("testeqs.txt");

  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);
  cfs_path_destroy(&p3);

  PASS();
}

/**
 * \brief Test case for final_coverage.
 * \return The test result.
 */
TEST final_coverage(void) {
  cfs_path p = {0}, p2 = {0}, out = {0};
  cfs_error_code ec;
  cfs_bool b;
  FILE *f;

/* cfs_permissions success branch */
#if defined(_MSC_VER)
  if (fopen_s(&f, "tperms1.txt", "w") != 0)
    f = NULL;
#else
  f = fopen("tperms1.txt", "w");
#endif
  if (f) {
    fclose(f);
  }
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p, CFS_STR("tperms1.txt")));
  ASSERT_EQ(cfs_errc_success, cfs_permissions(&p, (cfs_perms)0777,
                                              cfs_perm_options_replace, &ec));

  /* cfs_copy_symlink success branch */
  remove("tpermss.txt");
  remove("tpermsc.txt");
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&p2, CFS_STR("tpermss.txt")));
#if defined(CFS_OS_DOS)
  ASSERT_EQ(cfs_errc_operation_not_supported, cfs_create_symlink(&p, &p2, &ec));
#else
  ASSERT_EQ(cfs_errc_success, cfs_create_symlink(&p, &p2, &ec));
  /* test cfs_create_symlink failure when link already exists */
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_create_symlink(&p, &p2, &ec));
  ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&out, CFS_STR("tpermsc.txt")));
  ASSERT_NEQ(cfs_errc_invalid_argument, cfs_copy_symlink(&p2, &out, &ec));
  remove("tpermsc.txt");
  cfs_path_destroy(&out);
#endif

  /* cfs_path_lexically_relative */
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&p, &p2, &out));
  cfs_path_destroy(&out);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&p, &p, &out));
  cfs_path_destroy(&out);
  cfs_path_init(&out);
  ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&p, NULL, &out));
  cfs_path_destroy(&out);
  {
    cfs_path pa = {0}, pb = {0};
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&pa, CFS_STR("/a/b/c")));
    ASSERT_EQ(cfs_errc_success, cfs_path_init_str(&pb, CFS_STR("/a/b")));
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&pa, &pb, &out));
    cfs_path_destroy(&out);
    cfs_path_init(&out);
    ASSERT_EQ(cfs_errc_success, cfs_path_lexically_relative(&pb, &pa, &out));
    cfs_path_destroy(&out);
    cfs_path_destroy(&pa);
    cfs_path_destroy(&pb);
  }

  /* cfs_path_is_absolute */
  ASSERT_EQ(cfs_errc_success, cfs_path_is_absolute(&p, &b));

  remove("tperms1.txt");
  remove("tpermss.txt");
  cfs_path_destroy(&p);
  cfs_path_destroy(&p2);

  PASS();
}

/**
 * @brief Registers and runs core path, string, memory, and filesystem tests.
 */
SUITE(cfs_core_suite) {
  RUN_TEST(final_coverage);
  RUN_TEST(more_coverage);
  RUN_TEST(real_file_operations);
  RUN_TEST(exhaustive_nulls);
  RUN_TEST(string_and_errors);
  RUN_TEST(ipc_and_processes);
  RUN_TEST(greenthreads_and_utils);
  RUN_TEST(file_queries);
  RUN_TEST(path_utilities);
  RUN_TEST(path_decomposition_more);
  RUN_TEST(path_queries);
  RUN_TEST(path_lexical);
  RUN_TEST(dir_iterators);
  RUN_TEST(rec_dir_iterators);
  RUN_TEST(path_initialization);
  RUN_TEST(path_appending);
  RUN_TEST(path_decomposition);
  RUN_TEST(root_path_decomposition);
  RUN_TEST(thread_pool_async_validation);
  RUN_TEST(greenthread_scheduler_validation);
  RUN_TEST(memory_allocation);
  RUN_TEST(string_handling);
}
