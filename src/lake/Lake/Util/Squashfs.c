/*
 * Squashfs mount management for Nix store Lean library archives.
 *
 * Nix store paths are immutable and content-addressed; squashfs images
 * shipped as store outputs are mounted on demand via squashfuse_ll.
 * Multiple processes share a mount via flock(LOCK_SH). squashfuse's
 * auto_unmount + idle_timeout handle lifecycle.
 */
#include <lean/lean.h>

#ifdef LEAN_USE_SQUASHFS
#include <sys/file.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int is_mountpoint(const char *path) {
    struct stat st_path, st_parent;
    char parent[4096];
    snprintf(parent, sizeof(parent), "%s/..", path);
    if (stat(path, &st_path) != 0) return 0;
    if (stat(parent, &st_parent) != 0) return 0;
    return st_path.st_dev != st_parent.st_dev;
}

static int ensure_mounted(const char *image_path, const char *mount_point, const char *lock_path) {
    int lockfd = open(lock_path, O_CREAT | O_RDWR, 0600);
    if (lockfd < 0) return -1;
    flock(lockfd, LOCK_SH);

    if (is_mountpoint(mount_point)) return lockfd;

    flock(lockfd, LOCK_EX);
    if (is_mountpoint(mount_point)) {
        flock(lockfd, LOCK_SH);
        return lockfd;
    }

    mkdir(mount_point, 0755);

    pid_t pid = fork();
    if (pid == 0) {
        execlp("squashfuse_ll", "squashfuse_ll",
               "-o", "auto_unmount,timeout=60",
               image_path, mount_point, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) {
        close(lockfd);
        return -1;
    }

    for (int i = 0; i < 50; i++) {
        usleep(100000);
        if (is_mountpoint(mount_point)) {
            flock(lockfd, LOCK_SH);
            return lockfd;
        }
    }

    close(lockfd);
    return -1;
}

LEAN_EXPORT lean_obj_res lean_lake_ensure_sqfs_mount(
    b_lean_obj_arg image_path_obj,
    b_lean_obj_arg mount_point_obj,
    b_lean_obj_arg lock_path_obj,
    lean_obj_arg /* w */
) {
    const char *image_path = lean_string_cstr(image_path_obj);
    const char *mount_point = lean_string_cstr(mount_point_obj);
    const char *lock_path = lean_string_cstr(lock_path_obj);

    int fd = ensure_mounted(image_path, mount_point, lock_path);
    /* fd intentionally leaked for process lifetime. */
    return lean_io_result_mk_ok(lean_box(fd >= 0 ? 1 : 0));
}

#else

LEAN_EXPORT lean_obj_res lean_lake_ensure_sqfs_mount(
    b_lean_obj_arg image_path_obj,
    b_lean_obj_arg mount_point_obj,
    b_lean_obj_arg lock_path_obj,
    lean_obj_arg /* w */
) {
    return lean_io_result_mk_ok(lean_box(0));
}

#endif
