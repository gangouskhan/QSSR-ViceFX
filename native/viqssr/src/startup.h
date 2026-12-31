/* Log and game launch checks from Leonida Enhanced 3.3.0. */
typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);

static FILE *g_log;
static pthread_mutex_t g_log_mutex=PTHREAD_MUTEX_INITIALIZER;
static long g_log_size;
#define LOG_MAX 1000000                /* about 20 hours of play; then the next file, as after a start */
/* Broken-down local time from the libc's localtime_r (Sony's localtime_s underneath). The struct is zeroed first and
   only trusted when the day got filled in, so it does not matter whether the call returns the pointer or 0, or leaves
   tm_gmtoff / tm_zone unset. Returns 0 when nothing came back. */
static int local_tm(time_t t, struct tm *tm) {
    memset(tm, 0, sizeof *tm);
    (void)localtime_r(&t, tm);
    return tm->tm_mday >= 1 && tm->tm_mday <= 31 && tm->tm_mon >= 0 && tm->tm_mon <= 11;
}
static void log_open(void) {
    if (g_log) fclose(g_log);
    for (int i = OLD_LOGS; i > 0; i--) {                  /* payload.log -> .1 -> .2 ..., the oldest goes */
        char from[64], to[64];
        if (i>1) snprintf(from,sizeof from,QS_LOG_PATH ".%d",i-1);
        else snprintf(from,sizeof from,QS_LOG_PATH);
        snprintf(to,sizeof to,QS_LOG_PATH ".%d",i);
        rename(from, to);
    }
    g_log = fopen(QS_LOG_PATH, "w");
    g_log_size = 0;
}
/* payload.log: one session per file (or LOG_MAX bytes), the OLD_LOGS before it kept as payload.log.1 (the last) and up. Each
   line starts with the time from local_tm, to the millisecond, in the time zone named in the first line (the payload may only
   see UTC), so crashes and notes can be lined up with other logs. */
void lg(const char *fmt, ...) {
    char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    pthread_mutex_lock(&g_log_mutex);
    if (g_log) {
        struct timeval tv; struct tm tm; char ts[32] = "";
        gettimeofday(&tv, NULL);
        time_t t = tv.tv_sec;
        if (local_tm(t, &tm)) strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
        g_log_size += fprintf(g_log, "%s.%03d %s\n", ts, (int)(tv.tv_usec / 1000), b); fflush(g_log);
        if (g_log_size > LOG_MAX) {
            log_open();
            if (g_log) g_log_size += fprintf(g_log, "%s: the log goes on here, the part before is payload.log.1\n", g_build);
        }
    }
    klog_printf("[QSSR+ViceFX] %s\n", b);
    pthread_mutex_unlock(&g_log_mutex);
}
/* A line that is on the disk before the next step runs: when the console dies in that step, the log still names it. */
void lg_step(const char *what) {
    lg("%s", what);
    pthread_mutex_lock(&g_log_mutex);
    if (g_log) fsync(fileno(g_log));
    pthread_mutex_unlock(&g_log_mutex);
}
void notify(const char *fmt, ...) {
    notify_t n; va_list ap; memset(&n, 0, sizeof n);
    strcpy(n.msg, "QSSR+ViceFX: ");
    va_start(ap, fmt); vsnprintf(n.msg + strlen(n.msg), 2000, fmt, ap); va_end(ap);
    lg("NOTE %s", n.msg);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}

/* ------------------------------------------------------------ game process */
static struct timeval g_gta_start;   /* find_gta: the kernel's start time (ki_start, wall clock) of the game it found */
char g_gta_title[16];       /* find_gta: its title ID (game_titles in game_build.h; identify_game checks the code) */
static int is_gta(const struct kinfo_proc *ki, void *pid) {
    char tid[16];
    if (strncmp(ki->ki_comm, "eboot.bin", 9) || title_of(ki->ki_pid, tid) || strcmp(tid,"PPSA38500")) return 0;
    *(pid_t *)pid = ki->ki_pid; g_gta_start = ki->ki_start; memcpy(g_gta_title, tid, 10);
    return 1;
}
pid_t find_gta(void) {
    pid_t found = -1;
    proc_each(is_gta, &found);
    return found;
}
/* The game's age, from when its process started: now_ms() time of the start in g_gta_t0. A game this payload waited
   for was found within 20 ms of its start; one already running when the payload started is dated by the kernel
   (ki_start), so a payload loaded in the first seconds of a launch is not taken for a late one. */
static int64_t g_gta_t0;
int g_found_running;  /* the game was already running when this payload started (late load or restart) */
int64_t gta_age_ms(void) { return now_ms() - g_gta_t0; }
static void gta_dated(pid_t pid, int running) {
    static pid_t last; static struct timeval start;
    if (pid == last && start.tv_sec && start.tv_sec == g_gta_start.tv_sec && start.tv_usec == g_gta_start.tv_usec) return;   /* run_game left it for a moment: its age goes on. Without a start time it could be another game with that pid */
    last = pid; start = g_gta_start;
    g_found_running = running;
    g_gta_t0 = now_ms();
    if (!running) return;
    struct timeval now; gettimeofday(&now, NULL);
    int64_t age = g_gta_start.tv_sec ? (int64_t)(now.tv_sec - g_gta_start.tv_sec) * 1000 + (now.tv_usec - g_gta_start.tv_usec) / 1000 : -1;
    if (age < 0) { g_gta_t0 -= 3600000; lg("GTA VI was already running (start time not readable: taken as long running)"); return; }
    g_gta_t0 -= age;
    lg("GTA VI was already running, for %lld ms", (long long)age);
}
