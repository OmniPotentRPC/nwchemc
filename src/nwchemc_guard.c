/* Runtime around one NWChem calculation.
 *
 * setjmp records the frame that is still on the stack. errquit longjmps
 * back to that frame when a calculation is active, and calls ga_error when
 * none is. The replacement is an ordinary definition. The engine archive is
 * linked before the NWChem archives, and the link keeps the first definition.
 * A wrap flag is not used: one of the two linkers this build supports has none.
 */
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <dirent.h>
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

static const char *base_name(const char *path) {
  const char *slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

/* Drop files the failed calculation left under dir. keep_path is the
 * database that the next calculation still has open. */
void nwchemc_unlink_prefix_(char *dir, char *prefix, char *keep,
                            long long dir_len, long long prefix_len,
                            long long keep_len) {
  char directory[1200];
  char stem[300];
  char keep_name[300];
  trim_copy(directory, sizeof(directory), dir ? dir : "", dir_len);
  trim_copy(stem, sizeof(stem), prefix ? prefix : "", prefix_len);
  trim_copy(keep_name, sizeof(keep_name), keep ? keep : "", keep_len);
  if (!directory[0] || !stem[0])
    return;
  const char *keep_base = base_name(keep_name);
  DIR *listing = opendir(directory);
  if (!listing)
    return;
  struct dirent *ent;
  while ((ent = readdir(listing)) != NULL) {
    if (strncmp(ent->d_name, stem, strlen(stem)) != 0)
      continue;
    if (keep_base[0] && strcmp(ent->d_name, keep_base) == 0)
      continue;
    char path[1500];
    snprintf(path, sizeof(path), "%s/%s", directory, ent->d_name);
    unlink(path);
  }
  closedir(listing);
}
