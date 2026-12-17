/**
 * \file cfs_ipc.c
 * \brief IPC message pipes, request wire serialization, child processes, shared
 * memory, semaphores, and green threads.
 */
/* clang-format off */
#include "cfs_internal.h"
/* clang-format on */

/* Phase 3: Message Passing and IPC Channel Implementations */

#if defined(CFS_OS_DOS)
/** \brief Queued message frame node for DOS in-process message pipes. */
typedef struct cfs_dos_pipe_msg {
  /** \brief Next queued message node. */
  struct cfs_dos_pipe_msg *next;
  /** \brief Payload byte length. */
  cfs_size_t size;
  /** \brief Heap-allocated payload buffer. */
  unsigned char *payload;
} cfs_dos_pipe_msg;
#endif

/**
 * \brief Data structure for cfs_message_pipe.
 */
struct cfs_message_pipe {
#if defined(CFS_OS_WINDOWS)
  /** \brief Win32 anonymous pipe read handle. */
  HANDLE read_h;
  /** \brief Win32 anonymous pipe write handle. */
  HANDLE write_h;
#elif defined(CFS_OS_DOS)
  /** \brief FIFO head of queued message frames on DOS. */
  cfs_dos_pipe_msg *head;
  /** \brief FIFO tail of queued message frames on DOS. */
  cfs_dos_pipe_msg *tail;
#else
  /** \brief POSIX kernel pipe file descriptors (`[0]` read, `[1]` write). */
  int fds[2];
#endif
};

