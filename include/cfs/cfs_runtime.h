/**
 * \file cfs_runtime.h
 * \brief Execution runtime modalities, async filesystem dispatch, sandbox, IPC,
 * and green threads.
 */
#ifndef CFS_RUNTIME_H
#define CFS_RUNTIME_H

/* clang-format off */
#include "cfs/cfs_dir.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Phase 5.5: Execution Context & Modality */

/* 1. Define the cfs_modality enum */
/**
 * @brief Defines the execution strategy for asynchronous requests (e.g. sync,
 * threadpool, multiprocess).
 */
typedef enum cfs_modality {
  /** @brief Represents the cfs_modality_sync enumerator or field data. */
  cfs_modality_sync,
  /** @brief Represents the cfs_modality_async enumerator or field data. */
  cfs_modality_async,
  /** @brief Represents the cfs_modality_multithread enumerator or field data.
   */
  cfs_modality_multithread,
  /** @brief Represents the cfs_modality_singlethread enumerator or field data.
   */
  cfs_modality_singlethread,
  /** @brief Represents the cfs_modality_multiprocess enumerator or field data.
   */
  cfs_modality_multiprocess,
  /** @brief Represents the cfs_modality_greenthread enumerator or field data.
   */
  cfs_modality_greenthread,
  /** @brief Message passing modality. */ cfs_modality_message_passing
} cfs_modality;

/* 2. Define cfs_runtime_config struct */
/**
 * @brief Configuration payload defining the modality and thread constraints of
 * the runtime.
 */
typedef struct cfs_runtime_config {
  /** @brief Represents the mode enumerator or field data. */
  cfs_modality mode;
  /** @brief Represents the thread_pool_size enumerator or field data. */
  cfs_size_t thread_pool_size;
  /** @brief Represents the ipc_path enumerator or field data. */
  const cfs_char_t *ipc_path;
} cfs_runtime_config;

/* 3. Create the opaque cfs_runtime_t struct */
/** @brief Opaque execution runtime context handle. */
typedef struct cfs_runtime_t cfs_runtime_t;

/* 6. Introduce cfs_request_t struct */
/** @brief Forward declaration for deferred filesystem operation request. */
typedef struct cfs_request_t cfs_request_t;

/** \brief Unified callback function pointer type for async operations. */
typedef void (*cfs_callback_t)(cfs_request_t *req, void *user_data);

/* The cfs_request_t struct represents an abstract file system operation */
/**
 * \brief Abstract payload representing a deferred filesystem operation.
 */
struct cfs_request_t {
  /** \brief Identifier indicating the specific file operation to perform. */
  int opcode;
  /** \brief Primary path parameter for the operation. */
  cfs_path target_path;
  /** \brief Secondary path parameter for copy or rename operations. */
  cfs_path dest_path;
  /** \brief Copy options bitmask for `cfs_copy` and `cfs_copy_file`. */
  cfs_copy_options copy_opts;
  /** \brief Unsigned scalar argument (such as target size for `resize_file`).
   */
  cfs_uintmax_t uint_arg;
  /** \brief Dynamically allocated buffer to hold operation results. */
  void *result_buffer;
  /** \brief Byte size of the allocated result buffer. */
  cfs_size_t result_size;
  /** \brief Structure to capture any error generated during the operation. */
  cfs_error_code error;
  /** \brief User-defined function pointer triggered upon operation completion.
   */
  cfs_callback_t callback;
  /** \brief Opaque context pointer passed to the callback function. */
  void *user_data;
  /** \brief Owning runtime context used to enforce active sandbox policies. */
  cfs_runtime_t *owner_rt;
  /** \brief Pointer to the next request object in a linked list or queue. */
  struct cfs_request_t *next;
  /** \brief Thread-safe counter tracking active references to this request. */
  int ref_count;
  /** \brief Boolean flag marking the request for early termination. */
  cfs_bool cancelled;
};

