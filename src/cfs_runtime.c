/**
 * \file cfs_runtime.c
 * \brief Execution runtime modalities, synchronization primitives, thread pool,
 * sandbox, and async dispatch.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

/* Phase 5.6: Deferred Execution and Asynchronous Base Implementations */

/**
 * \brief Copies an asynchronous result value into `req->result_buffer` if
 * sufficient capacity is available.
 *
 * \param req Target request object.
 * \param src Source result value pointer.
 * \param len Byte size of `src`.
 */
static void cfs_store_result(cfs_request_t *req, const void *src,
                             cfs_size_t len) {
  if (req->result_buffer && req->result_size >= len) {
    CFS_MEMCPY_SAFE(req->result_buffer, req->result_size, src, len);
  }
}

/**
 * \brief Validates a single path against an active runtime sandbox policy.
 *
 * \param rt Active runtime context.
 * \param p Candidate path to validate.
 * \param ec Output error code on violation.
 * \return 0 if permitted, or `cfs_errc_permission_denied` if blocked.
 */
static cfs_errc cfs_check_sandbox_path(const cfs_runtime_t *rt,
                                       const cfs_path *p, cfs_error_code *ec) {
  cfs_path resolved;
  cfs_errc rc = cfs_errc_success;
  cfs_path_init(&resolved);
  if (rt->sandbox_restrict_symlinks && p->str && p->length > 0) {
    cfs_file_status sym_st;
    if (cfs_symlink_status(p, &sym_st, NULL) == cfs_errc_success &&
        sym_st.type == cfs_file_type_symlink) {
      cfs_set_error(ec, 13, cfs_errc_permission_denied);
      rc = cfs_errc_permission_denied;
      goto cleanup;
    }
  }
  if (rt->sandbox_root.length > 0 && p->str && p->length > 0) {
    cfs_bool root_trail_sep = cfs_false;
    cfs_bool next_is_sep = cfs_false;
    rc = cfs_weakly_canonical(p, &resolved, NULL);
    if (rc != cfs_errc_success) {
      cfs_set_error(ec, 0, rc);
      goto cleanup;
    }
    cfs_is_separator(rt->sandbox_root.str[rt->sandbox_root.length - 1],
                     &root_trail_sep);
    if (resolved.length > rt->sandbox_root.length) {
      cfs_is_separator(resolved.str[rt->sandbox_root.length], &next_is_sep);
    }
    if (resolved.length < rt->sandbox_root.length ||
        CFS_RAW_STRNCMP(resolved.str, rt->sandbox_root.str,
                        rt->sandbox_root.length) != 0 ||
        (resolved.length > rt->sandbox_root.length && !root_trail_sep &&
         !next_is_sep)) {
      cfs_set_error(ec, 13, cfs_errc_permission_denied);
      rc = cfs_errc_permission_denied;
      goto cleanup;
    }
  }
cleanup:
  cfs_path_destroy(&resolved);
  return rc;
}

/**
 * \brief Enforces runtime sandbox constraints prior to executing `req`.
 *
 * \param req Request to validate.
 * \return 0 if allowed, or `cfs_errc_permission_denied` on policy violation.
 */
static cfs_errc cfs_check_sandbox(cfs_request_t *req) {
  const cfs_runtime_t *rt = req->owner_rt;
  cfs_errc rc;
  if (!rt->has_sandbox)
    return cfs_errc_success;
  if (rt->sandbox_read_only && req->opcode >= (int)cfs_opcode_remove &&
      req->opcode <= (int)cfs_opcode_resize_file) {
    cfs_set_error(&req->error, 13, cfs_errc_permission_denied);
    return cfs_errc_permission_denied;
  }
  rc = cfs_check_sandbox_path(rt, &req->target_path, &req->error);
  if (rc != cfs_errc_success)
    return rc;
  if (req->dest_path.length > 0) {
    rc = cfs_check_sandbox_path(rt, &req->dest_path, &req->error);
    if (rc != cfs_errc_success)
      return rc;
  }
  return cfs_errc_success;
}

/* 12. Generic Opcode Execution */
/**
 * \brief Executes a queued filesystem request and returns its status code.
 *
 * \param req Pointer to the request to execute.
 * \return 0 on success, or a non-zero error code on failure.
 */
