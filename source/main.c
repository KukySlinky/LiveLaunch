#include <psp2/ctrl.h>
#include <psp2/appmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>
#include <taihen.h>

#define NID_SCE_CTRL_PEEK_BUFFER_POSITIVE2 0x15F81E8C
#define TARGET_TITLEID "SENSME001"

static const char *TARGET_URI = "psgm:play?titleid=" TARGET_TITLEID;

static SceUID         g_hook_id       = -1;
static tai_hook_ref_t g_hook_ref;
static SceUID         g_thread_id     = -1;
static int            g_combo_prev    = 0;
static volatile int   g_launch_req    = 0;
static volatile int   g_running       = 1;

int hook_sceCtrlPeekBufferPositive2(int port, SceCtrlData *pad, int count) {
    int ret = TAI_CONTINUE(int, g_hook_ref, port, pad, count);
    if (port == 0 && pad != NULL) {
        int combo = (pad->buttons & SCE_CTRL_L) && (pad->buttons & SCE_CTRL_R) && (pad->buttons & SCE_CTRL_TRIANGLE);
        if (combo && !g_combo_prev) {
            g_launch_req = 1;
        }
        g_combo_prev = combo;
    }
    return ret;
}

int launcher_thread(SceSize args, void *argp) {
    while (g_running) {
        if (g_launch_req) {
            g_launch_req = 0;
            sceAppMgrLaunchAppByUri(0x20000, TARGET_URI);
            sceKernelDelayThread(2 * 1000 * 1000);
        }
        sceKernelDelayThread(50 * 1000);
    }
    return 0;
}

void _start() __attribute__((weak, alias("module_start")));

int module_start(SceSize argc, const void *args) {
    g_hook_id = taiHookFunctionImport(&g_hook_ref, "SceCtrl", NID_SCE_CTRL_PEEK_BUFFER_POSITIVE2, (const void *)hook_sceCtrlPeekBufferPositive2);
    if (g_hook_id < 0) return SCE_KERNEL_START_FAILED;

    g_thread_id = sceKernelCreateThread("sensme_hotkey_thread", launcher_thread, 0x10000100, 0x4000, 0, 0, NULL);
    if (g_thread_id >= 0) sceKernelStartThread(g_thread_id, 0, NULL);
    return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize argc, const void *args) {
    g_running = 0;
    sceKernelDelayThread(100 * 1000);
    if (g_hook_id >= 0) {
        taiHookRelease(g_hook_id, g_hook_ref);
        g_hook_id = -1;
    }
    return SCE_KERNEL_STOP_SUCCESS;
}