/** \brief 4. Implement cfs_runtime_init() */
/**
 * \brief Performs the cfs_runtime_init filesystem operation.
 *
 * \param config Argument representing the target resource.
 * \param out_rt Argument representing the target resource.
 * \param ec Pointer to a `cfs_error_code` structure to store any operational
 * errors. \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_runtime_init(const cfs_runtime_config *config, cfs_runtime_t **out_rt,
                 cfs_error_code *ec);

/** \brief 5. Implement cfs_runtime_destroy() */
/**
 * \brief Performs the cfs_runtime_destroy filesystem operation.
 *
 * \param runtime Argument representing the target resource.
 */
CFS_API void cfs_runtime_destroy(cfs_runtime_t *runtime);

/** \brief 9. Create generic request dispatcher internal function */
/**
 * \brief Performs the cfs_dispatch_request filesystem operation.
 *
 * \param runtime Argument representing the target resource.
 * \param req Argument representing the target resource.
 * \param cb Callback function to execute upon completion of the asynchronous
 * request. \param user_data Opaque pointer passed back to the user-provided
 * callback.
 */
CFS_API void cfs_dispatch_request(cfs_runtime_t *runtime, cfs_request_t *req,
                                  cfs_callback_t cb, void *user_data);

/* 33. Implement CFS_IMPLEMENTATION macro pattern */
/* 40. Finalize the unified cross-platform header structure layout. */

/* Phase 5.6: Deferred Execution and Asynchronous Base */

/* 11. Opcodes */
/**
 * \brief Internal identifiers dictating the specific asynchronous operation to
 * execute.
 */
typedef enum cfs_opcode {
  /** \brief Represents the cfs_opcode_none enumerator or field data. */
  cfs_opcode_none = 0,
  /** \brief Represents the cfs_opcode_remove enumerator or field data. */
  cfs_opcode_remove,
  /** \brief Represents the cfs_opcode_remove_all enumerator or field data. */
  cfs_opcode_remove_all,
  /** \brief Represents the cfs_opcode_create_directory enumerator or field
     data. */
  cfs_opcode_create_directory,
  /** \brief Represents the cfs_opcode_create_directories enumerator or field
     data. */
  cfs_opcode_create_directories,
  /** \brief Recursive or shallow directory/file copy operation. */
  cfs_opcode_copy,
  /** \brief Represents the cfs_opcode_copy_file enumerator or field data. */
  cfs_opcode_copy_file,
  /** \brief Represents the cfs_opcode_rename enumerator or field data. */
  cfs_opcode_rename,
  /** \brief File truncation or extension operation. */
  cfs_opcode_resize_file,
  /** \brief Represents the cfs_opcode_file_size enumerator or field data. */
  cfs_opcode_file_size,
  /** \brief Represents the cfs_opcode_status enumerator or field data. */
  cfs_opcode_status,
  /** \brief Represents the cfs_opcode_symlink_status enumerator or field data.
   */
  cfs_opcode_symlink_status,
  /** \brief Represents the cfs_opcode_exists enumerator or field data. */
  cfs_opcode_exists,
  /** \brief Represents the cfs_opcode_is_empty enumerator or field data. */
  cfs_opcode_is_empty,
  /** \brief Represents the cfs_opcode_space enumerator or field data. */
  cfs_opcode_space,
  /** \brief Last write time operation. */ cfs_opcode_last_write_time,
  /** \brief Directory iterator init operation. */ cfs_opcode_dir_itr_init
} cfs_opcode;

/** \brief Forward declaration for internal mutex structure. */
typedef struct cfs_mutex_t cfs_mutex_t;
/** \brief Forward declaration for internal condition variable structure. */
typedef struct cfs_cond_t cfs_cond_t;
/** \brief Forward declaration for internal thread structure. */
typedef struct cfs_thread_t cfs_thread_t;

/** \brief Thread-Safe FIFO Queue. */
typedef struct cfs_queue_t cfs_queue_t;