static cfs_errc cfs_execute_op(cfs_request_t *req) {
  cfs_errc rc = cfs_check_sandbox(req);
  if (rc != cfs_errc_success)
    return rc;

  switch (req->opcode) {
  case cfs_opcode_remove:
    return cfs_remove(&req->target_path, &req->error);
  case cfs_opcode_remove_all: {
    cfs_size_t count = 0;
    rc = cfs_remove_all(&req->target_path, &count, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &count, sizeof(count));
    return rc;
  }
  case cfs_opcode_create_directory:
    return cfs_create_directory(&req->target_path, &req->error);
  case cfs_opcode_create_directories:
    return cfs_create_directories(&req->target_path, &req->error);
  case cfs_opcode_copy:
    return cfs_copy(&req->target_path, &req->dest_path, req->copy_opts,
                    &req->error);
  case cfs_opcode_copy_file:
    return cfs_copy_file(&req->target_path, &req->dest_path, req->copy_opts,
                         &req->error);
  case cfs_opcode_rename:
    return cfs_rename(&req->target_path, &req->dest_path, &req->error);
  case cfs_opcode_resize_file:
    return cfs_resize_file(&req->target_path, req->uint_arg, &req->error);
  case cfs_opcode_file_size: {
    cfs_uintmax_t size = 0;
    rc = cfs_file_size(&req->target_path, &size, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &size, sizeof(size));
    return rc;
  }
  case cfs_opcode_status: {
    cfs_file_status st;
    rc = cfs_status(&req->target_path, &st, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &st, sizeof(st));
    return rc;
  }
  case cfs_opcode_symlink_status: {
    cfs_file_status st;
    rc = cfs_symlink_status(&req->target_path, &st, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &st, sizeof(st));
    return rc;
  }
  case cfs_opcode_exists: {
    cfs_bool val = cfs_false;
    rc = cfs_exists_path(&req->target_path, &val, &req->error);
    cfs_store_result(req, &val, sizeof(val));
    return rc;
  }
  case cfs_opcode_is_empty: {
    cfs_bool val = cfs_false;
    rc = cfs_is_empty_path(&req->target_path, &val, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &val, sizeof(val));
    return rc;
  }
  case cfs_opcode_space: {
    cfs_space_info spc;
    rc = cfs_space(&req->target_path, &spc, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &spc, sizeof(spc));
    return rc;
  }
  case cfs_opcode_last_write_time: {
    cfs_file_time_type ft = 0;
    rc = cfs_last_write_time(&req->target_path, &ft, &req->error);
    if (rc == cfs_errc_success)
      cfs_store_result(req, &ft, sizeof(ft));
    return rc;
  }
  case cfs_opcode_dir_itr_init: {
    cfs_directory_iterator *it = NULL;
    rc = cfs_dir_itr_init(&req->target_path, &it, &req->error);
    if (rc == cfs_errc_success) {
      if (req->result_buffer &&
          req->result_size >= sizeof(cfs_directory_iterator *)) {
        cfs_store_result(req, &it, sizeof(it));
      } else {
        cfs_dir_itr_close(it);
      }
    }
    return rc;
  }
  default:
    return cfs_errc_operation_not_supported;
  }
}

/**
 * \brief Performs the cfs_execute_op_inline filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
static void cfs_execute_op_inline(cfs_request_t *req) {
  cfs_errc rc;
  rc = cfs_execute_op(req);
  if (rc != cfs_errc_success && req->error.errc == cfs_errc_success) {
    req->error.errc = rc;
  }
}

/* Platform specific Mutex/Cond/Thread wrappers for C89 */
#if defined(CFS_OS_WINDOWS)
/* Defined via winsock2.h earlier */
#if defined(_MSC_VER) && _MSC_VER < 1500
/* MSVC 2005 fallback */
/*
 * \brief Performs the cfs_cond_init filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_init(cfs_cond_t *c) {
  c->event = CreateEvent(NULL, FALSE, FALSE, NULL);
}
/*
 * \brief Performs the cfs_cond_destroy filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_destroy(cfs_cond_t *c) { CloseHandle(c->event); }
/*
 * \brief Performs the cfs_cond_wait filesystem operation.
 *
 * \param c Argument representing the target resource.
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_wait(cfs_cond_t *c, cfs_mutex_t *m) {
  LeaveCriticalSection(&m->cs);
  WaitForSingleObject(c->event, INFINITE);
  EnterCriticalSection(&m->cs);
}
/*
 * \brief Performs the cfs_cond_signal filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_signal(cfs_cond_t *c) { SetEvent(c->event); }
/*
 * \brief Performs the cfs_cond_broadcast filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_broadcast(cfs_cond_t *c) { SetEvent(c->event); }
#else
/*
 * \brief Performs the cfs_cond_init filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_init(cfs_cond_t *c) {
  InitializeConditionVariable(&c->cv);
}
/*
 * \brief Performs the cfs_cond_destroy filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_destroy(cfs_cond_t *c) {
  memset(&c->cv, 0, sizeof(c->cv));
} /* No-op on Windows */
/*
 * \brief Performs the cfs_cond_wait filesystem operation.
 *
 * \param c Argument representing the target resource.
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_wait(cfs_cond_t *c, cfs_mutex_t *m) {
  SleepConditionVariableCS(&c->cv, &m->cs, INFINITE);
}
/*
 * \brief Performs the cfs_cond_signal filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_signal(cfs_cond_t *c) {
  WakeConditionVariable(&c->cv);
}
/*
 * \brief Performs the cfs_cond_broadcast filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_broadcast(cfs_cond_t *c) {
  WakeAllConditionVariable(&c->cv);
}
#endif

/*
 * \brief Performs the cfs_mutex_init filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_init(cfs_mutex_t *m) {
  InitializeCriticalSection(&m->cs);
}
/*
 * \brief Performs the cfs_mutex_destroy filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_destroy(cfs_mutex_t *m) {
  DeleteCriticalSection(&m->cs);
}
/*
 * \brief Performs the cfs_mutex_lock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_lock(cfs_mutex_t *m) {
  EnterCriticalSection(&m->cs);
}
/*
 * \brief Performs the cfs_mutex_unlock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_unlock(cfs_mutex_t *m) {
  LeaveCriticalSection(&m->cs);
}
#elif defined(CFS_OS_DOS) || !defined(CFS_MULTITHREADED)
/*
 * \brief Performs the cfs_mutex_init filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_init(cfs_mutex_t *m) { m->dummy = 0; }
/*
 * \brief Performs the cfs_mutex_destroy filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_destroy(cfs_mutex_t *m) { m->dummy = 0; }
/*
 * \brief Performs the cfs_mutex_lock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_lock(cfs_mutex_t *m) { m->dummy = 1; }
/*
 * \brief Performs the cfs_mutex_unlock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_unlock(cfs_mutex_t *m) { m->dummy = 0; }

/*
 * \brief Performs the cfs_cond_init filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_init(cfs_cond_t *c) { c->dummy = 0; }
/*
 * \brief Performs the cfs_cond_destroy filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_destroy(cfs_cond_t *c) { c->dummy = 0; }
/*
 * \brief Performs the cfs_cond_wait filesystem operation.
 *
 * \param c Argument representing the target resource.
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_wait(cfs_cond_t *c, cfs_mutex_t *m) {
  c->dummy = m->dummy;
}
/*
 * \brief Performs the cfs_cond_signal filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_signal(cfs_cond_t *c) { c->dummy = 1; }
/*
 * \brief Performs the cfs_cond_broadcast filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_broadcast(cfs_cond_t *c) { c->dummy = 1; }
#else
/*
 * @brief Initializes a POSIX mutex wrapper.
 *
 * @param m Pointer to the mutex structure to initialize.
 */