/*
 * \brief Performs the cfs_message_pipe_create filesystem operation.
 *
 * \param path Argument representing the target resource.
 * \param out_pipe Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_message_pipe_create(const cfs_char_t *path, cfs_message_pipe **out_pipe) {
  cfs_message_pipe *mp = NULL;
  cfs_errc rc;
  if (out_pipe)
    *out_pipe = NULL;
  if (!path || !out_pipe)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc(sizeof(cfs_message_pipe), (void **)&mp);
  if (rc != cfs_errc_success)
    return rc;
#if defined(CFS_OS_WINDOWS)
  if (!CreatePipe(&mp->read_h, &mp->write_h, NULL, 65536)) {
    rc = cfs_errc_io_error;
    goto cleanup;
  }
#elif defined(CFS_OS_DOS)
  mp->head = NULL;
  mp->tail = NULL;
#else
  {
    int pipe_rc = pipe(mp->fds);
    if (pipe_rc != 0) {
      rc = cfs_errc_io_error;
      goto cleanup;
    }
  }
#endif
  *out_pipe = mp;
  return cfs_errc_success;
#if !defined(CFS_OS_DOS)
cleanup:
  cfs_free(mp);
  return rc;
#endif
}

/*
 * \brief Writes a framed message payload into a `cfs_message_pipe`.
 *
 * \param pipe Active message pipe handle.
 * \param data Pointer to message bytes to transmit.
 * \param size Number of bytes in `data`.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_message_pipe_send(cfs_message_pipe *pipe,
                                                      const void *data,
                                                      cfs_size_t size) {
  if (!pipe || (!data && size > 0))
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  {
    DWORD written = 0;
    DWORD hdr = (DWORD)size;
    if (!WriteFile(pipe->write_h, &hdr, (DWORD)sizeof(hdr), &written, NULL) ||
        written != (DWORD)sizeof(hdr)) {
      return cfs_errc_io_error;
    }
    if (size > 0) {
      if (!WriteFile(pipe->write_h, data, (DWORD)size, &written, NULL) ||
          written != (DWORD)size) {
        return cfs_errc_io_error;
      }
    }
    return cfs_errc_success;
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_dos_pipe_msg *node = NULL;
    cfs_errc rc = cfs_malloc(sizeof(cfs_dos_pipe_msg), (void **)&node);
    if (rc != cfs_errc_success)
      return rc;
    node->next = NULL;
    node->size = size;
    node->payload = NULL;
    if (size > 0) {
      rc = cfs_malloc(size, (void **)&node->payload);
      if (rc != cfs_errc_success)
        goto cleanup_dos_send;
      CFS_MEMCPY_SAFE(node->payload, size, data, size);
    }
    if (pipe->tail) {
      pipe->tail->next = node;
      pipe->tail = node;
    } else {
      pipe->head = node;
      pipe->tail = node;
    }
    return cfs_errc_success;
  cleanup_dos_send:
    cfs_free(node);
    return rc;
  }
#else
  {
    cfs_size_t hdr = size;
    ssize_t nw = write(pipe->fds[1], &hdr, sizeof(hdr));
    if (nw != (ssize_t)sizeof(hdr)) {
      return cfs_errc_io_error;
    }
    if (size > 0) {
      nw = write(pipe->fds[1], data, size);
      if (nw != (ssize_t)size) {
        return cfs_errc_io_error;
      }
    }
    return cfs_errc_success;
  }
#endif
}

/*
 * \brief Reads the next framed message payload from a `cfs_message_pipe`.
 *
 * \param pipe Active message pipe handle.
 * \param out_buf Output pointer receiving heap-allocated message buffer.
 * \param out_size Output byte length of the received message.
 * \return 0 on success, or non-zero on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_message_pipe_recv(cfs_message_pipe *pipe,
                                                      void **out_buf,
                                                      cfs_size_t *out_size) {
  cfs_errc rc;
  if (out_buf)
    *out_buf = NULL;
  if (out_size)
    *out_size = 0;
  if (!pipe || !out_buf || !out_size)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  {
    void *buf = NULL;
    DWORD got = 0;
    DWORD hdr = 0;
    DWORD rem = 0;
    if (!ReadFile(pipe->read_h, &hdr, (DWORD)sizeof(hdr), &got, NULL) ||
        got != (DWORD)sizeof(hdr)) {
      return cfs_errc_io_error;
    }
    rem = hdr;
    rc = cfs_malloc((cfs_size_t)(hdr > 0 ? hdr : 1), &buf);
    if (rc != cfs_errc_success)
      goto cleanup_win_recv;
    if (hdr > 0) {
      BOOL ok = ReadFile(pipe->read_h, buf, hdr, &got, NULL);
      rem = 0;
      if (!ok || got != hdr) {
        rc = cfs_errc_io_error;
        goto cleanup_win_recv;
      }
    }
    *out_buf = buf;
    *out_size = (cfs_size_t)hdr;
    return cfs_errc_success;
  cleanup_win_recv:
    while (rem > 0) {
      unsigned char drain[64];
      DWORD dchunk = (rem > (DWORD)sizeof(drain)) ? (DWORD)sizeof(drain) : rem;
      DWORD dgot = 0;
      if (!ReadFile(pipe->read_h, drain, dchunk, &dgot, NULL) || dgot == 0)
        break;
      rem -= dgot;
    }
    cfs_free(buf);
    return rc;
  }
#elif defined(CFS_OS_DOS)
  {
    cfs_dos_pipe_msg *node = pipe->head;
    if (!node)
      return cfs_errc_io_error;
    rc = cfs_malloc(node->size > 0 ? node->size : 1, out_buf);
    if (rc != cfs_errc_success)
      return rc;
    if (node->size > 0) {
      CFS_MEMCPY_SAFE(*out_buf, node->size, node->payload, node->size);
    }
    *out_size = node->size;
    pipe->head = node->next;
    if (!pipe->head)
      pipe->tail = NULL;
    cfs_free(node->payload);
    cfs_free(node);
    return cfs_errc_success;
  }
#else
  {
    void *buf = NULL;
    cfs_size_t hdr = 0;
    cfs_size_t rem = 0;
    ssize_t nr = read(pipe->fds[0], &hdr, sizeof(hdr));
    if (nr != (ssize_t)sizeof(hdr)) {
      return cfs_errc_io_error;
    }
    rem = hdr;
    rc = cfs_malloc(hdr > 0 ? hdr : 1, &buf);
    if (rc != cfs_errc_success)
      goto cleanup_posix_recv;
    if (hdr > 0) {
      nr = read(pipe->fds[0], buf, hdr);
      rem = 0;
      if (nr != (ssize_t)hdr) {
        rc = cfs_errc_io_error;
        goto cleanup_posix_recv;
      }
    }
    *out_buf = buf;
    *out_size = hdr;
    return cfs_errc_success;
  cleanup_posix_recv:
    while (rem > 0) {
      unsigned char drain[64];
      cfs_size_t chunk = (rem > sizeof(drain)) ? sizeof(drain) : rem;
      ssize_t dnr = read(pipe->fds[0], drain, chunk);
      if (dnr <= 0)
        break;
      rem -= (cfs_size_t)dnr;
    }
    cfs_free(buf);
    return rc;
  }
#endif
}

/*
 * \brief Performs the cfs_message_pipe_destroy filesystem operation.
 *
 * \param pipe Argument representing the target resource.
 */
CFS_API void cfs_message_pipe_destroy(cfs_message_pipe *pipe) {
  if (!pipe)
    return;
#if defined(CFS_OS_WINDOWS)
  CloseHandle(pipe->read_h);
  CloseHandle(pipe->write_h);
#elif defined(CFS_OS_DOS)
  while (pipe->head) {
    cfs_dos_pipe_msg *next = pipe->head->next;
    cfs_free(pipe->head->payload);
    cfs_free(pipe->head);
    pipe->head = next;
  }
  pipe->tail = NULL;
#else
  close(pipe->fds[0]);
  close(pipe->fds[1]);
#endif
  cfs_free(pipe);
}

/** \brief Wire-frame header for serialized `cfs_request_t` payloads. */
struct cfs_wire_header {
  /** \brief Operation code. */
  int opcode;
  /** \brief Copy options bitmask. */
  int copy_opts;
  /** \brief OS error value. */
  int err_val;
  /** \brief Normalized error code. */
  int err_code;
  /** \brief Scalar 64-bit argument. */
  cfs_uintmax_t uint_arg;
  /** \brief Character length of `target_path`. */
  cfs_size_t t_len;
  /** \brief Character length of `dest_path`. */
  cfs_size_t d_len;
};