/** \brief Thread Pool. */
typedef struct cfs_thread_pool_t cfs_thread_pool_t;

/** \brief 13. Non-blocking API variants */
/**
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
                                                 void *user_data);
/**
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
                                                    void *user_data);
/**
 * \brief Schedules an asynchronous recursive removal (`cfs_remove_all`).
 *
 * \param rt Active `cfs_runtime_t` context.
 * \param p Target path to remove recursively.
 * \param cb Completion callback (`result_buffer` holds `cfs_size_t` count).
 * \param user_data Opaque user pointer.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_remove_all_async(cfs_runtime_t *rt,
                                                     const cfs_path *p,
                                                     cfs_callback_t cb,
                                                     void *user_data);
/**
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
                                                           void *user_data);
/**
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
                                                             void *user_data);
/**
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
               cfs_copy_options options, cfs_callback_t cb, void *user_data);
/**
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
    cfs_copy_options options, cfs_callback_t cb, void *user_data);
/**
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
                                                 void *user_data);
/**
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
                                                      void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_status` query (`result_buffer` holds
 * `cfs_file_status`).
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
                                                 void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_symlink_status` query (`result_buffer`
 * holds `cfs_file_status`).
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
                                                         void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_exists_path` query (`result_buffer`
 * holds `cfs_bool`).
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
                                                 void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_is_empty_path` query (`result_buffer`
 * holds `cfs_bool`).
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
                                                   void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_space` query (`result_buffer` holds
 * `cfs_space_info`).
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
                                                void *user_data);
/**
 * \brief Schedules an asynchronous `cfs_last_write_time` query (`result_buffer`
 * holds `cfs_file_time_type`).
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
                                                          void *user_data);

/** \brief 19. cfs_runtime_poll() */
/**
 * \brief Processes completed asynchronous requests and executes their
 * callbacks.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_runtime_poll(cfs_runtime_t *rt);

/* Phase 3: Platform-Specific Async & Message Passing */

/** \brief 29. Reference counting to cfs_request_t */
/**
 * \brief Performs the cfs_request_retain filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
CFS_API void cfs_request_retain(cfs_request_t *req);
/**
 * \brief Performs the cfs_request_release filesystem operation.
 *
 * \param req Argument representing the target resource.
 */
CFS_API void cfs_request_release(cfs_request_t *req);

/** \brief 30. Implement cancellation logic */
/**
 * \brief Performs the cfs_cancel_request filesystem operation.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param req Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_cancel_request(cfs_runtime_t *rt,
                                                   cfs_request_t *req);

/** \brief Forward declaration for io_uring context configuration. */
typedef struct cfs_io_uring_context cfs_io_uring_context;
/** \brief Forward declaration for IOCP context configuration. */
typedef struct cfs_iocp_context cfs_iocp_context;

/** \brief Forward declaration for message pipe. */
typedef struct cfs_message_pipe cfs_message_pipe;
/**
 * \brief Performs the cfs_message_pipe_create filesystem operation.
 *
 * \param path Argument representing the target resource.
 * \param out_pipe Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_message_pipe_create(const cfs_char_t *path, cfs_message_pipe **out_pipe);
/**
 * \brief Writes a framed message payload into a `cfs_message_pipe`.
 *
 * \param pipe Active message pipe handle.
 * \param data Pointer to message bytes to transmit.
 * \param size Number of bytes in `data`.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_message_pipe_send(cfs_message_pipe *pipe,
                                                      const void *data,
                                                      cfs_size_t size);
/**
 * \brief Reads the next framed message payload from a `cfs_message_pipe`.
 *
 * \param pipe Active message pipe handle.
 * \param out_buf Output pointer receiving heap-allocated message buffer (caller
 * frees via `cfs_free`).
 * \param out_size Output byte length of the received message.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_message_pipe_recv(cfs_message_pipe *pipe,
                                                      void **out_buf,
                                                      cfs_size_t *out_size);
/**
 * \brief Performs the cfs_message_pipe_destroy filesystem operation.
 *
 * \param pipe Argument representing the target resource.
 */