CFS_INTERNAL void cfs_mutex_init(cfs_mutex_t *m) {
  pthread_mutex_init(&m->m, NULL);
}
/*
 * \brief Performs the cfs_mutex_destroy filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_destroy(cfs_mutex_t *m) {
  pthread_mutex_destroy(&m->m);
}
/*
 * \brief Performs the cfs_mutex_lock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_lock(cfs_mutex_t *m) { pthread_mutex_lock(&m->m); }
/*
 * \brief Performs the cfs_mutex_unlock filesystem operation.
 *
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_mutex_unlock(cfs_mutex_t *m) {
  pthread_mutex_unlock(&m->m);
}

/*
 * @brief Initializes a POSIX condition variable wrapper.
 *
 * @param c Pointer to the condition variable structure to initialize.
 */
CFS_INTERNAL void cfs_cond_init(cfs_cond_t *c) {
  pthread_cond_init(&c->c, NULL);
}
/*
 * \brief Performs the cfs_cond_destroy filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_destroy(cfs_cond_t *c) {
  pthread_cond_destroy(&c->c);
}
/*
 * \brief Performs the cfs_cond_wait filesystem operation.
 *
 * \param c Argument representing the target resource.
 * \param m Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_wait(cfs_cond_t *c, cfs_mutex_t *m) {
  pthread_cond_wait(&c->c, &m->m);
}
/*
 * \brief Performs the cfs_cond_signal filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_signal(cfs_cond_t *c) { pthread_cond_signal(&c->c); }
/*
 * \brief Performs the cfs_cond_broadcast filesystem operation.
 *
 * \param c Argument representing the target resource.
 */
CFS_INTERNAL void cfs_cond_broadcast(cfs_cond_t *c) {
  pthread_cond_broadcast(&c->c);
}
#endif

/* 15, 18. Thread-Safe FIFO Queue */
/**
 * \brief Data structure for cfs_queue_t.
 */
struct cfs_queue_t {
  /** \brief Represents the head enumerator or field data. */
  cfs_request_t *head;
  /** \brief Represents the tail enumerator or field data. */
  cfs_request_t *tail;
  /** \brief Represents the lock enumerator or field data. */
  cfs_mutex_t lock;
  /** \brief Represents the cond enumerator or field data. */
  cfs_cond_t cond;
  /** \brief Represents the shutdown enumerator or field data. */
  cfs_bool shutdown;
};

/**
 * \brief Performs the cfs_queue_init filesystem operation.
 *
 * \param q Argument representing the target resource.
 */
static void cfs_queue_init(cfs_queue_t *q) {
  q->head = NULL;
  q->tail = NULL;
  q->shutdown = cfs_false;
  cfs_mutex_init(&q->lock);
  cfs_cond_init(&q->cond);
}

/**
 * \brief Performs the cfs_queue_destroy filesystem operation.
 *
 * \param q Argument representing the target resource.
 */
static void cfs_queue_destroy(cfs_queue_t *q) {
  cfs_request_t *req;
  while (q->head) {
    req = q->head;
    q->head = req->next;
    cfs_request_release(req);
  }
  cfs_mutex_destroy(&q->lock);
  cfs_cond_destroy(&q->cond);
}

/**
 * \brief Performs the cfs_queue_push filesystem operation.
 *
 * \param q Argument representing the target resource.
 * \param req Argument representing the target resource.
 */
static void cfs_queue_push(cfs_queue_t *q, cfs_request_t *req) {
  cfs_mutex_lock(&q->lock);
  req->next = NULL;
  if (q->tail) {
    q->tail->next = req;
  } else {
    q->head = req;
  }
  q->tail = req;
  cfs_cond_signal(&q->cond);
  cfs_mutex_unlock(&q->lock);
}

/**
 * \brief Pops the next request from a thread-safe FIFO queue.
 *
 * \param q Pointer to the queue.
 * \param wait_for_data Non-zero to block until an item arrives or shutdown.
 * \param out_req Pointer to store the popped request (or NULL if empty).
 */
static void cfs_queue_pop(cfs_queue_t *q, cfs_bool wait_for_data,
                          cfs_request_t **out_req) {
  cfs_request_t *req = NULL;
  cfs_mutex_lock(&q->lock);

  while (q->head == NULL && !q->shutdown && wait_for_data) {
    cfs_cond_wait(&q->cond, &q->lock);
  }

  if (q->head != NULL) {
    req = q->head;
    q->head = req->next;
    if (q->head == NULL) {
      q->tail = NULL;
    }
  }

  cfs_mutex_unlock(&q->lock);
  *out_req = req;
}