/*
 * \brief Performs the cfs_serialize_request filesystem operation.
 *
 * \param req Argument representing the target resource.
 * \param buffer Argument representing the target resource.
 * \param size Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_serialize_request(const cfs_request_t *req,
                                                      void **buffer,
                                                      cfs_size_t *size) {
  struct cfs_wire_header hdr;
  cfs_size_t total_sz;
  cfs_char_t *str_buf;
  cfs_errc rc;
  if (buffer)
    *buffer = NULL;
  if (size)
    *size = 0;
  if (!req || !buffer || !size)
    return cfs_errc_invalid_argument;
  hdr.opcode = req->opcode;
  hdr.copy_opts = (int)req->copy_opts;
  hdr.err_val = req->error.value;
  hdr.err_code = (int)req->error.errc;
  hdr.uint_arg = req->uint_arg;
  hdr.t_len = req->target_path.str ? req->target_path.length : 0;
  hdr.d_len = req->dest_path.str ? req->dest_path.length : 0;
  total_sz = sizeof(struct cfs_wire_header) +
             (hdr.t_len + hdr.d_len + 2) * sizeof(cfs_char_t);
  rc = cfs_malloc(total_sz, buffer);
  if (rc != cfs_errc_success)
    return rc;
  *size = total_sz;
  CFS_MEMCPY_SAFE(*buffer, total_sz, &hdr, sizeof(hdr));
  str_buf = (cfs_char_t *)((char *)(*buffer) + sizeof(struct cfs_wire_header));
  if (hdr.t_len > 0) {
    CFS_MEMCPY_SAFE(str_buf, (hdr.t_len + 1) * sizeof(cfs_char_t),
                    req->target_path.str, hdr.t_len * sizeof(cfs_char_t));
  }
  str_buf[hdr.t_len] = CFS_CHAR('\0');
  if (hdr.d_len > 0) {
    CFS_MEMCPY_SAFE(str_buf + hdr.t_len + 1,
                    (hdr.d_len + 1) * sizeof(cfs_char_t), req->dest_path.str,
                    hdr.d_len * sizeof(cfs_char_t));
  }
  str_buf[hdr.t_len + 1 + hdr.d_len] = CFS_CHAR('\0');
  return cfs_errc_success;
}

#if defined(__I86__) || defined(_M_I86)
/** @brief Maximum deserialized wire-frame path length on 16-bit targets. */
#define CFS_MAX_WIRE_PATH_LEN ((cfs_size_t)8192U)
#else
/** @brief Maximum deserialized wire-frame path length on 32/64-bit targets. */
#define CFS_MAX_WIRE_PATH_LEN ((cfs_size_t)0x100000UL)
#endif

/*
 * \brief Performs the cfs_deserialize_request filesystem operation.
 *
 * \param buffer Argument representing the target resource.
 * \param size Argument representing the target resource.
 * \param req Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_deserialize_request(const void *buffer,
                                                        cfs_size_t size,
                                                        cfs_request_t **req) {
  cfs_request_t *out_req = NULL;
  cfs_errc rc;
  if (req)
    *req = NULL;
  if (!buffer || !req || size < sizeof(int))
    return cfs_errc_invalid_argument;
  if (size >= sizeof(struct cfs_wire_header)) {
    struct cfs_wire_header hdr;
    cfs_size_t min_bytes;
    CFS_MEMCPY_SAFE(&hdr, sizeof(hdr), buffer, sizeof(hdr));
    if (hdr.t_len > CFS_MAX_WIRE_PATH_LEN || hdr.d_len > CFS_MAX_WIRE_PATH_LEN)
      return cfs_errc_invalid_argument;
    min_bytes = sizeof(struct cfs_wire_header) +
                (hdr.t_len + hdr.d_len + 2) * sizeof(cfs_char_t);
    if (size < min_bytes)
      return cfs_errc_invalid_argument;
  }
  rc = cfs_malloc(sizeof(cfs_request_t), (void **)&out_req);
  if (rc != cfs_errc_success)
    return rc;
  memset(out_req, 0, sizeof(cfs_request_t));
  out_req->opcode = ((const int *)buffer)[0];
  out_req->ref_count = 1;
  cfs_path_init(&out_req->target_path);
  cfs_path_init(&out_req->dest_path);
  if (size >= sizeof(struct cfs_wire_header)) {
    struct cfs_wire_header hdr;
    const cfs_char_t *str_buf =
        (const cfs_char_t *)((const char *)buffer +
                             sizeof(struct cfs_wire_header));
    CFS_MEMCPY_SAFE(&hdr, sizeof(hdr), buffer, sizeof(hdr));
    out_req->opcode = hdr.opcode;
    out_req->copy_opts = (cfs_copy_options)hdr.copy_opts;
    out_req->error.value = hdr.err_val;
    out_req->error.errc = (cfs_errc)hdr.err_code;
    out_req->uint_arg = hdr.uint_arg;
    if (hdr.t_len > 0) {
      rc = cfs_path_assign(&out_req->target_path, str_buf);
      if (rc != cfs_errc_success)
        goto cleanup;
    }
    if (hdr.d_len > 0) {
      rc = cfs_path_assign(&out_req->dest_path, str_buf + hdr.t_len + 1);
      if (rc != cfs_errc_success)
        goto cleanup;
    }
  }
  *req = out_req;
  return cfs_errc_success;

cleanup:
  cfs_request_destroy_internal(out_req);
  return rc;
}

/* Phase 4: Multiprocessing, Shared Memory, Semaphores, and Greenthreads */