CFS_API void cfs_message_pipe_destroy(cfs_message_pipe *pipe);
/**
 * \brief Performs the cfs_serialize_request filesystem operation.
 *
 * \param req Argument representing the target resource.
 * \param buffer Argument representing the target resource.
 * \param size Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_serialize_request(const cfs_request_t *req,
                                                      void **buffer,
                                                      cfs_size_t *size);
/**
 * \brief Performs the cfs_deserialize_request filesystem operation.
 *
 * \param buffer Argument representing the target resource.
 * \param size Argument representing the target resource.
 * \param req Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_deserialize_request(const void *buffer,
                                                        cfs_size_t size,
                                                        cfs_request_t **req);

/* Phase 4: Multiprocessing and Greenthreads */

/* 31. Multiprocess modality backend (Process Handles) */
/** @brief Opaque handle representing a spawned child process. */
typedef struct cfs_process_t cfs_process_t;
/**
 * \brief Performs the cfs_process_spawn filesystem operation.
 *
 * \param executable Argument representing the target resource.
 * \param out_proc Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_process_spawn(const cfs_char_t *executable,
                                                  cfs_process_t **out_proc);
/**
 * \brief Performs the cfs_process_wait filesystem operation.
 *
 * \param proc Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_process_wait(cfs_process_t *proc);
/**
 * \brief Performs the cfs_process_destroy filesystem operation.
 *
 * \param proc Argument representing the target resource.
 */
CFS_API void cfs_process_destroy(cfs_process_t *proc);

/* 32. Shared Memory (shm) segments */
/** @brief Opaque handle representing a shared memory segment. */
typedef struct cfs_shm_segment cfs_shm_segment;
/**
 * @brief Performs the cfs_shm_create filesystem operation.
 *
 * @param size Argument representing the target resource.
 * @param name Argument representing the target resource.
 * @param out_shm Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_shm_create(cfs_size_t size,
                                               const cfs_char_t *name,
                                               cfs_shm_segment **out_shm);
/**
 * @brief Performs the cfs_shm_map filesystem operation.
 *
 * @param shm Argument representing the target resource.
 * @param out Pointer to store the result of the shm_map operation.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_shm_map(cfs_shm_segment *shm, void **out);
/**
 * @brief Performs the cfs_shm_unmap filesystem operation.
 *
 * @param shm Argument representing the target resource.
 * @param addr Argument representing the target resource.
 */
CFS_API void cfs_shm_unmap(cfs_shm_segment *shm, void *addr);
/**
 * @brief Performs the cfs_shm_destroy filesystem operation.
 *
 * @param shm Argument representing the target resource.
 */
CFS_API void cfs_shm_destroy(cfs_shm_segment *shm);

/* 33. Multiprocess semaphore */
/** @brief Opaque handle representing a named semaphore. */
typedef struct cfs_named_semaphore cfs_named_semaphore;
/**
 * @brief Performs the cfs_named_semaphore_create filesystem operation.
 *
 * @param name Argument representing the target resource.
 * @param initial_count Argument representing the target resource.
 * @param out_sem Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_named_semaphore_create(
    const cfs_char_t *name, int initial_count, cfs_named_semaphore **out_sem);
/**
 * @brief Performs the cfs_named_semaphore_wait filesystem operation.
 *
 * @param sem Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_wait(cfs_named_semaphore *sem);
/**
 * @brief Attempts to decrement a named semaphore without blocking.
 *
 * @param sem Active named semaphore handle.
 * @param out_acquired Set to `cfs_true` if decremented, or `cfs_false` if count
 * was zero.
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_try_wait(cfs_named_semaphore *sem, cfs_bool *out_acquired);
/**
 * @brief Performs the cfs_named_semaphore_post filesystem operation.
 *
 * @param sem Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_post(cfs_named_semaphore *sem);
/**
 * @brief Performs the cfs_named_semaphore_destroy filesystem operation.
 *
 * @param sem Argument representing the target resource.
 */
