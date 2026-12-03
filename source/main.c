#include <psp2/ctrl.h>
#include <psp2/appmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>

#define CONFIG_PATH "ux0:data/livelaunch.txt"
#define MAX_ENTRIES 16
#define TITLEID_LEN 9
#define URI_PREFIX "psgm:play?titleid="

/* Written to CONFIG_PATH when the file does not exist */
static const char DEFAULT_CONFIG[] =
    "# LiveLaunch - works only on the LiveArea\n"
    "#\n"
    "# Format:  BUTTONS=TITLEID   (one game per line)\n"
    "# Buttons: L R UP DOWN LEFT RIGHT\n"
    "#          CROSS CIRCLE SQUARE TRIANGLE START SELECT\n"
    "# Rules:   2+ buttons, 9-character Title ID\n"
    "# Example: L+R+TRIANGLE=ABCD12345\n"
    "# Changes apply on save, no reboot needed.\n"
    "\n"
    "L+R+START=GTASA0000\n";

/* The physical L and R are reported as L1/R1 by the SceCtrl "2" functions */
static const struct { const char *name; unsigned int mask; } BUTTONS[] = {
    {"L", SCE_CTRL_L1},           {"R", SCE_CTRL_R1},
    {"UP", SCE_CTRL_UP},          {"DOWN", SCE_CTRL_DOWN},
    {"LEFT", SCE_CTRL_LEFT},      {"RIGHT", SCE_CTRL_RIGHT},
    {"CROSS", SCE_CTRL_CROSS},    {"CIRCLE", SCE_CTRL_CIRCLE},
    {"SQUARE", SCE_CTRL_SQUARE},  {"TRIANGLE", SCE_CTRL_TRIANGLE},
    {"START", SCE_CTRL_START},    {"SELECT", SCE_CTRL_SELECT},
};
#define BUTTON_COUNT (sizeof(BUTTONS) / sizeof(BUTTONS[0]))

typedef struct {
    unsigned int combo;
    char uri[sizeof(URI_PREFIX) + TITLEID_LEN];
} Entry;

static Entry g_entries[MAX_ENTRIES];
static int g_entry_count = 0;
static unsigned int g_all_buttons = 0;
static char g_file[4096];
static SceUID g_thread_id = -1;
static volatile int g_running = 1;

static char upper(char c) {
    return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

static unsigned int button_mask(const char *s, int len) {
    for (unsigned int i = 0; i < BUTTON_COUNT; i++) {
        int j = 0;
        while (j < len && BUTTONS[i].name[j] == upper(s[j])) j++;
        if (j == len && BUTTONS[i].name[j] == '\0') return BUTTONS[i].mask;
    }
    return 0;
}

/* Parses "BUTTON+BUTTON=TITLEID"; invalid lines are ignored */
static void parse_line(const char *line, int len) {
    char text[128];
    int n = 0;
    for (int i = 0; i < len && line[i] != '#'; i++) {
        if (line[i] == ' ' || line[i] == '\t' || line[i] == '\r') continue;
        if (n >= (int)sizeof(text)) return;
        text[n++] = line[i];
    }

    unsigned int combo = 0;
    int buttons = 0, start = 0, i;
    for (i = 0; i < n; i++) {
        if (text[i] != '+' && text[i] != '=') continue;
        unsigned int mask = button_mask(text + start, i - start);
        if (!mask) return;
        if (!(combo & mask)) buttons++;
        combo |= mask;
        start = i + 1;
        if (text[i] == '=') break;
    }
    if (i >= n || buttons < 2 || n - start != TITLEID_LEN) return;
    if (g_entry_count >= MAX_ENTRIES) return;

    Entry *e = &g_entries[g_entry_count++];
    int pos = 0;
    for (const char *p = URI_PREFIX; *p; p++) e->uri[pos++] = *p;
    for (int k = 0; k < TITLEID_LEN; k++) e->uri[pos++] = upper(text[start + k]);
    e->uri[pos] = '\0';
    e->combo = combo;
}

static void parse_config(const char *data, int size) {
    int start = 0;
    /* Skip the UTF-8 BOM some editors add */
    if (size >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) start = 3;
    for (int i = start; i <= size; i++) {
        if (i == size || data[i] == '\n') {
            parse_line(data + start, i - start);
            start = i + 1;
        }
    }
}

static void load_config(void) {
    g_entry_count = 0;

    SceUID fd = sceIoOpen(CONFIG_PATH, SCE_O_RDONLY, 0);
    if (fd >= 0) {
        int size = sceIoRead(fd, g_file, sizeof(g_file));
        sceIoClose(fd);
        if (size > 0) parse_config(g_file, size);
        return;
    }

    fd = sceIoOpen(CONFIG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_EXCL, 0666);
    if (fd >= 0) {
        sceIoWrite(fd, DEFAULT_CONFIG, sizeof(DEFAULT_CONFIG) - 1);
        sceIoClose(fd);
    }
    parse_config(DEFAULT_CONFIG, sizeof(DEFAULT_CONFIG) - 1);
}

/*
 * Not declared by every VitaSDK version. The status block is 0x80 bytes
 * (vita-headers, SceAppMgrAppStatus) and is_active is the 15th word.
 */
#define STATUS_WORDS 32
#define STATUS_IS_ACTIVE 14
int _sceAppMgrGetStatusByAppId(int app_id, void *status);

/* True only when no application is in the foreground */
static int on_livearea(void) {
    SceInt32 ids[16];
    int count = sceAppMgrGetRunningAppIdListForShell(ids, 16);
    if (count < 0) return 0;

    for (int i = 0; i < count && i < 16; i++) {
        unsigned int status[STATUS_WORDS];
        if (_sceAppMgrGetStatusByAppId(ids[i], status) < 0) return 0;
        if (status[STATUS_IS_ACTIVE]) return 0;
    }
    return 1;
}

static int launcher_thread(SceSize args, void *argp) {
    unsigned int previous = 0;

    for (unsigned int i = 0; i < BUTTON_COUNT; i++) g_all_buttons |= BUTTONS[i].mask;
    load_config(); /* Creates the file on first run */

    while (g_running) {
        SceCtrlData pad;
        if (sceCtrlPeekBufferPositive2(0, &pad, 1) > 0) {
            /* Exact match, so L+SQUARE and L+R+SQUARE stay different */
            unsigned int pressed = pad.buttons & g_all_buttons;
            if (pressed != previous) {
                previous = pressed;
                /* Two or more buttons on the LiveArea: reread the file, then match */
                if ((pressed & (pressed - 1)) && on_livearea()) {
                    load_config();
                    for (int i = 0; i < g_entry_count; i++) {
                        if (pressed == g_entries[i].combo) {
                            /* After a successful launch, ignore input while the app opens */
                            if (sceAppMgrLaunchAppByUri(0xFFFFF, g_entries[i].uri) >= 0) {
                                sceKernelDelayThread(5 * 1000 * 1000);
                            }
                            break;
                        }
                    }
                }
            }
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
