/* qa_run: runs QA scenario files (the .qa files in tests/qa) against the real program, each with a vault and state folders of its own, and reports which pass.
 *
 *   qa_run [--keep DIR] [--filter TEXT] [--timeout S] [--verbose] <exhaust> <file.qa | folder> ...
 *
 * A scenario file (docs/QA.md):
 *   title: what the scenario shows                 (optional; the file name otherwise)
 *   open: Home.md                                  (optional: the note opened at start, EXHAUST_OPEN)
 *   env: NAME=value                                (optional, repeatable: more environment for the program)
 *   file: Home.md                                  (a file of the vault; its lines follow, each starting with "|", "| " or "|" alone for a blank line)
 *   | # Welcome
 *   |
 *   | Hello.
 *   script:                                        (the rest of the file is the script: include/exhaust_qa.h and the old input commands)
 *   wait-for "Home"
 *   expect-view note
 *
 * The program runs headless (SDL's dummy video driver and software renderer), with EXHAUST_QA=1 so an unknown command fails and the end of the
 * script quits, and EXHAUST_QA_OUT pointing at the scenario's folder, where a failure leaves fail.ppm (the window) and fail-tree.txt (the widgets).
 * A scenario passes when the program exits with 0 and printed "QA PASS"; a crash, a hang (killed after the timeout) or a failed check fail it.
 * Portable C with SDL's process and file functions, so it runs on Windows, Linux and macOS. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Opts { const char *keep; const char *filter; int timeout_s; int verbose; const char *exe; } Opts;

static char *read_all(const char *path, size_t *len) {
    size_t n = 0;
    void *d = SDL_LoadFile(path, &n);
    if (len) *len = n;
    return d;
}

static int write_all(const char *path, const char *data, size_t len) {
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    int ok;
    if (!io) return 0;
    ok = SDL_WriteIO(io, data, len) == len;
    SDL_CloseIO(io);
    return ok;
}

static void make_parents(const char *path) {
    char tmp[2048];
    char *slash;
    SDL_snprintf(tmp, sizeof tmp, "%s", path);
    slash = SDL_strrchr(tmp, '/');
    if (slash) { *slash = 0; SDL_CreateDirectory(tmp); }
}

static SDL_EnumerationResult rm_cb(void *u, const char *dir, const char *name) {
    char p[2048];
    SDL_PathInfo info;
    (void)u;
    SDL_snprintf(p, sizeof p, "%s%s", dir, name);
    if (SDL_GetPathInfo(p, &info) && info.type == SDL_PATHTYPE_DIRECTORY) { SDL_EnumerateDirectory(p, rm_cb, NULL); }
    SDL_RemovePath(p);
    return SDL_ENUM_CONTINUE;
}
static void rm_tree(const char *path) { SDL_EnumerateDirectory(path, rm_cb, NULL); SDL_RemovePath(path); }

typedef struct Scenario {
    char title[512], open[1024];
    char *env[32]; int nenv;
    char *script;
    char err[512];
} Scenario;

/* Reads a scenario file and writes its vault files under vault/. 0 on a format error (in sc->err). */
static int load_scenario(const char *file, const char *vault, Scenario *sc) {
    size_t len = 0;
    char *text = read_all(file, &len), *p, *line;
    char cur[1024] = "", *buf = NULL;
    size_t blen = 0, bcap = 0;
    int in_script = 0, ok = 1, line_no = 0;
    if (!text) { SDL_snprintf(sc->err, sizeof sc->err, "cannot read %s", file); return 0; }
    SDL_CreateDirectory(vault);
    for (p = text; p && *p && !in_script;) {
        char *end = SDL_strchr(p, '\n');
        line = p;
        if (end) { *end = 0; p = end + 1; } else p = NULL;
        line_no++;
        if (*line && line[SDL_strlen(line) - 1] == '\r') line[SDL_strlen(line) - 1] = 0;
        if (line[0] == '|') {
            const char *t = line[1] == ' ' ? line + 2 : line + 1;
            size_t n = SDL_strlen(t);
            if (!cur[0]) { SDL_snprintf(sc->err, sizeof sc->err, "line %d: a '|' line outside a file:", line_no); ok = 0; break; }
            if (blen + n + 2 > bcap) { bcap = (blen + n + 2) * 2; buf = SDL_realloc(buf, bcap); }
            SDL_memcpy(buf + blen, t, n); blen += n; buf[blen++] = '\n';
            continue;
        }
        if (cur[0]) {   /* the end of a file's lines */
            char full[2048];
            SDL_snprintf(full, sizeof full, "%s/%s", vault, cur);
            make_parents(full);
            write_all(full, buf ? buf : "", blen);
            cur[0] = 0; blen = 0;
        }
        if (!SDL_strncmp(line, "title:", 6)) SDL_snprintf(sc->title, sizeof sc->title, "%s", line + 6 + (line[6] == ' '));
        else if (!SDL_strncmp(line, "open:", 5)) SDL_snprintf(sc->open, sizeof sc->open, "%s", line + 5 + (line[5] == ' '));
        else if (!SDL_strncmp(line, "env:", 4) && sc->nenv < 32) sc->env[sc->nenv++] = SDL_strdup(line + 4 + (line[4] == ' '));
        else if (!SDL_strncmp(line, "file:", 5)) {
            char full[2048];
            SDL_snprintf(cur, sizeof cur, "%s", line + 5 + (line[5] == ' '));
            SDL_snprintf(full, sizeof full, "%s/%s", vault, cur);
            make_parents(full);
            write_all(full, "", 0);                       /* a file with no lines is an empty file */
        }
        else if (!SDL_strncmp(line, "notes:", 6)) {      /* notes: N: N notes in folders of 100, Gen/F<k>/Note <i>.md, each linking to the next two and to note 0 (a big vault) */
            int count = SDL_atoi(line + 6), i;
            if (count < 1 || count > 100000) { SDL_snprintf(sc->err, sizeof sc->err, "line %d: notes: takes 1 to 100000", line_no); ok = 0; break; }
            for (i = 0; i < count; i++) {
                char full[2048], body[400];
                int blen2 = SDL_snprintf(body, sizeof body, "# Note %d\n\nLinks to [[Note %d]], [[Note %d]] and [[Note 0]]. Words for search: alpha beta gamma %d.\n", i, (i + 1) % count, (i + 2) % count, i);
                SDL_snprintf(full, sizeof full, "%s/Gen/F%d/Note %d.md", vault, i / 100, i);
                make_parents(full);
                write_all(full, body, (size_t)blen2);
            }
        }
        else if (!SDL_strncmp(line, "dir:", 4)) { char full[2048]; SDL_snprintf(full, sizeof full, "%s/%s", vault, line + 4 + (line[4] == ' ')); SDL_CreateDirectory(full); }
        else if (!SDL_strcmp(line, "script:")) in_script = 1;
        else if (line[0] == '#' || line[0] == 0) {}
        else { SDL_snprintf(sc->err, sizeof sc->err, "line %d: unknown header \"%.60s\"", line_no, line); ok = 0; break; }
    }
    if (ok && cur[0]) { char full[2048]; SDL_snprintf(full, sizeof full, "%s/%s", vault, cur); make_parents(full); write_all(full, buf ? buf : "", blen); }
    if (ok && !in_script) { SDL_snprintf(sc->err, sizeof sc->err, "no \"script:\" line"); ok = 0; }
    if (ok) {   /* the script keeps its own line numbers: blank lines stand for the header, so "line N" in a failure is the line of the .qa file */
        size_t rest = p ? SDL_strlen(p) : 0, i;
        sc->script = SDL_malloc((size_t)line_no + rest + 1);
        for (i = 0; i < (size_t)line_no; i++) sc->script[i] = '\n';
        if (rest) SDL_memcpy(sc->script + line_no, p, rest);
        sc->script[(size_t)line_no + rest] = 0;
    }
    SDL_free(buf);
    SDL_free(text);
    return ok;
}