/**
 * \brief Performs the cfs_queue_shutdown filesystem operation.
 *
 * \param q Argument representing the target resource.
 */
static void cfs_queue_shutdown(cfs_queue_t *q) {
  cfs_mutex_lock(&q->lock);
  q->shutdown = cfs_true;
  cfs_cond_broadcast(&q->cond);
  cfs_mutex_unlock(&q->lock);
}

/* 16. Thread Pool */
/**
 * \brief Data structure for cfs_thread_pool_t.
 */
struct cfs_thread_pool_t {
  /** \brief Represents the threads enumerator or field data. */
  cfs_thread_t *threads;
  /** \brief Represents the num_threads enumerator or field data. */
  cfs_size_t num_threads;
  /** \brief Represents the work_queue enumerator or field data. */
  cfs_queue_t *work_queue;
  /** \brief Represents the completion_queue enumerator or field data. */
  cfs_queue_t *completion_queue;
};

/* 17. Worker Thread Loop */
#if defined(CFS_OS_WINDOWS) ||                                                 \
    (!defined(CFS_OS_DOS) && defined(CFS_MULTITHREADED))
#if defined(CFS_OS_WINDOWS)
/**
 * \brief Performs the cfs_worker_thread filesystem operation.
 *
 * \param arg Argument representing the target resource.
 * \return 0 on completion.
 */