CFS_API void cfs_named_semaphore_destroy(cfs_named_semaphore *sem);

/** @brief Forward declaration for greenthread structure. */
typedef struct cfs_greenthread_t cfs_greenthread_t;
/** @brief Function pointer type for greenthread entry points. */
typedef void (*cfs_greenthread_func)(void *);

/**
 * @brief Performs the cfs_greenthread_spawn filesystem operation.
 *
 * @param func Argument representing the target resource.
 * @param arg Argument representing the target resource.
 * @param out_gt Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_spawn(
    cfs_greenthread_func func, void *arg, cfs_greenthread_t **out_gt);
/**
 * @brief Performs the cfs_greenthread_yield filesystem operation.
 *
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_yield(void);
/**
 * @brief Performs the cfs_greenthread_destroy filesystem operation.
 *
 * @param gt Argument representing the target resource.
 */
CFS_API void cfs_greenthread_destroy(cfs_greenthread_t *gt);

/* 36. Greenthread scheduler */
/** @brief Opaque handle representing a cooperative greenthread scheduler. */
typedef struct cfs_greenthread_scheduler cfs_greenthread_scheduler;
/**
 * @brief Initializes a greenthread scheduler.
 *
 * @param out_sched Pointer to store the initialized scheduler.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_greenthread_scheduler_init(cfs_greenthread_scheduler **out_sched);
/**
 * @brief Enqueues a spawned green thread onto a cooperative scheduler.
 *
 * @param sched Target scheduler.
 * @param gt Spawned green thread handle to enqueue.
 * @return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_scheduler_schedule(
    cfs_greenthread_scheduler *sched, cfs_greenthread_t *gt);
/**
 * @brief Performs the cfs_greenthread_scheduler_run filesystem operation.
 *
 * @param sched Argument representing the target resource.
 * @return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_greenthread_scheduler_run(cfs_greenthread_scheduler *sched);
/**
 * @brief Destroys a greenthread scheduler.
 *
 * @param sched Argument representing the target resource to destroy.
 */
CFS_API void
cfs_greenthread_scheduler_destroy(cfs_greenthread_scheduler *sched);

/* Phase 5.7: Integration, APIs, and Validation */

/** @brief Convenience macro dispatching remove synchronously or asynchronously.
 */
#define CFS_REMOVE(rt, path, cb, ud)                                           \
  (((const cfs_runtime_t *)(rt) != (const cfs_runtime_t *)0)                   \
       ? cfs_remove_async((cfs_runtime_t *)(rt), (path), (cb), (ud))           \
       : cfs_remove((path), (cfs_error_code *)0))

/* 42. Integrate new context parameter into directory iterators */
/** @brief Opaque handle for asynchronous directory iteration. */
typedef struct cfs_directory_iterator_async cfs_directory_iterator_async;
/**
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
                                                       void *user_data);

/* 43. Multi-process sandbox config */
/**
 * \brief Data structure for cfs_sandbox_config.
 */
typedef struct cfs_sandbox_config {
  /** \brief Represents the root_chroot enumerator or field data. */
  cfs_path root_chroot;
  /** \brief Represents the restrict_symlinks enumerator or field data. */
  cfs_bool restrict_symlinks;
  /** \brief Non-zero to block all mutating filesystem operations. */
  cfs_bool read_only;
} cfs_sandbox_config;

/**
 * \brief Performs the cfs_runtime_set_sandbox filesystem operation.
 *
 * \param rt Pointer to the active `cfs_runtime_t` execution context.
 * \param config Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_runtime_set_sandbox(cfs_runtime_t *rt, const cfs_sandbox_config *config);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_RUNTIME_H */