static const char *base_name(const char *p) {
    const char *s = SDL_strrchr(p, '/'), *b = SDL_strrchr(p, '\\');
    if (b && (!s || b > s)) s = b;
    return s ? s + 1 : p;
}

static int run_one(const Opts *o, const char *file, const char *work_root, int index) {
    char dir[2048], vault[2100], path[2200], log_path[2200];
    Scenario sc;
    SDL_Environment *env;
    SDL_PropertiesID props;
    SDL_Process *proc;
    SDL_IOStream *log_io;
    const char *args[3];
    int exit_code = -1, finished = 0, passed = 0;
    Uint64 start;
    char *log;
    size_t log_len = 0;
    SDL_memset(&sc, 0, sizeof sc);
    SDL_snprintf(dir, sizeof dir, "%s/%02d-%s", work_root, index, base_name(file));
    rm_tree(dir);                                                       /* a folder kept by an earlier --keep run: its session and settings must not leak into this one */
    SDL_CreateDirectory(dir);
    SDL_snprintf(vault, sizeof vault, "%s/vault", dir);
    if (!load_scenario(file, vault, &sc)) { printf("FAILED %s: %s\n", base_name(file), sc.err); return 0; }
    SDL_snprintf(path, sizeof path, "%s/script.txt", dir);
    write_all(path, sc.script, SDL_strlen(sc.script));
    env = SDL_CreateEnvironment(true);
    {   /* state folders of its own: nothing of the developer's own settings or of an earlier scenario */
        static const char *const vars[][2] = {{"XDG_CONFIG_HOME", "cfg"}, {"XDG_DATA_HOME", "data"}, {"XDG_CACHE_HOME", "cache"}, {"HOME", "home"},
                                              {"USERPROFILE", "home"}, {"APPDATA", "appdata"}, {"LOCALAPPDATA", "localappdata"}};
        size_t i;
        for (i = 0; i < sizeof vars / sizeof vars[0]; i++) {
            char v[2200];
            SDL_snprintf(v, sizeof v, "%s/%s", dir, vars[i][1]);
            SDL_CreateDirectory(v);
            SDL_SetEnvironmentVariable(env, vars[i][0], v, true);
        }
    }
    SDL_SetEnvironmentVariable(env, "SDL_VIDEODRIVER", "dummy", true);
    SDL_SetEnvironmentVariable(env, "SDL_RENDER_DRIVER", "software", true);
    SDL_SetEnvironmentVariable(env, "SDL_AUDIO_DRIVER", "dummy", true);
    SDL_SetEnvironmentVariable(env, "EXHAUST_SCRIPT", path, true);
    SDL_SetEnvironmentVariable(env, "EXHAUST_QA", "1", true);
    SDL_SetEnvironmentVariable(env, "EXHAUST_QA_OUT", dir, true);
    {   /* a web link that is clicked is written here, not opened in a browser (expect-url-opened) */
        char ul[2200];
        SDL_snprintf(ul, sizeof ul, "%s/urls.txt", dir);
        SDL_SetEnvironmentVariable(env, "EXHAUST_URL_LOG", ul, true);
    }
    if (sc.open[0]) SDL_SetEnvironmentVariable(env, "EXHAUST_OPEN", sc.open, true);
    else SDL_UnsetEnvironmentVariable(env, "EXHAUST_OPEN");
    {
        int i;
        for (i = 0; i < sc.nenv; i++) {
            char *eq = SDL_strchr(sc.env[i], '=');
            if (eq) { *eq = 0; SDL_SetEnvironmentVariable(env, sc.env[i], eq + 1, true); }
        }
    }
    SDL_snprintf(log_path, sizeof log_path, "%s/output.txt", dir);
    log_io = SDL_IOFromFile(log_path, "wb");
    args[0] = o->exe; args[1] = vault; args[2] = NULL;
    props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    if (log_io) {
        SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT);
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, log_io);
        SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    }
    start = SDL_GetTicks();
    proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        printf("FAILED %s: the program could not be started (%s)\n", base_name(file), SDL_GetError());
        if (log_io) SDL_CloseIO(log_io);
        SDL_DestroyEnvironment(env);
        return 0;
    }
    while (!(finished = SDL_WaitProcess(proc, false, &exit_code))) {
        if (SDL_GetTicks() - start > (Uint64)o->timeout_s * 1000) { SDL_KillProcess(proc, true); SDL_WaitProcess(proc, true, &exit_code); break; }
        SDL_Delay(50);
    }
    SDL_DestroyProcess(proc);
    if (log_io) SDL_CloseIO(log_io);
    SDL_DestroyEnvironment(env);
    log = read_all(log_path, &log_len);
    passed = finished && exit_code == 0 && log && SDL_strstr(log, "QA PASS");
    printf("%s %s%s%s (%.1f s)\n", passed ? "ok    " : "FAILED", base_name(file), sc.title[0] ? ": " : "", sc.title, (double)(SDL_GetTicks() - start) / 1000.0);
    if (!passed) {
        const char *f = log ? SDL_strstr(log, "QA FAIL") : NULL;
        if (!finished) printf("    the program did not finish within %d s (killed)\n", o->timeout_s);
        else if (!f) printf("    the program exited with %d without a QA result (a crash, or an early exit)\n", exit_code);
        if (f) { const char *e = SDL_strstr(f, "\n    "); const char *e2 = e ? SDL_strchr(e + 1, '\n') : NULL; printf("    %.*s\n", (int)(e2 ? (size_t)(e2 - f) : SDL_strlen(f)), f); }
        if (o->verbose || !f) printf("---- output ----\n%s\n----------------\n", log ? log : "(none)");
        printf("    the window and the widgets at the failure: %s/fail.ppm, %s/fail-tree.txt\n", dir, dir);
    } else if (o->verbose && log) printf("%s\n", log);
    SDL_free(log);
    SDL_free(sc.script);
    { int i; for (i = 0; i < sc.nenv; i++) SDL_free(sc.env[i]); }
    return passed;
}