static DWORD WINAPI cfs_worker_thread(LPVOID arg) {
#else
/**
 * \brief Performs the cfs_worker_thread filesystem operation.
 *
 * \param arg Argument representing the target resource.
 * \return NULL on completion.
 */
static void *cfs_worker_thread(void *arg) {
#endif
  cfs_thread_pool_t *pool = (cfs_thread_pool_t *)arg;
  cfs_request_t *req = NULL;

  for (;;) {
    cfs_queue_pop(pool->work_queue, cfs_true, &req);
    if (!req) {
      /* Cascade shutdown signal to wake up other waiting threads when using
       * event fallback */
      cfs_cond_broadcast(&pool->work_queue->cond);
      break; /* Shutdown condition */
    }

    if (!req->cancelled) {
      cfs_execute_op_inline(req);
    } else {
      cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
    }

    cfs_queue_push(pool->completion_queue, req);
  }

#if defined(CFS_OS_WINDOWS)
  return 0;
#else
  return NULL;
#endif
}
#endif

/**
 * \brief Performs the cfs_thread_pool_create filesystem operation.
 *
 * \param num_threads Argument representing the target resource.
 * \param work Argument representing the target resource.
 * \param comp Argument representing the target resource.
 * \param out_pool Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
static cfs_errc cfs_thread_pool_create(cfs_size_t num_threads,
                                       cfs_queue_t *work, cfs_queue_t *comp,
                                       cfs_thread_pool_t **out_pool) {
#if defined(CFS_OS_WINDOWS) ||                                                 \
    (!defined(CFS_OS_DOS) && defined(CFS_MULTITHREADED))
  cfs_size_t i;
#endif
  cfs_thread_pool_t *pool = NULL;
  cfs_errc rc;
  *out_pool = NULL;

  rc = cfs_calloc(1, sizeof(cfs_thread_pool_t), (void **)&pool);
  if (rc != cfs_errc_success)
    return rc;

  pool->num_threads = 0;
  pool->work_queue = work;
  pool->completion_queue = comp;
  pool->threads = NULL;
  rc = cfs_calloc(num_threads, sizeof(cfs_thread_t), (void **)&(pool->threads));
  if (rc != cfs_errc_success)
    goto cleanup;
  memset(pool->threads, 0, num_threads * sizeof(cfs_thread_t));

#if defined(CFS_OS_WINDOWS) ||                                                 \
    (!defined(CFS_OS_DOS) && defined(CFS_MULTITHREADED))
  for (i = 0; i < num_threads; ++i) {
#if defined(CFS_OS_WINDOWS)
    pool->threads[pool->num_threads].h =
        CreateThread(NULL, 0, cfs_worker_thread, pool, 0, NULL);
    if (pool->threads[pool->num_threads].h)
      pool->num_threads++;
#else
    {
      pthread_t *pt_slot = &pool->threads[pool->num_threads].t;
      int pt_rc = pthread_create(pt_slot, NULL, cfs_worker_thread, pool);
      if (pt_rc == 0)
        pool->num_threads++;
    }
#endif
  }
#endif

  *out_pool = pool;
  return cfs_errc_success;

cleanup:
  cfs_free(pool->threads);
  cfs_free(pool);
  return rc;
}

/**
 * \brief Performs the cfs_thread_pool_destroy filesystem operation.
 *
 * \param pool Argument representing the target resource.
 */
static void cfs_thread_pool_destroy(
#if defined(_MSC_VER) && _MSC_VER >= 1900
    _In_
#endif
    cfs_thread_pool_t *pool) {
#if defined(CFS_OS_WINDOWS) ||                                                 \
    (!defined(CFS_OS_DOS) && defined(CFS_MULTITHREADED))
  cfs_size_t i;
  cfs_thread_t *threads = pool->threads;
#endif

  cfs_queue_shutdown(pool->work_queue);

#if defined(CFS_OS_WINDOWS) ||                                                 \
    (!defined(CFS_OS_DOS) && defined(CFS_MULTITHREADED))
  for (i = 0; i < pool->num_threads; ++i) {
#if defined(CFS_OS_WINDOWS)
    if (threads[i].h != NULL) {
      WaitForSingleObject(threads[i].h, INFINITE);
      CloseHandle(threads[i].h);
    }
#else
    pthread_join(threads[i].t, NULL);
#endif
  }
#endif
  cfs_free(pool->threads);
  cfs_free(pool);
}

/* 13. Non-blocking API variants */
/**
 * \brief Cooperative green-thread worker task executing a single
 * `cfs_request_t`.
 *
 * \param arg Pointer to the `cfs_request_t` to execute.
 */
static void cfs_gt_request_runner(void *arg) {
  cfs_request_t *req = (cfs_request_t *)arg;
  req->error.errc = cfs_greenthread_yield();
  if (!req->cancelled) {
    cfs_execute_op_inline(req);
  } else {
    cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
  }
}

/**
 * \brief Allocates, populates, and dispatches a `cfs_request_t` to `rt`.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param opcode Operation identifier from `cfs_opcode`.
 * \param target Primary path parameter (required).
 * \param dest Optional secondary destination path parameter.
 * \param copy_opts Copy options bitmask.
 * \param uint_arg Scalar unsigned integer parameter.
 * \param res_size Byte size of `result_buffer` to allocate (0 if none).
 * \param cb Completion callback.
 * \param user_data Opaque callback context.
 * \return 0 on success, or non-zero error code on failure.
 */
static cfs_errc cfs_submit_async_op(cfs_runtime_t *rt, int opcode,
                                    const cfs_path *target,
                                    const cfs_path *dest,
                                    cfs_copy_options copy_opts,
                                    cfs_uintmax_t uint_arg, cfs_size_t res_size,
                                    cfs_callback_t cb, void *user_data) {
  cfs_request_t *req;
  cfs_errc rc;
  if (!rt || !target)
    return cfs_errc_invalid_argument;

  rc = cfs_malloc(sizeof(cfs_request_t), (void **)&req);
  if (rc != cfs_errc_success)
    return rc;

  req->opcode = opcode;
  cfs_path_init(&req->target_path);
  cfs_path_init(&req->dest_path);
  req->copy_opts = copy_opts;
  req->uint_arg = uint_arg;
  req->result_buffer = NULL;
  req->result_size = res_size;
  cfs_clear_error(&req->error);
  req->callback = cb;
  req->user_data = user_data;
  req->owner_rt = rt;
  req->next = NULL;
  req->ref_count = 1;
  req->cancelled = cfs_false;

  rc = cfs_path_clone(&req->target_path, target);
  if (rc != cfs_errc_success)
    goto cleanup;
  if (dest) {
    rc = cfs_path_clone(&req->dest_path, dest);
    if (rc != cfs_errc_success)
      goto cleanup;
  }
  if (res_size > 0) {
    rc = cfs_calloc(1, res_size, &req->result_buffer);
    if (rc != cfs_errc_success)
      goto cleanup;
  }

  cfs_dispatch_request(rt, req, cb, user_data);
  return cfs_errc_success;

cleanup:
  cfs_request_destroy_internal(req);
  return rc;
}

/*
 * \brief Schedules an asynchronous operation to remove a file or empty
 * directory.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param cb Callback function to execute upon completion of the asynchronous
 * request. \param user_data Opaque pointer passed back to the user-provided
 * callback. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove_async(cfs_runtime_t *rt,
                                                 const cfs_path *p,
                                                 cfs_callback_t cb,
                                                 void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_remove, p, NULL,
                             cfs_copy_options_none, 0, 0, cb, user_data);
}

/*
 * \brief Schedules an asynchronous operation to retrieve a file\'s size.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param cb Callback function to execute upon completion of the asynchronous
 * request. \param user_data Opaque pointer passed back to the user-provided
 * callback. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_file_size_async(cfs_runtime_t *rt,
                                                    const cfs_path *p,
                                                    cfs_callback_t cb,
                                                    void *user_data) {
  cfs_request_t *req;
  cfs_errc rc;

  if (!rt || !p)
    return cfs_errc_invalid_argument;

  rc = cfs_malloc(sizeof(cfs_request_t), (void **)&req);
  if (rc != cfs_errc_success)
    return rc;

  req->opcode = cfs_opcode_file_size;
  cfs_path_init(&req->target_path);
  cfs_path_init(&req->dest_path);
  req->copy_opts = cfs_copy_options_none;
  req->uint_arg = 0;
  req->result_buffer = NULL;
  req->result_size = sizeof(cfs_uintmax_t);
  cfs_clear_error(&req->error);
  req->callback = cb;
  req->user_data = user_data;
  req->owner_rt = rt;
  req->next = NULL;
  req->ref_count = 1;
  req->cancelled = cfs_false;

  rc = cfs_path_clone(&req->target_path, p);
  if (rc != cfs_errc_success)
    goto cleanup;
  rc = cfs_malloc(req->result_size, (void **)&req->result_buffer);
  if (rc != cfs_errc_success)
    goto cleanup;
  memset(req->result_buffer, 0, req->result_size);

  cfs_dispatch_request(rt, req, cb, user_data);
  return cfs_errc_success;

cleanup:
  cfs_request_destroy_internal(req);
  return rc;
}

/*
 * \brief Schedules an asynchronous recursive removal (`cfs_remove_all`).
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path to remove recursively.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove_all_async(cfs_runtime_t *rt,
                                                     const cfs_path *p,
                                                     cfs_callback_t cb,
                                                     void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_remove_all, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_size_t), cb,
                             user_data);
}

/*
 * \brief Schedules an asynchronous single-directory creation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target directory path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directory_async(cfs_runtime_t *rt,
                                                           const cfs_path *p,
                                                           cfs_callback_t cb,
                                                           void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_create_directory, p, NULL,
                             cfs_copy_options_none, 0, 0, cb, user_data);
}

/*
 * \brief Schedules an asynchronous recursive directory creation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target directory path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_create_directories_async(cfs_runtime_t *rt,
                                                             const cfs_path *p,
                                                             cfs_callback_t cb,
                                                             void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_create_directories, p, NULL,
                             cfs_copy_options_none, 0, 0, cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_copy` operation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param from Source path.
 * \param to Destination path.
 * \param options Copy options bitmask.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_copy_async(cfs_runtime_t *rt, const cfs_path *from, const cfs_path *to,
               cfs_copy_options options, cfs_callback_t cb, void *user_data) {
  if (!to)
    return cfs_errc_invalid_argument;
  return cfs_submit_async_op(rt, cfs_opcode_copy, from, to, options, 0, 0, cb,
                             user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_copy_file` operation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param from Source regular file path.
 * \param to Destination file path.
 * \param options Copy options bitmask.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_copy_file_async(
    cfs_runtime_t *rt, const cfs_path *from, const cfs_path *to,
    cfs_copy_options options, cfs_callback_t cb, void *user_data) {
  if (!to)
    return cfs_errc_invalid_argument;
  return cfs_submit_async_op(rt, cfs_opcode_copy_file, from, to, options, 0, 0,
                             cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_rename` operation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param old_p Existing path.
 * \param new_p Target new path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_rename_async(cfs_runtime_t *rt,
                                                 const cfs_path *old_p,
                                                 const cfs_path *new_p,
                                                 cfs_callback_t cb,
                                                 void *user_data) {
  if (!new_p)
    return cfs_errc_invalid_argument;
  return cfs_submit_async_op(rt, cfs_opcode_rename, old_p, new_p,
                             cfs_copy_options_none, 0, 0, cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_resize_file` operation.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target file path.
 * \param size New file size in bytes.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_resize_file_async(cfs_runtime_t *rt,
                                                      const cfs_path *p,
                                                      cfs_uintmax_t size,
                                                      cfs_callback_t cb,
                                                      void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_resize_file, p, NULL,
                             cfs_copy_options_none, size, 0, cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_status` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_status_async(cfs_runtime_t *rt,
                                                 const cfs_path *p,
                                                 cfs_callback_t cb,
                                                 void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_status, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_file_status),
                             cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_symlink_status` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_symlink_status_async(cfs_runtime_t *rt,
                                                         const cfs_path *p,
                                                         cfs_callback_t cb,
                                                         void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_symlink_status, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_file_status),
                             cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_exists_path` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_exists_async(cfs_runtime_t *rt,
                                                 const cfs_path *p,
                                                 cfs_callback_t cb,
                                                 void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_exists, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_bool), cb,
                             user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_is_empty_path` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_is_empty_async(cfs_runtime_t *rt,
                                                   const cfs_path *p,
                                                   cfs_callback_t cb,
                                                   void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_is_empty, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_bool), cb,
                             user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_space` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_space_async(cfs_runtime_t *rt,
                                                const cfs_path *p,
                                                cfs_callback_t cb,
                                                void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_space, p, NULL,
                             cfs_copy_options_none, 0, sizeof(cfs_space_info),
                             cb, user_data);
}

/*
 * \brief Schedules an asynchronous `cfs_last_write_time` query.
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path.
 * \param cb Completion callback.
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_last_write_time_async(cfs_runtime_t *rt,
                                                          const cfs_path *p,
                                                          cfs_callback_t cb,
                                                          void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_last_write_time, p, NULL,
                             cfs_copy_options_none, 0,
                             sizeof(cfs_file_time_type), cb, user_data);
}

/*
 * \brief Performs the cfs_runtime_init filesystem operation.
 *
 * \param config Argument representing the target resource.
 * \param out_rt Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_runtime_init(const cfs_runtime_config *config, cfs_runtime_t **out_rt,
                 cfs_error_code *ec) {
  cfs_runtime_t *rt;
  cfs_errc rc;
  cfs_clear_error(ec);
  if (!out_rt) {
    cfs_set_error(ec, 0, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }
  *out_rt = NULL;

  if (!config) {
    cfs_set_error(ec, 22, cfs_errc_invalid_argument);
    return cfs_errc_invalid_argument;
  }

  rc = cfs_malloc(sizeof(cfs_runtime_t), (void **)&rt);
  if (rc != cfs_errc_success) {
    cfs_set_error(ec, 12, rc);
    return rc;
  }

  rt->config = *config;
  rt->work_queue = NULL;
  rt->completion_queue = NULL;
  rt->thread_pool = NULL;
  rt->ipc_pipe = NULL;
  rt->gt_sched = NULL;
  rt->has_sandbox = cfs_false;
  cfs_path_init(&rt->sandbox_root);
  rt->sandbox_restrict_symlinks = cfs_false;
  rt->sandbox_read_only = cfs_false;

  if (rt->config.mode != cfs_modality_sync) {
    rc = cfs_malloc(sizeof(cfs_queue_t), (void **)&(rt->work_queue));
    if (rc != cfs_errc_success)
      goto cleanup;
    cfs_queue_init(rt->work_queue);

    rc = cfs_malloc(sizeof(cfs_queue_t), (void **)&(rt->completion_queue));
    if (rc != cfs_errc_success)
      goto cleanup;
    cfs_queue_init(rt->completion_queue);

    if (rt->config.mode == cfs_modality_async ||
        rt->config.mode == cfs_modality_multithread) {
      rc = cfs_thread_pool_create(
          rt->config.thread_pool_size > 0 ? rt->config.thread_pool_size : 4,
          rt->work_queue, rt->completion_queue, &rt->thread_pool);
    } else if (rt->config.mode == cfs_modality_greenthread) {
      rc = cfs_greenthread_scheduler_init(&rt->gt_sched);
    } else if (rt->config.mode == cfs_modality_message_passing) {
      rc = cfs_message_pipe_create(rt->config.ipc_path ? rt->config.ipc_path
                                                       : CFS_STR("cfs_ipc"),
                                   &rt->ipc_pipe);
    }
    if (rc != cfs_errc_success)
      goto cleanup;
  }

  *out_rt = rt;
  return cfs_errc_success;

cleanup:
  cfs_set_error(ec, 0, rc);
  cfs_runtime_destroy(rt);
  return rc;
}

/*
 * \brief Performs the cfs_runtime_destroy filesystem operation.
 *
 * \param runtime Argument representing the target resource.
 */
CFS_API void cfs_runtime_destroy(cfs_runtime_t *runtime) {
  if (!runtime)
    return;

  if (runtime->thread_pool) {
    cfs_thread_pool_destroy(runtime->thread_pool);
  }
  if (runtime->gt_sched) {
    cfs_greenthread_scheduler_destroy(runtime->gt_sched);
  }
  if (runtime->ipc_pipe) {
    cfs_message_pipe_destroy(runtime->ipc_pipe);
  }
  if (runtime->work_queue) {
    cfs_queue_destroy(runtime->work_queue);
    cfs_free(runtime->work_queue);
  }
  if (runtime->completion_queue) {
    cfs_queue_destroy(runtime->completion_queue);
    cfs_free(runtime->completion_queue);
  }
  cfs_path_destroy(&runtime->sandbox_root);

  cfs_free(runtime);
}

/*
 * \brief Performs the cfs_dispatch_request filesystem operation.
 *
 * \param runtime Argument representing the target resource.
 * \param req Argument representing the target resource.
 * \param cb Callback function to execute upon completion of the asynchronous
 * request. \param user_data Opaque pointer passed back to the user-provided
 * callback.
 */
CFS_API void cfs_dispatch_request(cfs_runtime_t *runtime, cfs_request_t *req,
                                  cfs_callback_t cb, void *user_data) {
  if (!runtime || !req)
    return;

  if (req->ref_count <= 0)
    req->ref_count = 1;
  req->callback = cb;
  req->user_data = user_data;
  req->owner_rt = runtime;

  if (runtime->config.mode == cfs_modality_sync) {
    if (!req->cancelled) {
      cfs_execute_op_inline(req);
    } else {
      cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
    }
    if (req->callback) {
      req->callback(req, req->user_data);
    }
    cfs_request_release(req);
  } else {
    cfs_queue_push(runtime->work_queue, req);
  }
}

/* 19. cfs_runtime_poll() */
/*
 * \brief Processes completed asynchronous requests and executes their
 * callbacks.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_runtime_poll(cfs_runtime_t *rt) {
  cfs_request_t *req = NULL;
  cfs_errc rc = cfs_errc_success;
  if (!rt || !rt->completion_queue)
    return cfs_errc_success;

  if (!rt->thread_pool) {
    for (;;) {
      cfs_queue_pop(rt->work_queue, cfs_false, &req);
      if (!req)
        break;
      if (rt->config.mode == cfs_modality_greenthread) {
        cfs_greenthread_t *gt = NULL;
        if (cfs_greenthread_spawn(cfs_gt_request_runner, req, &gt) !=
            cfs_errc_success) {
          cfs_set_error(&req->error, 12, cfs_errc_not_enough_memory);
          goto cleanup_gt_poll;
        }
        req->error.errc = cfs_greenthread_scheduler_schedule(rt->gt_sched, gt);
        rc = cfs_greenthread_scheduler_run(rt->gt_sched);
      cleanup_gt_poll:
        cfs_greenthread_destroy(gt);
      } else if (rt->config.mode == cfs_modality_message_passing) {
        void *sbuf = NULL;
        void *rbuf = NULL;
        cfs_size_t ssz = 0;
        cfs_size_t rsz = 0;
        cfs_request_t *wreq = NULL;
        cfs_errc mp_rc;
        if (req->cancelled) {
          cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
          goto cleanup_msg_poll;
        }
        mp_rc = cfs_serialize_request(req, &sbuf, &ssz);
        if (mp_rc != cfs_errc_success) {
          cfs_set_error(&req->error, 12, mp_rc);
          goto cleanup_msg_poll;
        }
        mp_rc = cfs_message_pipe_send(rt->ipc_pipe, sbuf, ssz);
        if (mp_rc != cfs_errc_success) {
          cfs_set_error(&req->error, 5, mp_rc);
          goto cleanup_msg_poll;
        }
        mp_rc = cfs_message_pipe_recv(rt->ipc_pipe, &rbuf, &rsz);
        if (mp_rc != cfs_errc_success) {
          cfs_set_error(&req->error, 5, mp_rc);
          goto cleanup_msg_poll;
        }
        mp_rc = cfs_deserialize_request(rbuf, rsz, &wreq);
        if (mp_rc != cfs_errc_success) {
          cfs_set_error(&req->error, 12, mp_rc);
          goto cleanup_msg_poll;
        }
        wreq->owner_rt = rt;
        wreq->result_buffer = req->result_buffer;
        wreq->result_size = req->result_size;
        cfs_execute_op_inline(wreq);
        req->error = wreq->error;
      cleanup_msg_poll:
        if (wreq) {
          wreq->result_buffer = NULL;
          cfs_request_release(wreq);
        }
        cfs_free(rbuf);
        cfs_free(sbuf);
      } else {
        if (!req->cancelled) {
          cfs_execute_op_inline(req);
        } else {
          cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
        }
      }
      cfs_queue_push(rt->completion_queue, req);
    }
  }
#if !defined(CFS_OS_WINDOWS) &&                                                \
    (defined(CFS_OS_DOS) || !defined(CFS_MULTITHREADED))
  else if (rt->work_queue) {
    for (;;) {
      cfs_queue_pop(rt->work_queue, cfs_false, &req);
      if (!req) {
        break;
      }
      if (!req->cancelled) {
        cfs_execute_op_inline(req);
      } else {
        cfs_set_error(&req->error, 125, cfs_errc_operation_canceled);
      }
      cfs_queue_push(rt->completion_queue, req);
    }
  }
#endif

  for (;;) {
    cfs_queue_pop(rt->completion_queue, cfs_false, &req);
    if (!req) {
      break;
    }
    if (req->callback) {
      req->callback(req, req->user_data);
    }
    cfs_request_release(req);
  }
  return rc;
}

/* Phase 3: Platform-Specific Async & Message Passing Implementations */

/*
 * \brief Performs the cfs_request_retain filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
CFS_API void cfs_request_retain(cfs_request_t *req) {
  if (req) {
#if defined(CFS_OS_WINDOWS)
    InterlockedIncrement((LONG volatile *)&req->ref_count);
#elif defined(CFS_COMPILER_GCC) || defined(CFS_COMPILER_CLANG)
    __atomic_fetch_add(&req->ref_count, 1, __ATOMIC_SEQ_CST);
#else
    req->ref_count++; /* Unsafe fallback */
#endif
  }
}

