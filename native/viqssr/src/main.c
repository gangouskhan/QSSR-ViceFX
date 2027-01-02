/* Standalone VI.QSSR for base PS5. Startup and menu support adapted
 * from Leonida Enhanced Edition 3.3.0 and VI-Patch 1.9.5. */
#include <errno.h>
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
#include "paths.h"
#include "combined_host.h"
#include "../../leonida/host_io.h"
#include "../../compat/firmware.h"
#define OLD_LOGS 2
#define LOCK_PORT 47992
#define LE_LOCK_PORT 47991
static const char g_build[]="QSSR + ViceFX " VI_QSSR_BUILD;
int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
#include "startup.h"
#include "identify.h"

static int claim(int port) {
    int fd=socket(AF_INET,SOCK_DGRAM,0);
    if (fd<0) return -1;
    struct sockaddr_in sa={0};
    sa.sin_family=AF_INET;
    sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    sa.sin_port=htons(port);
    if (!bind(fd,(struct sockaddr *)&sa,sizeof sa)) return fd;
    int occupied=errno==EADDRINUSE;
    close(fd);
    return occupied ? -2 : -1;
}
int le_running(void) {
    /* Both ports are held by this process. No external menu host is used. */
    return 0;
}

void vfx_combined_publish(pid_t pid,unsigned pool_mib) {
    int64_t start=(int64_t)g_gta_start.tv_sec*1000000+g_gta_start.tv_usec;
    vfx_combined_accept(pid,g_gta_title,start,now_ms()-gta_age_ms(),pool_mib);
}

static void run_title(pid_t pid) {
    uint64_t base=0;
    const struct game_core *core=identify_game(pid,&base);
    if (!core) return;
    core->run(pid,base,g_cr3);
}

int main(void) {
    int result=vfx_host_io_start();
    if(result) {notify("Combined host memory coordination failed (%d).",result);return 4;}
    const char *firmware_error=g6_firmware_error();
    if(firmware_error) {
        notify("Cannot start on firmware %#x: %s.",kernel_get_fw_version(),firmware_error);
        return 4;
    }
    int qssr_lock=claim(LOCK_PORT),menu_lock=-1;
    if(qssr_lock>=0)menu_lock=claim(LE_LOCK_PORT);
    if(qssr_lock<0||menu_lock<0) {
        if(qssr_lock>=0)close(qssr_lock);
        notify("Another QSSR or native-menu host is running. Restart PS5 and load only the combined payload.");
        return 1;
    }
    syscall(SYS_thr_set_name,-1,"QSSR+ViceFX.elf");
    mkdir(QS_DATA_DIR,0777);
    log_open();
    lg("Firmware %#x: payload SDK process access verified; QSSR PRX and game checks remain required",kernel_get_fw_version());
    notify(VI_QSSR_BUILD " loaded. Preparing framegen; wait for the ready message.");
    pid_t pid=find_gta();
    if(pid>0) {
        notify("Close GTA VI. This combined payload requires a fresh game launch.");
        while(find_gta()==pid)usleep(100000);
    }
    result=vfx_combined_start();
    if(result) {notify("Framegen worker did not start (%d).",result);return 2;}
    for (;;) {
        if(!vfx_combined_arm()) {notify("Framegen could not arm. See the loader log.");return 3;}
        notify(VI_QSSR_BUILD " ready. Launch GTA VI. Available features are selected for your game version.");
        do {
            pid=find_gta();
            if(pid<=0)usleep(20000);
        } while(pid<=0);
        gta_dated(pid,0);
        run_title(pid);
        while (find_gta()==pid) usleep(100000);
        vfx_combined_end(pid);
        pid=-1;
    }
}