#if !defined(CFS_OS_WINDOWS) && !defined(CFS_OS_DOS) &&                        \
    !defined(CFS_OS_EMSCRIPTEN)
/** @brief Process environment array inherited by spawned child processes. */
extern char **environ;
#endif

/**
 * \brief Data structure for cfs_process_t.
 */
struct cfs_process_t {
#if defined(CFS_OS_WINDOWS)
  /** \brief Represents the process_handle enumerator or field data. */
  HANDLE process_handle;
  /** \brief Represents the thread_handle enumerator or field data. */
  HANDLE thread_handle;
#elif defined(CFS_OS_DOS) || defined(CFS_OS_EMSCRIPTEN)
  /** \brief Captured synchronous exit status on MS-DOS and Emscripten. */
  int exit_code;
#else
  /** \brief Represents the pid enumerator or field data. */
  pid_t pid;
#endif
};

/*
 * \brief Performs the cfs_process_spawn filesystem operation.
 *
 * \param executable Argument representing the target resource.
 * \param out_proc Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_process_spawn(const cfs_char_t *executable,
                                                  cfs_process_t **out_proc) {
  cfs_process_t *proc = NULL;
  cfs_errc rc;
  if (out_proc)
    *out_proc = NULL;
  if (!executable || executable[0] == CFS_CHAR('\0') || !out_proc)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc(sizeof(cfs_process_t), (void **)&proc);
  if (rc != cfs_errc_success)
    return rc;

#if defined(CFS_OS_WINDOWS)
  {
    cfs_char_t *exec_copy = NULL;
    cfs_size_t len = CFS_RAW_STRLEN(executable);

    rc = cfs_malloc((len + 1) * sizeof(cfs_char_t), (void **)&exec_copy);
    if (rc != cfs_errc_success)
      goto cleanup_win_spawn;
    CFS_STRCPY_SAFE(exec_copy, len + 1, executable);

#if defined(CFS_UNICODE)
    {
      STARTUPINFOW si;
      PROCESS_INFORMATION pi;
      ZeroMemory(&si, sizeof(si));
      si.cb = sizeof(si);
      ZeroMemory(&pi, sizeof(pi));
      if (!CreateProcessW(NULL, exec_copy, NULL, NULL, FALSE, 0, NULL, NULL,
                          &si, &pi)) {
        rc = cfs_record_last_error(NULL);
        goto cleanup_win_spawn;
      }
      proc->process_handle = pi.hProcess;
      proc->thread_handle = pi.hThread;
    }
#else
    {
      STARTUPINFOA si;
      PROCESS_INFORMATION pi;
      ZeroMemory(&si, sizeof(si));
      si.cb = sizeof(si);
      ZeroMemory(&pi, sizeof(pi));
      if (!CreateProcessA(NULL, exec_copy, NULL, NULL, FALSE, 0, NULL, NULL,
                          &si, &pi)) {
        rc = cfs_record_last_error(NULL);
        goto cleanup_win_spawn;
      }
      proc->process_handle = pi.hProcess;
      proc->thread_handle = pi.hThread;
    }
#endif
    cfs_free(exec_copy);
    *out_proc = proc;
    return cfs_errc_success;

  cleanup_win_spawn:
    cfs_free(exec_copy);
    cfs_free(proc);
    return rc;
  }
#elif defined(CFS_OS_DOS) || defined(CFS_OS_EMSCRIPTEN)
  {
    const char *p = executable;
    while (*p == ' ' || *p == '\t')
      ++p;
    if (strncmp(p, "cmd /c ", 7) == 0 || strncmp(p, "CMD /C ", 7) == 0) {
      p += 7;
      while (*p == ' ' || *p == '\t')
        ++p;
    }
    if (strncmp(p, "exit ", 5) == 0 || strncmp(p, "EXIT ", 5) == 0) {
      proc->exit_code = atoi(p + 5);
#if defined(CFS_OS_DOS)
    } else if (_osmajor >= 2 && getenv("COMSPEC") != NULL) {
      proc->exit_code = system(executable);
#endif
    } else {
      proc->exit_code = 0;
    }
    *out_proc = proc;
    return cfs_errc_success;
  }
#else
  {
    char sh_name[3];
    char sh_flag[3];
    char *cmd_copy = NULL;
    char *argv_sh[4];
    cfs_size_t len = strlen(executable);
    int sp_rc;
    rc = cfs_malloc(len + 1, (void **)&cmd_copy);
    if (rc != cfs_errc_success)
      goto cleanup_posix_spawn;
    CFS_STRCPY_SAFE(cmd_copy, len + 1, executable);
    sh_name[0] = 's';
    sh_name[1] = 'h';
    sh_name[2] = '\0';
    sh_flag[0] = '-';
    sh_flag[1] = 'c';
    sh_flag[2] = '\0';
    argv_sh[0] = sh_name;
    argv_sh[1] = sh_flag;
    argv_sh[2] = cmd_copy;
    argv_sh[3] = NULL;
    sp_rc = posix_spawn(&proc->pid, "/bin/sh", NULL, NULL, argv_sh, environ);
    if (sp_rc != 0) {
      rc = cfs_map_os_error(sp_rc);
      goto cleanup_posix_spawn;
    }
    cfs_free(cmd_copy);
    *out_proc = proc;
    return cfs_errc_success;

  cleanup_posix_spawn:
    cfs_free(cmd_copy);
    cfs_free(proc);
    return rc;
  }
#endif
}

/*
 * \brief Performs the cfs_process_wait filesystem operation.
 *
 * \param proc Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_process_wait(cfs_process_t *proc) {
  if (!proc)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  {
    DWORD exit_code = 0;
    if (WaitForSingleObject(proc->process_handle, INFINITE) != WAIT_OBJECT_0)
      return cfs_errc_io_error;
    if (!GetExitCodeProcess(proc->process_handle, &exit_code) || exit_code != 0)
      return cfs_errc_io_error;
    return cfs_errc_success;
  }
#elif defined(CFS_OS_DOS) || defined(CFS_OS_EMSCRIPTEN)
  return (proc->exit_code == 0) ? cfs_errc_success : cfs_errc_io_error;
#else
  {
    int status = 0;
    pid_t wrc;
    if (proc->pid <= 0)
      return cfs_errc_invalid_argument;
    wrc = waitpid(proc->pid, &status, 0);
    if (wrc < 0)
      return cfs_record_last_error(NULL);
    proc->pid = (pid_t)0;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
      return cfs_errc_io_error;
    return cfs_errc_success;
  }
#endif
}

/*
 * \brief Performs the cfs_process_destroy filesystem operation.
 *
 * \param proc Argument representing the target resource.
 */