/*
 * \brief Performs the cfs_request_destroy_internal filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
CFS_INTERNAL void cfs_request_destroy_internal(cfs_request_t *req) {
  cfs_path_destroy(&req->target_path);
  cfs_path_destroy(&req->dest_path);
  if (req->result_buffer) {
    if (req->opcode == cfs_opcode_dir_itr_init &&
        req->result_size >= sizeof(cfs_directory_iterator *)) {
      cfs_directory_iterator *open_it = NULL;
      CFS_MEMCPY_SAFE(&open_it, sizeof(open_it), req->result_buffer,
                      sizeof(open_it));
      if (open_it)
        cfs_dir_itr_close(open_it);
    }
    cfs_free(req->result_buffer);
  }
  cfs_free(req);
}

/*
 * \brief Performs the cfs_request_release filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
CFS_API void cfs_request_release(cfs_request_t *req) {
  int new_val;
  if (!req)
    return;

#if defined(CFS_OS_WINDOWS)
  new_val = InterlockedDecrement((LONG volatile *)&req->ref_count);
#elif defined(CFS_COMPILER_GCC) || defined(CFS_COMPILER_CLANG)
  new_val = __atomic_sub_fetch(&req->ref_count, 1, __ATOMIC_SEQ_CST);
#else
  new_val = --req->ref_count;
#endif

  if (new_val == 0) {
    cfs_request_destroy_internal(req);
  }
}

/*
 * \brief Performs the cfs_cancel_request filesystem operation.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param req Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_cancel_request(cfs_runtime_t *rt,
                                                   cfs_request_t *req) {
  if (!rt || !req)
    return cfs_errc_invalid_argument;
  req->cancelled = cfs_true;
  return cfs_errc_success;
}

/* Phase 5.7: Integration Implementations */

