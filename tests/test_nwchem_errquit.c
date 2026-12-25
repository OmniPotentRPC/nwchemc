/* A geometry whose SCF cannot finish must return the text of that failure
 * and leave the process able to evaluate another geometry. The comparison
 * bound is the SCF threshold written in the input, 1.0e-8. */
#define _POSIX_C_SOURCE 200809L
#include "nwchemc.h"

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cmocka.h>

extern char **environ;
extern void nwchemc_call_errquit(void);
extern void nwchemc_runtime_counts(int *n_ga, long long *ma_left);

static int count_fds(void);
static int count_dir(const char *path);

static void print_runtime(const char *tag) {
  int n_ga = -1;
  long long ma_left = -1;
  nwchemc_runtime_counts(&n_ga, &ma_left);
  fprintf(stderr, "%s ga=%d ma=%lld fd=%d scratch=%d permanent=%d\n", tag,
          n_ga, ma_left, count_fds(), count_dir(NWCHEMC_TEST_SCRATCH_DIR),
          count_dir(NWCHEMC_TEST_PERMANENT_DIR));
}

static const char *g_scf_good = NULL;
static const char *g_scf_short = NULL;
static const char *g_dft_good = NULL;
static const char *g_dft_short = NULL;

/* O2 stretched to 2.5 Angstrom. A triplet ROHF there is not at the
 * threshold after two iterations, which is what the short input asks for. */
static const int k_numbers[2] = {8, 8};
static const double k_positions[6] = {0.0, 0.0, -1.25, 0.0, 0.0, 1.25};
static const double k_scf_thresh = 1.0e-8;

static int ensure_dir(const char *path) {
  if (mkdir(path, 0777) == 0 || errno == EEXIST)
    return 0;
  fprintf(stderr, "mkdir failed for %s: %s\n", path, strerror(errno));
  return -1;
}

static unsigned char *read_file(const char *path, size_t *size) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return NULL;
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return NULL;
  }
  long n = ftell(fp);
  if (n <= 0) {
    fclose(fp);
    return NULL;
  }
  rewind(fp);
  unsigned char *buf = (unsigned char *)malloc((size_t)n);
  if (!buf) {
    fclose(fp);
    return NULL;
  }
  if (fread(buf, 1, (size_t)n, fp) != (size_t)n) {
    free(buf);
    fclose(fp);
    return NULL;
  }
  fclose(fp);
  *size = (size_t)n;
  return buf;
}

static int count_dir(const char *path) {
  DIR *dir = opendir(path);
  if (!dir)
    return -1;
  int n = 0;
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    n++;
  }
  closedir(dir);
  return n;
}

static void list_dir(const char *path) {
  DIR *dir = opendir(path);
  if (!dir) {
    fprintf(stderr, "LEFTOVER %s (unreadable)\n", path);
    return;
  }
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    fprintf(stderr, "LEFTOVER %s/%s\n", path, ent->d_name);
  }
  closedir(dir);
}

static int count_fds(void) {
  DIR *dir = opendir("/proc/self/fd");
  if (!dir)
    return -1;
  int n = 0;
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    n++;
  }
  closedir(dir);
  /* The scan counted the directory itself, which is now closed. */
  return n - 1;
}

static void require_message(const NWChemCResult *result, const char *needle) {
  if (result->ok != 0)
    fail_msg("expected a failed calculation, got ok=%d energy=%.17g (%s)",
             result->ok, result->energy_h, result->message);
  if (!strstr(result->message, needle))
    fail_msg("message %s does not contain %s", result->message, needle);
  fprintf(stderr, "FAILTEXT %s\n", result->message);
}

static void wipe_dir(const char *path) {
  DIR *dir = opendir(path);
  if (!dir)
    return;
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    char full[4096];
    snprintf(full, sizeof(full), "%s/%s", path, ent->d_name);
    unlink(full);
  }
  closedir(dir);
}