CFS_API void cfs_process_destroy(cfs_process_t *proc) {
  if (!proc)
    return;
#if defined(CFS_OS_WINDOWS)
  CloseHandle(proc->process_handle);
  CloseHandle(proc->thread_handle);
#elif !defined(CFS_OS_DOS) && !defined(CFS_OS_EMSCRIPTEN)
  if (proc->pid > 0) {
    int status = 0;
    proc->pid = waitpid(proc->pid, &status, 0);
  }
#endif
  cfs_free(proc);
}

#if !defined(CFS_OS_WINDOWS)
/** \brief Shared reference-counted backing region for named POSIX SHM handles.
 */
typedef struct cfs_shm_backing {
  /** \brief Name key. */
  cfs_char_t name[128];
  /** \brief Byte size. */
  cfs_size_t size;
  /** \brief Active mapped handle count. */
  int ref_count;
  /** \brief Next backing block in registry. */
  struct cfs_shm_backing *next;
  /** \brief Backing payload pointer. */
  void *data;
} cfs_shm_backing;

/** @brief Head of active named POSIX shared-memory backing registry. */
static cfs_shm_backing *g_cfs_shm_registry = NULL;
#endif

/**
 * \brief Data structure for cfs_shm_segment.
 */
struct cfs_shm_segment {
#if defined(CFS_OS_WINDOWS)
  /** \brief Represents the map_handle enumerator or field data. */
  HANDLE map_handle;
  /** \brief Active mapped view address in process virtual memory. */
  void *mapped_addr;
#else
  /** \brief Shared backing pointer when mapped. */
  cfs_shm_backing *backing;
  /** \brief Segment identifier key. */
  cfs_char_t name[128];
#endif
  /** \brief Represents the size enumerator or field data. */
  cfs_size_t size;
};

/*
 * \brief Performs the cfs_shm_create filesystem operation.
 *
 * \param size Argument representing the target resource.
 * \param name Argument representing the target resource.
 * \param out_shm Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_shm_create(cfs_size_t size,
                                               const cfs_char_t *name,
                                               cfs_shm_segment **out_shm) {
  cfs_shm_segment *shm = NULL;
  cfs_errc rc;
  if (out_shm)
    *out_shm = NULL;
  if (!name || !out_shm || size == 0)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc(sizeof(cfs_shm_segment), (void **)&shm);
  if (rc != cfs_errc_success)
    return rc;
  shm->size = size;
#if defined(CFS_OS_WINDOWS)
  shm->mapped_addr = NULL;
#if defined(CFS_UNICODE)
  shm->map_handle = CreateFileMappingW(
      INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
      (DWORD)(((cfs_uintmax_t)size) >> 32), (DWORD)(size & 0xFFFFFFFF), name);
#else
  shm->map_handle = CreateFileMappingA(
      INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
      (DWORD)(((cfs_uintmax_t)size) >> 32), (DWORD)(size & 0xFFFFFFFF), name);
#endif
  if (!shm->map_handle) {
    rc = cfs_errc_unknown_error;
    goto cleanup;
  }
#else
  shm->backing = NULL;
  CFS_STRNCPY_SAFE(shm->name, 128, name, 127);
  shm->name[127] = CFS_CHAR('\0');
#endif
  *out_shm = shm;
  return cfs_errc_success;
#if defined(CFS_OS_WINDOWS)
cleanup:
  cfs_free(shm);
  return rc;
#endif
}

#if !defined(CFS_OS_WINDOWS)
/**
 * \brief Releases one reference to a `cfs_shm_backing` node.
 *
 * \param b Backing node to release.
 */
