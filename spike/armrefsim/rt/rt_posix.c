/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: the POSIX calls the pinned sources and Tcl
 * name.
 *
 * Implemented: file descriptors over the semihosting SWIs (Tcl's
 * `source` uses open/fstat/read/close), stat and access. Everything
 * else (processes, pipes, directories, users, shared memory) stops the
 * run through rt_unsupported().
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <pwd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/shm.h>
#include "rt.h"

#define RT_MAX_FDS 16

typedef struct Fd {
  int open;
  int handle;
  long pos;
} Fd;

/* 0-2 are the standard streams and aren't backed by this table. */
static Fd fds[RT_MAX_FDS];

static Fd *get_fd(int fd)
{
  if (fd < 3 || fd >= RT_MAX_FDS || !fds[fd].open) {
    rt_set_errno(EBADF);
    return NULL;
  }
  return &fds[fd];
}

int open(const char *path, int flags, ...)
{
  int fd, h;
  if ((flags & O_ACCMODE) != O_RDONLY) rt_unsupported("open for writing");
  for (fd = 3; fd < RT_MAX_FDS; fd++) {
    if (!fds[fd].open) break;
  }
  if (fd >= RT_MAX_FDS) rt_unsupported("open (too many files)");
  h = rt_swi_open(path, RT_OPEN_RB);
  if (h == -1) {
    rt_set_errno(ENOENT);
    return -1;
  }
  fds[fd].open = 1;
  fds[fd].handle = h;
  fds[fd].pos = 0;
  return fd;
}

int read(int fd, void *buf, unsigned int n)
{
  Fd *f = get_fd(fd);
  int got;
  if (f == NULL) {
    if (fd == 0) rt_unsupported("read from stdin");
    return -1;
  }
  got = (int)n - rt_swi_read(f->handle, buf, n);
  f->pos += got;
  return got;
}

int write(int fd, const void *buf, unsigned int n)
{
  if (fd == 1 || fd == 2) {
    FILE *f = (fd == 1) ? stdout : stderr;
    fflush(f);
    return (int)fwrite(buf, 1, n, f);
  }
  rt_unsupported("write to a file descriptor");
  return -1;
}

int close(int fd)
{
  Fd *f = get_fd(fd);
  if (f == NULL) return -1;
  f->open = 0;
  return rt_swi_close(f->handle) == 0 ? 0 : -1;
}

off_t lseek(int fd, off_t off, int whence)
{
  Fd *f = get_fd(fd);
  long target;
  if (f == NULL) return -1;
  switch (whence) {
  case SEEK_SET: target = off; break;
  case SEEK_CUR: target = f->pos + off; break;
  case SEEK_END: target = rt_swi_flen(f->handle) + off; break;
  default:
    rt_set_errno(EINVAL);
    return -1;
  }
  if (target < 0 || rt_swi_seek(f->handle, target) != 0) {
    rt_set_errno(EINVAL);
    return -1;
  }
  f->pos = target;
  return target;
}

/* Semihosting has no stat. Size comes from SWI_Flen. A directory opens
   on a Linux host (armsd uses fopen), but can't be read: that tells the
   two apart. Times, owner and inode are zero. */
static int stat_handle(int h, struct stat *st)
{
  long len = rt_swi_flen(h);
  int is_dir;
  memset(st, 0, sizeof(*st));
  if (len < 0) {
    is_dir = 1;
  } else {
    unsigned char probe;
    is_dir = rt_swi_read(h, &probe, 1) != 0 && len != 0;
    (void)rt_swi_seek(h, 0L);
  }
  st->st_mode = is_dir ? (S_IFDIR | 0755) : (S_IFREG | 0644);
  st->st_size = is_dir ? 0 : len;
  st->st_nlink = 1;
  return 0;
}

int stat(const char *path, struct stat *st)
{
  int h = rt_swi_open(path, RT_OPEN_RB);
  if (h == -1) {
    rt_set_errno(ENOENT);
    return -1;
  }
  (void)stat_handle(h, st);
  (void)rt_swi_close(h);
  return 0;
}

int lstat(const char *path, struct stat *st)
{
  return stat(path, st);
}

int fstat(int fd, struct stat *st)
{
  Fd *f = get_fd(fd);
  long pos;
  if (f == NULL) return -1;
  pos = f->pos;
  (void)stat_handle(f->handle, st);
  (void)rt_swi_seek(f->handle, pos);
  return 0;
}

int access(const char *path, int mode)
{
  int h;
  if (mode & (W_OK | X_OK)) rt_unsupported("access for write or execute");
  h = rt_swi_open(path, RT_OPEN_RB);
  if (h == -1) {
    rt_set_errno(ENOENT);
    return -1;
  }
  (void)rt_swi_close(h);
  return 0;
}

/* ---- not reached by the headless runs --------------------------------- */

#define UNSUPPORTED(ret, name, args, val) \
  ret name args { rt_unsupported(#name); return val; }

UNSUPPORTED(char *, getcwd, (char *buf, size_t size), NULL)
UNSUPPORTED(char *, getwd, (char *buf), NULL)
UNSUPPORTED(int, chdir, (const char *path), -1)
UNSUPPORTED(int, unlink, (const char *path), -1)
UNSUPPORTED(int, rmdir, (const char *path), -1)
UNSUPPORTED(int, dup, (int fd), -1)
UNSUPPORTED(int, dup2, (int a, int b), -1)
UNSUPPORTED(int, pipe, (int fds_[2]), -1)
UNSUPPORTED(pid_t, fork, (void), -1)
UNSUPPORTED(pid_t, vfork, (void), -1)
UNSUPPORTED(int, execv, (const char *path, char *const argv[]), -1)
UNSUPPORTED(int, execvp, (const char *file, char *const argv[]), -1)
UNSUPPORTED(pid_t, wait, (int *status), -1)
UNSUPPORTED(pid_t, waitpid, (pid_t pid, int *status, int options), -1)
UNSUPPORTED(int, kill, (pid_t pid, int sig), -1)
UNSUPPORTED(int, isatty, (int fd), 0)
UNSUPPORTED(uid_t, getuid, (void), 0)
UNSUPPORTED(uid_t, geteuid, (void), 0)
UNSUPPORTED(pid_t, getpid, (void), 0)
UNSUPPORTED(int, readlink, (const char *path, char *buf, size_t n), -1)
UNSUPPORTED(int, mkstemp, (char *tmpl), -1)
UNSUPPORTED(int, getopt, (int argc, char *const argv[], const char *o), -1)
UNSUPPORTED(int, gethostname, (char *name, size_t len), -1)
UNSUPPORTED(struct passwd *, getpwnam, (const char *name), NULL)
UNSUPPORTED(struct passwd *, getpwuid, (uid_t uid), NULL)
UNSUPPORTED(DIR *, opendir, (const char *path), NULL)
UNSUPPORTED(struct dirent *, readdir, (DIR *d), NULL)
UNSUPPORTED(int, closedir, (DIR *d), -1)
UNSUPPORTED(int, shmget, (key_t key, size_t size, int flags), -1)
UNSUPPORTED(void *, shmat, (int id, const void *addr, int flags), NULL)
UNSUPPORTED(int, shmdt, (const void *addr), -1)
UNSUPPORTED(int, shmctl, (int id, int cmd, struct shmid_ds *buf), -1)

void endpwent(void)
{
  rt_unsupported("endpwent");
}

char *optarg;
int optind = 1, opterr = 1, optopt;