/* A file of the caller. Its name starts like those of the calculation. */
static void write_caller_file(const char *dir) {
  char path[4096];
  snprintf(path, sizeof(path), "%s/nwchemc.toml", dir);
  FILE *fp = fopen(path, "w");
  assert_non_null(fp);
  fputs("caller\n", fp);
  fclose(fp);
}

static void require_caller_file(const char *dir) {
  char path[4096];
  snprintf(path, sizeof(path), "%s/nwchemc.toml", dir);
  if (access(path, F_OK) != 0)
    fail_msg("a failed calculation deleted %s", path);
}

/* The marker is one line on the standard error stream. The calculation
 * log stays on the standard output stream, which this process inherits. */
static int run_fresh(const char *params_path, double *energy, double *grad) {
  int pipes[2];
  if (pipe(pipes) != 0)
    return -1;
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, pipes[1], STDERR_FILENO);
  posix_spawn_file_actions_addclose(&actions, pipes[0]);
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
  posix_spawnattr_setpgroup(&attr, 0);
  char exe[4096];
  ssize_t nexe = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (nexe < 0) {
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);
    close(pipes[0]);
    close(pipes[1]);
    return -1;
  }
  exe[nexe] = '\0';
  char *argv[] = {exe, "--fresh", (char *)params_path, NULL};
  pid_t pid = 0;
  int rc = posix_spawn(&pid, exe, &actions, &attr, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  posix_spawnattr_destroy(&attr);
  close(pipes[1]);
  if (rc != 0) {
    close(pipes[0]);
    return -1;
  }
  size_t cap = 4096;
  size_t used = 0;
  char *buf = (char *)malloc(cap);
  if (!buf) {
    close(pipes[0]);
    waitpid(pid, NULL, 0);
    return -1;
  }
  for (;;) {
    if (used + 1024 > cap) {
      size_t next = cap * 2;
      char *grown = (char *)realloc(buf, next);
      if (!grown)
        break;
      buf = grown;
      cap = next;
    }
    ssize_t n = read(pipes[0], buf + used, cap - 1 - used);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (n == 0)
      break;
    used += (size_t)n;
  }
  buf[used] = '\0';
  close(pipes[0]);
  int status = 0;
  if (waitpid(pid, &status, 0) < 0) {
    free(buf);
    return -1;
  }
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    fprintf(stderr, "fresh child status %d\n%s\n", status, buf);
    free(buf);
    return -1;
  }
  const char *line = strstr(buf, "NWCHEMC_FRESH");
  if (!line) {
    fprintf(stderr, "fresh child had no marker\n%s\n", buf);
    free(buf);
    return -1;
  }
  double g[6];
  double e = 0.0;
  int got = sscanf(line, "NWCHEMC_FRESH %lf %lf %lf %lf %lf %lf %lf", &e,
                   &g[0], &g[1], &g[2], &g[3], &g[4], &g[5]);
  free(buf);
  if (got != 7)
    return -1;
  *energy = e;
  memcpy(grad, g, sizeof(g));
  return 0;
}

static void abort_outside_main(const char *params_path) {
  double grad[6];
  memset(grad, 0, sizeof(grad));
  size_t n = 0;
  unsigned char *params = read_file(params_path, &n);
  if (!params) {
    fprintf(stderr, "outside open failed\n");
    exit(2);
  }
  NWChemCResult result = nwchemc_energy_gradient(2, k_positions, k_numbers,
                                                 params, n, grad);
  free(params);
  if (!result.ok) {
    fprintf(stderr, "outside setup failed: %s\n", result.message);
    nwchemc_finalize();
    exit(3);
  }
  nwchemc_call_errquit();
  fprintf(stderr, "OUTSIDE_RETURNED\n");
  exit(0);
}