/*
 * \brief Performs the cfs_dir_itr_init_async filesystem operation.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param p Pointer to the `cfs_path` object to evaluate or modify.
 * \param cb Callback function to execute upon completion of the asynchronous
 * request. \param user_data Opaque pointer passed back to the user-provided
 * callback. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_dir_itr_init_async(cfs_runtime_t *rt,
                                                       const cfs_path *p,
                                                       cfs_callback_t cb,
                                                       void *user_data) {
  return cfs_submit_async_op(rt, cfs_opcode_dir_itr_init, p, NULL,
                             cfs_copy_options_none, 0,
                             sizeof(cfs_directory_iterator *), cb, user_data);
}

/*
 * \brief Performs the cfs_runtime_set_sandbox filesystem operation.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param config Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_runtime_set_sandbox(cfs_runtime_t *rt, const cfs_sandbox_config *config) {
  cfs_path new_root;
  cfs_errc rc = cfs_errc_success;
  if (!rt || !config)
    return cfs_errc_invalid_argument;
  cfs_path_init(&new_root);
  if (config->root_chroot.str && config->root_chroot.length > 0) {
    rc = cfs_weakly_canonical(&config->root_chroot, &new_root, NULL);
    if (rc != cfs_errc_success)
      goto cleanup;
  }
  cfs_path_swap(&rt->sandbox_root, &new_root);
  rt->sandbox_restrict_symlinks = config->restrict_symlinks;
  rt->sandbox_read_only = config->read_only;
  rt->has_sandbox = cfs_true;
cleanup:
  cfs_path_destroy(&new_root);
  return rc;
}