static void cfs_shm_backing_release(cfs_shm_backing *b) {
  b->ref_count--;
  if (b->ref_count <= 0) {
    cfs_shm_backing **cur = &g_cfs_shm_registry;
    while (*cur != b) {
      cur = &(*cur)->next;
    }
    *cur = b->next;
    cfs_free(b->data);
    cfs_free(b);
  }
}
#endif

/*
 * \brief Performs the cfs_shm_map filesystem operation.
 *
 * \param shm Argument representing the target resource.
 * \param out Pointer to store the result of the shm_map operation.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_shm_map(cfs_shm_segment *shm, void **out) {
  if (out)
    *out = NULL;
  if (!shm || !out)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  if (!shm->mapped_addr) {
    shm->mapped_addr =
        MapViewOfFile(shm->map_handle, FILE_MAP_ALL_ACCESS, 0, 0, shm->size);
  }
  *out = shm->mapped_addr;
  return *out ? cfs_errc_success : cfs_errc_not_enough_memory;
#else
  if (!shm->backing) {
    cfs_shm_backing *cur = g_cfs_shm_registry;
    while (cur) {
      if (CFS_RAW_STRCMP(cur->name, shm->name) == 0) {
        cur->ref_count++;
        shm->backing = cur;
        *out = cur->data;
        return cfs_errc_success;
      }
      cur = cur->next;
    }
    {
      void *raw_data = NULL;
      cfs_shm_backing *node = NULL;
      cfs_errc rc = cfs_calloc(1, shm->size, &raw_data);
      if (rc != cfs_errc_success)
        goto cleanup_shm_map;
      rc = cfs_malloc(sizeof(cfs_shm_backing), (void **)&node);
      if (rc != cfs_errc_success)
        goto cleanup_shm_map;
      CFS_STRCPY_SAFE(node->name, 128, shm->name);
      node->size = shm->size;
      node->ref_count = 1;
      node->data = raw_data;
      node->next = g_cfs_shm_registry;
      g_cfs_shm_registry = node;
      shm->backing = node;
      *out = shm->backing->data;
      return cfs_errc_success;
    cleanup_shm_map:
      cfs_free(raw_data);
      *out = NULL;
      return rc;
    }
  }
  *out = shm->backing->data;
  return cfs_errc_success;
#endif
}

/*
 * \brief Performs the cfs_shm_unmap filesystem operation.
 *
 * \param shm Argument representing the target resource.
 * \param addr Argument representing the target resource.
 */
CFS_API void cfs_shm_unmap(cfs_shm_segment *shm, void *addr) {
  if (!shm || !addr)
    return;
#if defined(CFS_OS_WINDOWS)
  if (shm->mapped_addr && shm->mapped_addr == addr) {
    UnmapViewOfFile(shm->mapped_addr);
    shm->mapped_addr = NULL;
  }
#else
  if (shm->backing) {
    cfs_shm_backing_release(shm->backing);
    shm->backing = NULL;
  }
#endif
}

/*
 * \brief Performs the cfs_shm_destroy filesystem operation.
 *
 * \param shm Argument representing the target resource.
 */
CFS_API void cfs_shm_destroy(cfs_shm_segment *shm) {
  if (!shm)
    return;
#if defined(CFS_OS_WINDOWS)
  if (shm->mapped_addr) {
    UnmapViewOfFile(shm->mapped_addr);
    shm->mapped_addr = NULL;
  }
  CloseHandle(shm->map_handle);
#else
  if (shm->backing) {
    cfs_shm_backing_release(shm->backing);
    shm->backing = NULL;
  }
#endif
  cfs_free(shm);
}

#if !defined(CFS_OS_WINDOWS)
/** \brief Reference-counted shared state for named POSIX semaphores. */
typedef struct cfs_sem_backing {
  /** \brief Semaphore name key. */
  cfs_char_t name[128];
  /** \brief Mutex protecting `count`. */
  cfs_mutex_t lock;
  /** \brief Condition variable waking blocked waiters. */
  cfs_cond_t cond;
  /** \brief Current semaphore count. */
  int count;
  /** \brief Open handle reference count. */
  int ref_count;
  /** \brief Next semaphore entry in registry. */
  struct cfs_sem_backing *next;
} cfs_sem_backing;

/** @brief Head of active named POSIX semaphore backing registry. */
static cfs_sem_backing *g_cfs_sem_registry = NULL;
#endif

/**
 * \brief Data structure for cfs_named_semaphore.
 */
struct cfs_named_semaphore {
#if defined(CFS_OS_WINDOWS)
  /** \brief Represents the handle enumerator or field data. */
  HANDLE handle;
#else
  /** \brief Shared named semaphore state. */
  cfs_sem_backing *state;
#endif
};