static void fresh_main(const char *params_path) {
  size_t n = 0;
  unsigned char *params = read_file(params_path, &n);
  if (!params) {
    fprintf(stderr, "fresh open failed\n");
    exit(2);
  }
  double grad[6];
  memset(grad, 0, sizeof(grad));
  NWChemCResult result = nwchemc_energy_gradient(2, k_positions, k_numbers,
                                                 params, n, grad);
  free(params);
  if (!result.ok) {
    fprintf(stderr, "fresh gradient failed: %s\n", result.message);
    nwchemc_finalize();
    exit(3);
  }
  fprintf(stderr, "NWCHEMC_FRESH %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
          result.energy_h, grad[0], grad[1], grad[2], grad[3], grad[4],
          grad[5]);
  fflush(stderr);
  nwchemc_finalize();
  exit(0);
}

static void assert_matches_fresh(double fresh_e, const double *fresh_g,
                                 double energy, const double *grad) {
  fprintf(stderr, "COMPARE recovered %.17g fresh %.17g\n", energy, fresh_e);
  if (!(fabs(energy - fresh_e) <= k_scf_thresh))
    fail_msg("energy %.17g differs from a fresh process %.17g", energy,
             fresh_e);
  for (int i = 0; i < 6; ++i) {
    if (!(fabs(grad[i] - fresh_g[i]) <= k_scf_thresh))
      fail_msg("gradient[%d] %.17g differs from a fresh process %.17g", i,
               grad[i], fresh_g[i]);
  }
}

static NWChemCResult eval_gradient(const char *path, double *grad) {
  size_t n = 0;
  unsigned char *params = read_file(path, &n);
  assert_non_null(params);
  NWChemCResult result =
      nwchemc_energy_gradient(2, k_positions, k_numbers, params, n, grad);
  free(params);
  return result;
}

/* OH with an even number of open shells, which no occupation has: NWChem
 * stops in the energy run that comes before the second derivatives. */
static NWChemCResult eval_impossible_analytic_hessian(const char *path) {
  const int numbers[2] = {8, 1};
  double hessian[36];
  size_t n = 0;
  unsigned char *params = read_file(path, &n);
  assert_non_null(params);
  NWChemCResult result =
      nwchemc_analytic_hessian(2, k_positions, numbers, params, n, hessian);
  free(params);
  return result;
}

static NWChemCResult eval_energy(const char *path) {
  size_t n = 0;
  unsigned char *params = read_file(path, &n);
  assert_non_null(params);
  NWChemCResult result =
      nwchemc_energy(2, k_positions, k_numbers, params, n);
  free(params);
  return result;
}

static void assert_outside_aborts(void) {
  int pipes[2];
  if (pipe(pipes) != 0)
    fail_msg("pipe failed");
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, pipes[1], STDERR_FILENO);
  posix_spawn_file_actions_addclose(&actions, pipes[0]);
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
  posix_spawnattr_setpgroup(&attr, 0);
  char exe[4096];
  ssize_t nexe = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (nexe < 0)
    fail_msg("readlink failed");
  exe[nexe] = '\0';
  char *argv[] = {exe, "--abort-outside", (char *)g_scf_good, NULL};
  pid_t pid = 0;
  int rc = posix_spawn(&pid, exe, &actions, &attr, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  posix_spawnattr_destroy(&attr);
  close(pipes[1]);
  if (rc != 0)
    fail_msg("spawn failed");
  char buf[4096];
  size_t used = 0;
  while (used + 1 < sizeof(buf)) {
    ssize_t n = read(pipes[0], buf + used, sizeof(buf) - 1 - used);
    if (n < 0)
      break;
    if (n == 0)
      break;
    used += (size_t)n;
  }
  buf[used] = '\0';
  close(pipes[0]);
  int status = 0;
  if (waitpid(pid, &status, 0) < 0)
    fail_msg("wait failed");
  fprintf(stderr, "OUTSIDE status %d\n", status);
  if (strstr(buf, "OUTSIDE_RETURNED") || (WIFEXITED(status) && WEXITSTATUS(status) == 0))
    fail_msg("errquit outside an entry returned: %s", buf);
}

