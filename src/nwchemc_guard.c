/* Runtime around one NWChem calculation.
 *
 * setjmp records the frame that is still on the stack. errquit longjmps
 * back to that frame when a calculation is active, and calls ga_error when
 * none is. The replacement is an ordinary definition. The engine archive is
 * linked before the NWChem archives, and the link keeps the first definition.
 * A wrap flag is not used: one of the two linkers this build supports has none.
 */
#ifdef __APPLE__
#define FILE_MTIME(st) (st).st_mtimespec
#else
#define _POSIX_C_SOURCE 200809L
#define FILE_MTIME(st) (st).st_mtim
#endif

#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

enum { NWCHEMC_GUARD_MAX = 8 };

jmp_buf nwchemc_guard_env[NWCHEMC_GUARD_MAX];
static int g_depth;
static int g_kind[NWCHEMC_GUARD_MAX];
static int g_dead;
static int g_in_errquit;
static int g_cleaning;
static int g_cleanup_hit;
static char g_text[512];
static void forget_nothing(void) {}
static void (*g_forget)(void) = forget_nothing;

void nwchemc_set_forget_hook(void (*fn)(void)) {
  g_forget = fn ? fn : forget_nothing;
}

void nwchemc_forget_applied_config_(void) { g_forget(); }

extern int omp_in_parallel(void) __attribute__((weak));

int nwchemc_guard_depth(void) { return g_depth; }

void nwchemc_guard_set_depth(int depth) { g_depth = depth; }

int nwchemc_guard_limit(void) { return NWCHEMC_GUARD_MAX; }

void *nwchemc_jmp_slot(int slot) {
  if (slot < 0 || slot >= NWCHEMC_GUARD_MAX)
    return NULL;
  return (void *)nwchemc_guard_env[slot];
}

void nwchemc_guard_set_kind_(int *kind) {
  if (!kind || g_depth <= 0 || g_depth > NWCHEMC_GUARD_MAX)
    return;
  g_kind[g_depth - 1] = *kind;
}

int nwchemc_guard_active_kind_(void) {
  if (g_depth <= 0 || g_depth > NWCHEMC_GUARD_MAX)
    return 0;
  return g_kind[g_depth - 1];
}

int nwchemc_runtime_dead(void) { return g_dead; }

int nwchemc_runtime_dead_(void) { return g_dead; }

static void append_refusal(void) {
  const char *extra =
      " Further evaluations are refused because the runtime cannot be restored.";
  if (strstr(g_text, "cannot be restored"))
    return;
  size_t n = strlen(g_text);
  size_t e = strlen(extra);
  if (n + e >= sizeof(g_text))
    e = sizeof(g_text) - 1 - n;
  if ((int)e > 0)
    memcpy(g_text + n, extra, e);
  g_text[n + e] = '\0';
}

void nwchemc_runtime_mark_dead_(void) {
  g_dead = 1;
  append_refusal();
}

int nwchemc_guard_armed_(void) { return g_depth > 0 && !g_dead; }

int nwchemc_guard_enter_(void) {
  if (g_in_errquit)
    return 1;
  g_in_errquit = 1;
  return 0;
}

void nwchemc_guard_leave_(void) { g_in_errquit = 0; }

int nwchemc_guard_cleaning_(void) { return g_cleaning; }

void nwchemc_guard_set_cleaning_(int *flag) {
  g_cleaning = flag && *flag ? 1 : 0;
  if (g_cleaning)
    g_cleanup_hit = 0;
}

void nwchemc_guard_note_hit_(void) { g_cleanup_hit = 1; }

int nwchemc_guard_cleanup_hit_(void) { return g_cleanup_hit; }

void nwchemc_guard_store_(char *text, long long length) {
  if (!text || length < 0)
    length = 0;
  if (length > 511)
    length = 511;
  memcpy(g_text, text, (size_t)length);
  g_text[length] = '\0';
  while (length > 0 && (g_text[length - 1] == ' ' || g_text[length - 1] == '\0')) {
    g_text[length - 1] = '\0';
    length--;
  }
}

void nwchemc_guard_jump_(void) {
  if (g_depth <= 0 || g_depth > NWCHEMC_GUARD_MAX)
    return;
  longjmp(nwchemc_guard_env[g_depth - 1], 1);
}

void nwchemc_guard_message(char *buf, int len) {
  if (!buf || len <= 0)
    return;
  snprintf(buf, (size_t)len, "%s", g_text);
}

int nwchemc_in_parallel_(void) {
  if (!omp_in_parallel)
    return 0;
  return omp_in_parallel();
}