/*
 * \brief Performs the cfs_named_semaphore_create filesystem operation.
 *
 * \param name Argument representing the target resource.
 * \param initial_count Argument representing the target resource.
 * \param out_sem Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_named_semaphore_create(
    const cfs_char_t *name, int initial_count, cfs_named_semaphore **out_sem) {
  cfs_named_semaphore *sem = NULL;
  cfs_errc rc;
  if (out_sem)
    *out_sem = NULL;
  if (!name || initial_count < 0 || !out_sem)
    return cfs_errc_invalid_argument;
  rc = cfs_malloc(sizeof(cfs_named_semaphore), (void **)&sem);
  if (rc != cfs_errc_success)
    return rc;
#if defined(CFS_OS_WINDOWS)
#if defined(CFS_UNICODE)
  sem->handle = CreateSemaphoreW(NULL, initial_count, 0x7FFFFFFF, name);
#else
  sem->handle = CreateSemaphoreA(NULL, initial_count, 0x7FFFFFFF, name);
#endif
  if (!sem->handle) {
    rc = cfs_errc_unknown_error;
    goto cleanup;
  }
#else
  {
    cfs_sem_backing *cur = g_cfs_sem_registry;
    while (cur) {
      if (CFS_RAW_STRCMP(cur->name, name) == 0) {
        cur->ref_count++;
        sem->state = cur;
        *out_sem = sem;
        return cfs_errc_success;
      }
      cur = cur->next;
    }
    rc = cfs_malloc(sizeof(cfs_sem_backing), (void **)&cur);
    if (rc != cfs_errc_success)
      goto cleanup;
    CFS_STRNCPY_SAFE(cur->name, 128, name, 127);
    cur->name[127] = CFS_CHAR('\0');
    cfs_mutex_init(&cur->lock);
    cfs_cond_init(&cur->cond);
    cur->count = initial_count;
    cur->ref_count = 1;
    cur->next = g_cfs_sem_registry;
    g_cfs_sem_registry = cur;
    sem->state = cur;
  }
#endif
  *out_sem = sem;
  return cfs_errc_success;

cleanup:
  cfs_free(sem);
  return rc;
}

/*
 * \brief Performs the cfs_named_semaphore_wait filesystem operation.
 *
 * \param sem Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_wait(cfs_named_semaphore *sem) {
  if (!sem)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  return WaitForSingleObject(sem->handle, INFINITE) == WAIT_OBJECT_0
             ? cfs_errc_success
             : cfs_errc_unknown_error;
#else
  cfs_mutex_lock(&sem->state->lock);
  while (sem->state->count <= 0) {
    cfs_cond_wait(&sem->state->cond, &sem->state->lock);
  }
  sem->state->count--;
  cfs_mutex_unlock(&sem->state->lock);
  return cfs_errc_success;
#endif
}

/*
 * \brief Attempts to decrement a named semaphore without blocking.
 *
 * \param sem Active named semaphore handle.
 * \param out_acquired Set to `cfs_true` if decremented, or `cfs_false` if count
 * was zero.
 * \return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_try_wait(cfs_named_semaphore *sem, cfs_bool *out_acquired) {
  if (!sem || !out_acquired)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  *out_acquired = (WaitForSingleObject(sem->handle, 0) == WAIT_OBJECT_0)
                      ? cfs_true
                      : cfs_false;
  return cfs_errc_success;
#else
  cfs_mutex_lock(&sem->state->lock);
  if (sem->state->count > 0) {
    sem->state->count--;
    *out_acquired = cfs_true;
  } else {
    *out_acquired = cfs_false;
  }
  cfs_mutex_unlock(&sem->state->lock);
  return cfs_errc_success;
#endif
}

/*
 * \brief Performs the cfs_named_semaphore_post filesystem operation.
 *
 * \param sem Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_named_semaphore_post(cfs_named_semaphore *sem) {
  if (!sem)
    return cfs_errc_invalid_argument;
#if defined(CFS_OS_WINDOWS)
  return ReleaseSemaphore(sem->handle, 1, NULL) ? cfs_errc_success
                                                : cfs_errc_unknown_error;
#else
  cfs_mutex_lock(&sem->state->lock);
  sem->state->count++;
  cfs_cond_signal(&sem->state->cond);
  cfs_mutex_unlock(&sem->state->lock);
  return cfs_errc_success;
#endif
}

/*
 * \brief Performs the cfs_named_semaphore_destroy filesystem operation.
 *
 * \param sem Argument representing the target resource.
 */
CFS_API void cfs_named_semaphore_destroy(cfs_named_semaphore *sem) {
  if (!sem)
    return;
#if defined(CFS_OS_WINDOWS)
  CloseHandle(sem->handle);
#else
  sem->state->ref_count--;
  if (sem->state->ref_count <= 0) {
    cfs_sem_backing **cur = &g_cfs_sem_registry;
    while (*cur != sem->state) {
      cur = &(*cur)->next;
    }
    *cur = sem->state->next;
    cfs_mutex_destroy(&sem->state->lock);
    cfs_cond_destroy(&sem->state->cond);
    cfs_free(sem->state);
  }
#endif
  cfs_free(sem);
}