static void test_failed_scf_then_a_good_geometry(void **state) {
  (void)state;
  assert_true(nwchemc_available());
  wipe_dir(NWCHEMC_TEST_SCRATCH_DIR);
  wipe_dir(NWCHEMC_TEST_PERMANENT_DIR);
  double scf_fresh_e = 0.0;
  double scf_fresh_g[6];
  double dft_fresh_e = 0.0;
  double dft_fresh_g[6];
  if (run_fresh(g_scf_good, &scf_fresh_e, scf_fresh_g) != 0)
    fail_msg("fresh SCF process did not return a gradient");
  wipe_dir(NWCHEMC_TEST_SCRATCH_DIR);
  wipe_dir(NWCHEMC_TEST_PERMANENT_DIR);
  if (run_fresh(g_dft_good, &dft_fresh_e, dft_fresh_g) != 0)
    fail_msg("fresh DFT process did not return a gradient");
  wipe_dir(NWCHEMC_TEST_SCRATCH_DIR);
  wipe_dir(NWCHEMC_TEST_PERMANENT_DIR);
  fprintf(stderr, "FRESH scf %.17g dft %.17g\n", scf_fresh_e, dft_fresh_e);
  double grad[6];
  memset(grad, 0, sizeof(grad));

  write_caller_file(NWCHEMC_TEST_SCRATCH_DIR);
  write_caller_file(NWCHEMC_TEST_PERMANENT_DIR);

  fprintf(stderr, "calling gradient with maxiter 2\n");
  fflush(stderr);
  NWChemCResult failed = eval_gradient(g_scf_short, grad);
  require_message(&failed, "scf_gradient: scf energy failed");
  print_runtime("AFTER_FAIL");
  list_dir(NWCHEMC_TEST_SCRATCH_DIR);
  list_dir(NWCHEMC_TEST_PERMANENT_DIR);

  NWChemCResult energy_fail = eval_energy(g_scf_short);
  require_message(&energy_fail, "Calculation failed to converge");
  memset(grad, 0, sizeof(grad));
  NWChemCResult good = eval_gradient(g_scf_good, grad);
  if (!good.ok)
    fail_msg("good SCF gradient failed: %s", good.message);
  assert_matches_fresh(scf_fresh_e, scf_fresh_g, good.energy_h, grad);

  memset(grad, 0, sizeof(grad));
  NWChemCResult dft_fail = eval_gradient(g_dft_short, grad);
  require_message(&dft_fail, "Calculation failed to converge");
  memset(grad, 0, sizeof(grad));
  NWChemCResult dft_good = eval_gradient(g_dft_good, grad);
  if (!dft_good.ok)
    fail_msg("good DFT gradient failed: %s", dft_good.message);
  assert_matches_fresh(dft_fresh_e, dft_fresh_g, dft_good.energy_h, grad);

  NWChemCResult hessian_fail = eval_impossible_analytic_hessian(g_dft_good);
  require_message(&hessian_fail,
                  "no. of electrons and multiplicity not compatible");
  memset(grad, 0, sizeof(grad));
  dft_good = eval_gradient(g_dft_good, grad);
  if (!dft_good.ok)
    fail_msg("DFT gradient after a failed Hessian failed: %s",
             dft_good.message);
  assert_matches_fresh(dft_fresh_e, dft_fresh_g, dft_good.energy_h, grad);

  int n_ga0 = -1;
  long long ma0 = -1;
  nwchemc_runtime_counts(&n_ga0, &ma0);
  int fd0 = count_fds();
  int scratch0 = count_dir(NWCHEMC_TEST_SCRATCH_DIR);
  int permanent0 = count_dir(NWCHEMC_TEST_PERMANENT_DIR);
  fprintf(stderr, "BEFORE_100 ga=%d ma=%lld fd=%d scratch=%d permanent=%d\n",
          n_ga0, ma0, fd0, scratch0, permanent0);
  int fd_held = -1;
  int scratch_held = -1;
  int permanent_held = -1;
  int ga_held = -1;
  long long ma_held = -1;
  for (int i = 0; i < 100; ++i) {
    memset(grad, 0, sizeof(grad));
    NWChemCResult again = eval_gradient(g_scf_short, grad);
    if (again.ok != 0 || !strstr(again.message, "scf_gradient: scf energy failed"))
      fail_msg("failure %d: ok=%d %s", i, again.ok, again.message);
    if (i == 0) {
      nwchemc_runtime_counts(&ga_held, &ma_held);
      fd_held = count_fds();
      scratch_held = count_dir(NWCHEMC_TEST_SCRATCH_DIR);
      permanent_held = count_dir(NWCHEMC_TEST_PERMANENT_DIR);
      fprintf(stderr, "AFTER_FIRST ga=%d ma=%lld fd=%d scratch=%d permanent=%d\n",
              ga_held, ma_held, fd_held, scratch_held, permanent_held);
    }
  }
  int n_ga1 = -1;
  long long ma1 = -1;
  nwchemc_runtime_counts(&n_ga1, &ma1);
  int fd1 = count_fds();
  int scratch1 = count_dir(NWCHEMC_TEST_SCRATCH_DIR);
  int permanent1 = count_dir(NWCHEMC_TEST_PERMANENT_DIR);
  fprintf(stderr, "AFTER_100 ga=%d ma=%lld fd=%d scratch=%d permanent=%d\n",
          n_ga1, ma1, fd1, scratch1, permanent1);
  assert_int_equal(n_ga1, ga_held);
  if (ma1 != ma_held)
    fail_msg("MA stack %lld after 100 failures, was %lld after the first", ma1,
             ma_held);
  assert_int_equal(fd1, fd_held);
  assert_int_equal(scratch1, scratch_held);
  assert_int_equal(permanent1, permanent_held);
  if (n_ga1 > n_ga0 || fd1 > fd0 || scratch1 > scratch0 || permanent1 > permanent0)
    fail_msg("a count grew across the failures");

  memset(grad, 0, sizeof(grad));
  NWChemCResult last = eval_gradient(g_scf_good, grad);
  if (!last.ok)
    fail_msg("good SCF gradient after 100 failures failed: %s", last.message);
  assert_matches_fresh(scf_fresh_e, scf_fresh_g, last.energy_h, grad);
  require_caller_file(NWCHEMC_TEST_SCRATCH_DIR);
  require_caller_file(NWCHEMC_TEST_PERMANENT_DIR);
  assert_outside_aborts();
}

static int setup_dirs(void **state) {
  (void)state;
  if (ensure_dir(NWCHEMC_TEST_SCRATCH_DIR) != 0)
    return 1;
  return ensure_dir(NWCHEMC_TEST_PERMANENT_DIR);
}

static int teardown_nwchem(void **state) {
  (void)state;
  nwchemc_finalize();
  return 0;
}

int main(int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "--fresh") == 0)
    fresh_main(argv[2]);
  if (argc == 3 && strcmp(argv[1], "--abort-outside") == 0)
    abort_outside_main(argv[2]);
  if (argc != 5) {
    fprintf(stderr,
            "usage: %s SCF_GOOD SCF_SHORT DFT_GOOD DFT_SHORT\n", argv[0]);
    return 2;
  }
  g_scf_good = argv[1];
  g_scf_short = argv[2];
  g_dft_good = argv[3];
  g_dft_short = argv[4];
  const struct CMUnitTest tests[] = {
      cmocka_unit_test_setup_teardown(test_failed_scf_then_a_good_geometry,
                                      setup_dirs, teardown_nwchem),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
