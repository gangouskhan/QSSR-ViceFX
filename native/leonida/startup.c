/* Native Settings host. Discovery and code-read checks follow Leonida EE 3.4.0.
 * No Leonida feature groups, player, updater or configuration are linked. */
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>
#include "game_build.h"
#include "phys_mem.h"
#include "proc_list.h"
#include "native_host.h"
#include "native_log.h"
#include "host_io.h"

int vicefx_native_session(void);
static struct timeval g_gta_start;
static int64_t game_seen_ms;
static char g_gta_title[16];
static volatile pid_t verified_pid,backend_pid;
static volatile int backend_result;
static FILE *log_file;
int64_t now_ms(void) {
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
void lg(const char *fmt,...) {
    char text[1024];va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    klog_printf("[ViceFX Native] %s\n",text);
    if(log_file) { fprintf(log_file,"%lld %s\n",(long long)now_ms(),text);fflush(log_file); }
}
void lg_step(const char *what) { lg("%s",what);if(log_file)fsync(fileno(log_file)); }
int sceKernelSendNotificationRequest(int,void *,size_t,int);
void notify(const char *fmt,...) {
    struct { char padding[45],message[3075]; } note={0};
    strcpy(note.message,"ViceFX Native: ");
    va_list ap;va_start(ap,fmt);vsnprintf(note.message+strlen(note.message),sizeof note.message-strlen(note.message),fmt,ap);va_end(ap);
    lg("NOTE %s",note.message);sceKernelSendNotificationRequest(0,&note,sizeof note,0);
}
struct game_match {pid_t pid;struct timeval start;char title[16];};
static int is_gta(const struct kinfo_proc *ki,void *arg) {
    char title[16];
    if(strncmp(ki->ki_comm,"eboot.bin",9)||title_of(ki->ki_pid,title)||!game_title_known(title)||strcmp(title,"PPSA38500"))return 0;
    struct game_match *found=arg;
    found->pid=ki->ki_pid;found->start=ki->ki_start;memcpy(found->title,title,10);return 1;
}
static pid_t find_gta(void) { struct game_match found={0};proc_each(is_gta,&found);return found.pid>0?found.pid:-1; }
const char *vfx_native_title(void) { return g_gta_title; }
pid_t vfx_native_find_game(void) {
    pid_t pid=__atomic_load_n(&verified_pid,__ATOMIC_ACQUIRE);
    return pid>0 && find_gta()==pid ? pid : -1;
}
void vfx_native_backend_result(pid_t pid,int result) {
    __atomic_store_n(&backend_result,result==0||result==5?1:-1,__ATOMIC_RELEASE);
    __atomic_store_n(&backend_pid,pid,__ATOMIC_RELEASE);
}
int vfx_native_backend_status(pid_t pid) {
    return __atomic_load_n(&backend_pid,__ATOMIC_ACQUIRE)==pid ? __atomic_load_n(&backend_result,__ATOMIC_ACQUIRE) : 0;
}
int vfx_native_qssr_present(void) {
    int fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0)return -1;
    struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(47992);
    int rc=bind(fd,(struct sockaddr *)&a,sizeof a),occupied=errno==EADDRINUSE;close(fd);
    return rc==0?0:occupied?1:-1;
}
int64_t vfx_native_game_age_ms(void) {
    /* This host waits for a fresh launch and polls every 20 ms, as QSSR does.
     * Keep its age monotonic through console wall-clock adjustments. */
    int64_t start=__atomic_load_n(&game_seen_ms,__ATOMIC_ACQUIRE);
    return start?now_ms()-start:-1;
}
#define VERSION "3.4.0-compatible ViceFX Native"
#include "identify.h" /* Preserve the upstream refusal of unreadable/unknown executables. */
static void *settings_host(void *unused) {
    (void)unused;
    int64_t next_watch=0;
    for(;;) {
        struct game_match found={0};proc_each(is_gta,&found);pid_t pid=found.pid;
        if(pid<=0) {
            if(now_ms()>=next_watch) {lg("r4 native watcher: waiting for GTA VI");next_watch=now_ms()+10000;}
            usleep(20000);continue;
        }
        g_gta_start=found.start;memcpy(g_gta_title,found.title,sizeof g_gta_title);
        __atomic_store_n(&game_seen_ms,now_ms(),__ATOMIC_RELEASE);
        uint64_t base=0;
        const struct game_core *core=identify_game(pid,&base);
        if(core) {
            __atomic_store_n(&verified_pid,pid,__ATOMIC_RELEASE);
            lg("Verified %s at %#llx; native menu and ViceFX backend start independently",core->version,(unsigned long long)base);
            core->run(pid,base,g_cr3);
        }
        while(find_gta()==pid)usleep(100000);
        __atomic_store_n(&verified_pid,-1,__ATOMIC_RELEASE);
        __atomic_store_n(&backend_pid,-1,__ATOMIC_RELEASE);
        lg("Game closed; waiting for the next launch");
    }
    return NULL;
}
int main(void) {
    int io_result=vfx_host_io_start();
    if(io_result) {notify("r4 memory-access coordination could not start (%d). Host startup refused.",io_result);return 4;}
    int lock=socket(AF_INET,SOCK_DGRAM,0);
    struct sockaddr_in addr={0};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(47991);
    if(lock<0) {notify("r4 could not create its host lock (errno %d). This copy did not start.",errno);return 1;}
    if(bind(lock,(struct sockaddr *)&addr,sizeof addr)) {
        int error=errno;close(lock);
        if(error==EADDRINUSE)notify("Another Leonida-compatible host is already running. This r4 copy did not start. Restart PS5 before replacing a running host.");
        else notify("r4 could not open its host lock (errno %d). This copy did not start.",error);
        return 1;
    }
    syscall(SYS_thr_set_name,-1,"vicefx-native.elf");
    mkdir("/data/viceFx",0777);mkdir("/data/viceFx/native",0777);
    log_file=fopen("/data/viceFx/native/payload.log","a");
    notify("r4 loaded. Settings will contain only framegen, Windy Natural and Trainer cheats. Start GTA VI.");
    lg("r4 host memory access is serialized across the menu and framegen controllers");
    pid_t running=find_gta();
    if(running>0) {
        notify("Close GTA VI first. Waiting for a fresh launch for framegen's startup registration.");
        while(find_gta()==running)usleep(100000);
    }
    pthread_t thread;pthread_attr_t attr;
    int rc=pthread_attr_init(&attr);
    if(rc) {notify("r4 Settings thread attributes failed (%d). This host cannot run.",rc);return 2;}
    rc=pthread_attr_setstacksize(&attr,1024u*1024u);
    if(rc) {pthread_attr_destroy(&attr);notify("r4 Settings thread stack setup failed (%d).",rc);return 2;}
    rc=pthread_create(&thread,&attr,settings_host,NULL);pthread_attr_destroy(&attr);
    if(rc) {notify("r4 Settings thread did not start (%d).",rc);return 3;}
    for(;;) {
        int result=vicefx_native_session();
        lg("ViceFX session returned %d",result);
        pid_t pid=find_gta();
        if(pid>0&&!vfx_native_backend_status(pid))vfx_native_backend_result(pid,4);
        while(pid>0 && find_gta()==pid)usleep(100000);
        usleep(500000);
    }
}
