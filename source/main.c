#include <psp2/ctrl.h>
#include <psp2/appmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>

#define TARGET_TITLEID "GTASA0000"
/* The physical L and R are reported as L1/R1 by the SceCtrl "2" functions */
#define COMBO (SCE_CTRL_L1 | SCE_CTRL_R1 | SCE_CTRL_SQUARE)

static const char *TARGET_URI = "psgm:play?titleid=" TARGET_TITLEID;

static SceUID g_thread_id = -1;
static volatile int g_running = 1;

static int launcher_thread(SceSize args, void *argp) {
    int combo_prev = 0;

    while (g_running) {
        SceCtrlData pad;
        if (sceCtrlPeekBufferPositive2(0, &pad, 1) > 0) {
            int combo = (pad.buttons & COMBO) == COMBO;
            if (combo && !combo_prev) {
                sceAppMgrLaunchAppByUri(0xFFFFF, TARGET_URI);
                sceKernelDelayThread(2 * 1000 * 1000);
            }
            combo_prev = combo;
        }
        sceKernelDelayThread(50 * 1000);
    }
    return 0;
}

void _start() __attribute__((weak, alias("module_start")));

int module_start(SceSize argc, const void *args) {
    g_thread_id = sceKernelCreateThread("livelaunch_thread", launcher_thread, 0x10000100, 0x10000, 0, 0, NULL);
    if (g_thread_id < 0) return SCE_KERNEL_START_FAILED;

    sceKernelStartThread(g_thread_id, 0, NULL);
    return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize argc, const void *args) {
    g_running = 0;
    if (g_thread_id >= 0) {
        sceKernelWaitThreadEnd(g_thread_id, NULL, NULL);
        sceKernelDeleteThread(g_thread_id);
    }
    return SCE_KERNEL_STOP_SUCCESS;
}
