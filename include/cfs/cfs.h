/**
 * \file cfs.h
 * \brief Unified cross-platform filesystem API umbrella header.
 */
#ifndef CFS_H
#define CFS_H

#if defined(CFS_HEADER_ONLY_MODE) && !defined(CFS_IMPLEMENTATION)
/** @brief Enables single-translation-unit implementation mode. */
#define CFS_IMPLEMENTATION
#endif

/* clang-format off */
#include "cfs/log.h"
#include "cfs/no_discard.h"
#include "cfs/cfs_platform.h"
#include "cfs/cfs_string_error.h"
#include "cfs/cfs_path.h"
#include "cfs/cfs_fs.h"
#include "cfs/cfs_dir.h"
#include "cfs/cfs_runtime.h"

#if defined(CFS_IMPLEMENTATION) && !defined(CFS_BUILDING_LIBRARY)
#define CFS_AMALGAMATION_BUILD 1
#define CFS_BUILDING_LIBRARY 1
#include "../../src/cfs.c"
#include "../../src/cfs_path.c"
#include "../../src/cfs_path_lex.c"
#include "../../src/cfs_fs_status.c"
#include "../../src/cfs_fs_ops.c"
#include "../../src/cfs_dir.c"
#include "../../src/cfs_runtime.c"
#include "../../src/cfs_ipc.c"
#undef CFS_BUILDING_LIBRARY
#undef CFS_AMALGAMATION_BUILD
#endif /* CFS_IMPLEMENTATION && !CFS_BUILDING_LIBRARY */
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CFS_H */
