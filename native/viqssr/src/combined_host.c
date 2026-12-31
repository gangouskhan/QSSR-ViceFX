/* A worker in the QSSR host, never a second payload or second menu owner. */
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include "combined_host.h"

extern int vicefx_native_session(void);
extern int64_t now_ms(void);
extern void lg(const char *fmt,...);
static struct {
    pid_t pid;
    int armed,idle,rearm,initial,menu,backend;
    unsigned pool_mib;
    int64_t start_us,launch_ms;
    char title[16];
} session={.pid=-1,.idle=1};
#define GET(field) __atomic_load_n(&session.field,__ATOMIC_ACQUIRE)
#define SET(field,value) __atomic_store_n(&session.field,(value),__ATOMIC_RELEASE)

/* Do not call QSSR's find_gta here: it updates the main thread's identity.
 * Compare both PID and process start time before returning the published PID. */
pid_t vfx_native_find_game(void) {
    pid_t pid=GET(pid);
    if(pid<=0)return -1;
    int mib[4]={CTL_KERN,KERN_PROC,KERN_PROC_PID,pid};
    unsigned char bytes[8192];size_t length=sizeof bytes;
    if(sysctl(mib,4,bytes,&length,NULL,0)||length<sizeof(struct kinfo_proc))return -1;
    const struct kinfo_proc *ki=(const struct kinfo_proc *)(void *)bytes;
    int64_t start=(int64_t)ki->ki_start.tv_sec*1000000+ki->ki_start.tv_usec;
    return ki->ki_pid==pid&&start==session.start_us&&GET(pid)==pid ? pid : -1;
}
const char *vfx_native_title(void) {return session.title;}
int64_t vfx_native_game_age_ms(void) {return GET(pid)>0 ? now_ms()-session.launch_ms : -1;}
int vfx_native_qssr_present(void) {return 1;} /* the renderer is in this host */
unsigned vfx_combined_pool(pid_t pid) {return GET(pid)==pid ? session.pool_mib : 0;}
void vfx_combined_accept(pid_t pid,const char *title,int64_t start_us,int64_t launch_ms,unsigned pool_mib) {
    /* Called once, only after every startup route and pool site read back OK. */
    session.start_us=start_us;session.launch_ms=launch_ms;session.pool_mib=pool_mib;
    snprintf(session.title,sizeof session.title,"%s",title);
    SET(initial,0);SET(menu,0);SET(backend,0);
    SET(pid,pid);
    lg("Combined: renderer and %u MiB game pool committed; releasing framegen worker",pool_mib);
}
void vfx_native_backend_result(pid_t pid,int result) {
    if(GET(pid)!=pid)return;
    int state=result==0||result==5 ? 1 : -1;
    SET(backend,state);
    if(state<0&&!GET(initial))SET(initial,-1);
}
int vfx_native_backend_status(pid_t pid) {return GET(pid)==pid ? GET(backend) : -1;}
void vfx_combined_hooks_ready(pid_t pid) {
    if(GET(pid)==pid) {
        SET(initial,1);
        lg("Combined: framegen launch/counter hooks ready; native-menu phase released");
    }
}
int vfx_combined_hooks_status(pid_t pid) {return GET(pid)==pid ? GET(initial) : -1;}
void vfx_combined_menu_finished(pid_t pid,int result) {
    if(GET(pid)!=pid)return;
    SET(menu,result>0?1:-1);
    lg("Combined: single-owner menu phase %s; framegen may proceed",result>0?"complete":"ended without complete menus");
}
int vfx_combined_wait_menu(pid_t pid) {
    int64_t deadline=now_ms()+180000;
    while(GET(pid)==pid&&!GET(menu)&&now_ms()<deadline) {
        if(vfx_native_find_game()!=pid)return 0;
        usleep(10000);
    }
    if(GET(pid)!=pid||!GET(menu)) {
        lg("Combined: menu phase did not finish; framegen module load refused");
        return 0;
    }
    return 1; /* A failed menu must not disable an otherwise valid FG backend. */
}
void vfx_combined_armed(void) {SET(armed,1);}
static void *worker(void *unused) {
    (void)unused;
    for(;;) {
        while(!GET(rearm))usleep(10000);
        SET(rearm,0);SET(idle,0);
        int result=vicefx_native_session();
        pid_t pid=GET(pid);
        if(pid>0&&!GET(backend))vfx_native_backend_result(pid,4);
        lg("Combined: framegen session returned %d",result);
        while(pid>0&&vfx_native_find_game()==pid)usleep(100000);
        SET(armed,0);SET(idle,1);
    }
    return NULL;
}
int vfx_combined_start(void) {
    pthread_attr_t attr;pthread_t thread;
    int result=pthread_attr_init(&attr);
    if(result)return result;
    result=pthread_attr_setstacksize(&attr,1024u*1024u);
    if(!result)result=pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    if(!result)result=pthread_create(&thread,&attr,worker,NULL);
    pthread_attr_destroy(&attr);
    return result;
}
int vfx_combined_arm(void) {
    /* Main calls this initially and after a published game has closed. */
    if(GET(armed))return 1;
    while(!GET(idle))usleep(10000);
    SET(armed,0);SET(idle,0);SET(rearm,1);
    while(!GET(armed)) {
        if(GET(idle))return 0;
        usleep(10000);
    }
    return 1;
}
void vfx_combined_end(pid_t pid) {
    if(GET(pid)!=pid)return; /* The rejected launch never reached the worker. */
    SET(pid,-1);
    while(!GET(idle))usleep(10000);
    session.pool_mib=0;
}