static void trim_copy(char *dst, size_t dst_len, const char *src, long long n) {
  if (n < 0)
    n = 0;
  if ((size_t)n >= dst_len)
    n = (long long)dst_len - 1;
  memcpy(dst, src, (size_t)n);
  dst[n] = '\0';
  while (n > 0 && (dst[n - 1] == ' ' || dst[n - 1] == '\n')) {
    dst[n - 1] = '\0';
    n--;
  }
}

/* The directories can hold files of the caller, so a failure removes only the
 * files that the calculation wrote: the ones that are new or changed since
 * nwchemc_note_files_ listed them. NWChem names its files PREFIX.SOMETHING. */
enum { NOTED_DIRS = 2 };

struct noted_file {
  char *name;
  struct timespec mtime;
  off_t size;
};

static struct {
  char path[1200];
  struct noted_file *files;
  size_t count;
  int complete;
} g_noted[NOTED_DIRS];

static int is_calc_file(const char *name, const char *stem) {
  size_t n = strlen(stem);
  return strncmp(name, stem, n) == 0 && name[n] == '.';
}

static int stat_in(const char *directory, const char *name, char *path,
                   size_t path_size, struct stat *st) {
  int n = snprintf(path, path_size, "%s/%s", directory, name);
  return n > 0 && (size_t)n < path_size && lstat(path, st) == 0 &&
         S_ISREG(st->st_mode);
}

void nwchemc_note_files_(int *which, char *dir, char *prefix,
                         long long dir_len, long long prefix_len) {
  if (!which || *which < 0 || *which >= NOTED_DIRS)
    return;
  for (size_t i = 0; i < g_noted[*which].count; ++i)
    free(g_noted[*which].files[i].name);
  g_noted[*which].count = 0;
  g_noted[*which].complete = 0;
  trim_copy(g_noted[*which].path, sizeof(g_noted[*which].path), dir, dir_len);
  char stem[300];
  trim_copy(stem, sizeof(stem), prefix, prefix_len);
  DIR *listing = stem[0] ? opendir(g_noted[*which].path) : NULL;
  if (!listing)
    return;
  int complete = 1;
  struct dirent *ent;
  while (complete && (ent = readdir(listing)) != NULL) {
    char path[1500];
    struct stat st;
    if (!is_calc_file(ent->d_name, stem) ||
        !stat_in(g_noted[*which].path, ent->d_name, path, sizeof(path), &st))
      continue;
    size_t count = g_noted[*which].count;
    struct noted_file *grown =
        realloc(g_noted[*which].files, (count + 1) * sizeof(*grown));
    if (grown)
      g_noted[*which].files = grown;
    char *name = grown ? malloc(strlen(ent->d_name) + 1) : NULL;
    if (!name) {
      complete = 0;
      break;
    }
    strcpy(name, ent->d_name);
    grown[count].name = name;
    grown[count].mtime = FILE_MTIME(st);
    grown[count].size = st.st_size;
    g_noted[*which].count = count + 1;
  }
  closedir(listing);
  g_noted[*which].complete = complete;
}

static int is_unchanged(int which, const char *name, const struct stat *st) {
  for (size_t i = 0; i < g_noted[which].count; ++i) {
    const struct noted_file *f = &g_noted[which].files[i];
    if (strcmp(f->name, name) == 0)
      return f->size == st->st_size &&
             f->mtime.tv_sec == FILE_MTIME(*st).tv_sec &&
             f->mtime.tv_nsec == FILE_MTIME(*st).tv_nsec;
  }
  return 0;
}

/* keep is the database, which is still open. */
void nwchemc_drop_files_(int *which, char *prefix, char *keep,
                         long long prefix_len, long long keep_len) {
  if (!which || *which < 0 || *which >= NOTED_DIRS || !g_noted[*which].complete)
    return;
  char stem[300];
  char keep_path[1500];
  trim_copy(stem, sizeof(stem), prefix, prefix_len);
  trim_copy(keep_path, sizeof(keep_path), keep, keep_len);
  const char *slash = strrchr(keep_path, '/');
  const char *keep_name = slash ? slash + 1 : keep_path;
  DIR *listing = opendir(g_noted[*which].path);
  if (!listing)
    return;
  struct dirent *ent;
  while ((ent = readdir(listing)) != NULL) {
    char path[1500];
    struct stat st;
    if (!is_calc_file(ent->d_name, stem) ||
        strcmp(ent->d_name, keep_name) == 0 ||
        !stat_in(g_noted[*which].path, ent->d_name, path, sizeof(path), &st) ||
        is_unchanged(*which, ent->d_name, &st))
      continue;
    unlink(path);
  }
  closedir(listing);
}