typedef struct List { char **v; int n, cap; } List;
static void list_add(List *l, const char *s) { if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 32; l->v = SDL_realloc(l->v, (size_t)l->cap * sizeof *l->v); } l->v[l->n++] = SDL_strdup(s); }
static int cmp_str(const void *a, const void *b) { return SDL_strcmp(*(char *const *)a, *(char *const *)b); }
static SDL_EnumerationResult dir_cb(void *u, const char *dir, const char *name) {
    size_t n = SDL_strlen(name);
    if (n > 3 && !SDL_strcmp(name + n - 3, ".qa")) { char p[2048]; SDL_snprintf(p, sizeof p, "%s%s", dir, name); list_add(u, p); }
    return SDL_ENUM_CONTINUE;
}

int main(int argc, char **argv) {
    Opts o;
    List files = {0};
    int i, passed = 0, ran = 0;
    char work[2048];
    SDL_memset(&o, 0, sizeof o);
    o.timeout_s = 90;
    for (i = 1; i < argc; i++) {
        if (!SDL_strcmp(argv[i], "--keep") && i + 1 < argc) o.keep = argv[++i];
        else if (!SDL_strcmp(argv[i], "--filter") && i + 1 < argc) o.filter = argv[++i];
        else if (!SDL_strcmp(argv[i], "--timeout") && i + 1 < argc) o.timeout_s = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--verbose")) o.verbose = 1;
        else if (!o.exe) o.exe = argv[i];
        else {
            SDL_PathInfo info;
            if (SDL_GetPathInfo(argv[i], &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
                size_t before = (size_t)files.n;
                SDL_EnumerateDirectory(argv[i], dir_cb, &files);
                if ((size_t)files.n > before) SDL_qsort(files.v + before, (size_t)files.n - before, sizeof *files.v, cmp_str);
            } else list_add(&files, argv[i]);
        }
    }
    if (!o.exe || files.n == 0) { fprintf(stderr, "usage: qa_run [--keep DIR] [--filter TEXT] [--timeout S] [--verbose] <exhaust> <file.qa | folder> ...\n"); return 2; }
    if (o.keep) SDL_snprintf(work, sizeof work, "%s", o.keep);
    else {
        const char *t = SDL_getenv("TMPDIR");
        if (!t || !*t) t = SDL_getenv("TEMP");
        if (!t || !*t) t = SDL_getenv("TMP");
        if (!t || !*t) t = ".";
        SDL_snprintf(work, sizeof work, "%s/exhaust_qa_%llu", t, (unsigned long long)SDL_GetTicksNS() ^ (unsigned long long)SDL_GetPerformanceCounter());
    }
    SDL_CreateDirectory(work);
    setvbuf(stdout, NULL, _IONBF, 0);
    for (i = 0; i < files.n; i++) {
        if (o.filter && !SDL_strstr(files.v[i], o.filter)) continue;
        ran++;
        passed += run_one(&o, files.v[i], work, i + 1);
    }
    printf("%d of %d scenarios passed\n", passed, ran);
    if (passed == ran && !o.keep) rm_tree(work);
    else printf("the scenarios' folders are kept in %s\n", work);
    for (i = 0; i < files.n; i++) SDL_free(files.v[i]);
    SDL_free(files.v);
    return passed == ran && ran > 0 ? 0 : 1;
}
