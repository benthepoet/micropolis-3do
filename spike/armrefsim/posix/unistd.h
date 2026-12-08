/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_UNISTD_H
#define ARMREF_UNISTD_H
/* glibc's headers pull <string.h> in transitively, and the pinned
   sources rely on that (s_fileio.c calls strerror without it). */
#include <string.h>
#include <sys/types.h>
#include <stdio.h>
/* POSIX <stdio.h> additions, missing from Norcroft's built-in one. */
FILE *fdopen(int fd, const char *mode);
int fileno(FILE *f);
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
int read(int fd, void *buf, unsigned int n);
int write(int fd, const void *buf, unsigned int n);
int close(int fd);
off_t lseek(int fd, off_t off, int whence);
int access(const char *path, int mode);
char *getcwd(char *buf, size_t size);
char *getwd(char *buf);
int chdir(const char *path);
int unlink(const char *path);
int rmdir(const char *path);
int link(const char *a, const char *b);
int dup(int fd);
int dup2(int a, int b);
int pipe(int fds[2]);
pid_t fork(void);
pid_t vfork(void);
int execv(const char *path, char *const argv[]);
int execvp(const char *file, char *const argv[]);
void _exit(int status);
int isatty(int fd);
pid_t getpid(void);
pid_t getppid(void);
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
unsigned int sleep(unsigned int s);
unsigned int alarm(unsigned int s);
int readlink(const char *path, char *buf, size_t n);
int gethostname(char *name, size_t len);
int getopt(int argc, char *const argv[], const char *opts);
extern char *optarg;
extern int optind, opterr, optopt;
extern char **environ;
int setenv(const char *name, const char *value, int overwrite);
int putenv(char *s);
int nice(int inc);
int kill(pid_t pid, int sig);
#endif