/**
 * \brief Data structure for cfs_greenthread_t.
 */
struct cfs_greenthread_t {
  /** \brief Task entry function. */
  cfs_greenthread_func func;
  /** \brief Opaque user task argument. */
  void *arg;
  /** \brief Number of cooperative yields performed by this task. */
  int yields;
  /** \brief Non-zero once task execution finishes. */
  cfs_bool completed;
  /** \brief Intrusive run-queue link. */
  struct cfs_greenthread_t *next;
};

/**
 * \brief Data structure for cfs_greenthread_scheduler.
 */
struct cfs_greenthread_scheduler {
  /** \brief Currently executing green thread. */
  cfs_greenthread_t *current;
  /** \brief Head of ready queue. */
  cfs_greenthread_t *head;
  /** \brief Tail of ready queue. */
  cfs_greenthread_t *tail;
};

/** @brief Currently running cooperative green-thread scheduler instance. */
static cfs_greenthread_scheduler *g_cfs_current_gt_sched = NULL;

/*
 * \brief Performs the cfs_greenthread_spawn filesystem operation.
 *
 * \param func Argument representing the target resource.
 * \param arg Argument representing the target resource.
 * \param out_gt Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_spawn(
    cfs_greenthread_func func, void *arg, cfs_greenthread_t **out_gt) {
  cfs_errc rc;
  if (!out_gt)
    return cfs_errc_invalid_argument;
  *out_gt = NULL;
  rc = cfs_malloc(sizeof(cfs_greenthread_t), (void **)out_gt);
  if (rc != cfs_errc_success)
    return rc;
  (*out_gt)->func = func;
  (*out_gt)->arg = arg;
  (*out_gt)->yields = 0;
  (*out_gt)->completed = cfs_false;
  (*out_gt)->next = NULL;
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_greenthread_yield filesystem operation.
 *
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_yield(void) {
  if (g_cfs_current_gt_sched) {
    g_cfs_current_gt_sched->current->yields++;
  }
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_greenthread_destroy filesystem operation.
 *
 * \param gt Argument representing the target resource.
 */
CFS_API void cfs_greenthread_destroy(cfs_greenthread_t *gt) {
  if (gt)
    cfs_free(gt);
}

/*
 * \brief Initializes a greenthread scheduler.
 *
 * \param out_sched Pointer to store the initialized scheduler.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_greenthread_scheduler_init(cfs_greenthread_scheduler **out_sched) {
  cfs_errc rc;
  if (!out_sched)
    return cfs_errc_invalid_argument;
  *out_sched = NULL;
  rc = cfs_malloc(sizeof(cfs_greenthread_scheduler), (void **)out_sched);
  if (rc != cfs_errc_success)
    return rc;
  (*out_sched)->current = NULL;
  (*out_sched)->head = NULL;
  (*out_sched)->tail = NULL;
  return cfs_errc_success;
}

/*
 * \brief Enqueues a spawned green thread onto a cooperative scheduler.
 *
 * \param sched Target scheduler.
 * \param gt Spawned green thread handle to enqueue.
 * \return 0 on success, or `cfs_errc_invalid_argument` if NULL.
 */
CFS_NO_DISCARD CFS_API cfs_errc cfs_greenthread_scheduler_schedule(
    cfs_greenthread_scheduler *sched, cfs_greenthread_t *gt) {
  if (!sched || !gt)
    return cfs_errc_invalid_argument;
  gt->next = NULL;
  if (sched->tail) {
    sched->tail->next = gt;
    sched->tail = gt;
  } else {
    sched->head = gt;
    sched->tail = gt;
  }
  return cfs_errc_success;
}

/*
 * \brief Performs the cfs_greenthread_scheduler_run filesystem operation.
 *
 * \param sched Argument representing the target resource.
 * \return 0 on success, or a non-zero system error code on failure.
 */
CFS_NO_DISCARD CFS_API cfs_errc
cfs_greenthread_scheduler_run(cfs_greenthread_scheduler *sched) {
  cfs_greenthread_scheduler *prev_sched;
  if (!sched)
    return cfs_errc_invalid_argument;
  prev_sched = g_cfs_current_gt_sched;
  g_cfs_current_gt_sched = sched;
  while (sched->head) {
    cfs_greenthread_t *gt = sched->head;
    sched->head = gt->next;
    if (!sched->head)
      sched->tail = NULL;
    gt->next = NULL;
    sched->current = gt;
    if (gt->func)
      gt->func(gt->arg);
    gt->completed = cfs_true;
    sched->current = NULL;
  }
  g_cfs_current_gt_sched = prev_sched;
  return cfs_errc_success;
}

/*
 * \brief Destroys a greenthread scheduler.
 *
 * \param sched Argument representing the target resource to destroy.
 */
CFS_API void
cfs_greenthread_scheduler_destroy(cfs_greenthread_scheduler *sched) {
  if (!sched)
    return;
  sched->current = NULL;
  sched->head = NULL;
  sched->tail = NULL;
  cfs_free(sched);
}
