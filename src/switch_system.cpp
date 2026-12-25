// System services of the Switch build (libnx): see switch_platform.h.
#include <stdio.h>

#include <switch.h>

#include "switch_platform.h"

static bool g_pl_initialised;
static bool g_profile_changed;
static u32 g_previous_handheld_profile;
// Official handheld configuration: CPU 1020, GPU 460.8, memory 1331.2 MHz.
// The OS may refuse it or select different clocks based on system state.
static const u32 kHandheldProfile = 0x92220008;

void switch_request_handheld_performance(void)
{
    // libnx only initializes the apm service automatically for applications.
    // Album/applets may not have access; continue without a performance request.
    if (appletGetAppletType() != AppletType_Application)
    {
        fprintf(stderr, "[th16-switch] handheld performance profile: skipped in applet mode\n");
        return;
    }
    Result rc = apmGetPerformanceConfiguration(ApmPerformanceMode_Normal, &g_previous_handheld_profile);
    if (R_FAILED(rc))
    {
        fprintf(stderr, "[th16-switch] cannot read prior handheld profile: 0x%x; leaving unchanged\n", (unsigned)rc);
        return;
    }
    rc = apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, kHandheldProfile);
    if (R_FAILED(rc))
    {
        fprintf(stderr, "[th16-switch] handheld performance profile request failed: 0x%x\n", (unsigned)rc);
        return;
    }
    g_profile_changed = g_previous_handheld_profile != kHandheldProfile;
    fprintf(stderr, "[th16-switch] requested handheld performance profile 0x%08x; previous 0x%08x (request accepted, actual clocks not measured)\n",
            (unsigned)kHandheldProfile, (unsigned)g_previous_handheld_profile);
}

bool switch_shared_font(const void **data, size_t *size)
{
    if (!g_pl_initialised)
    {
        if (R_FAILED(plInitialize(PlServiceType_User)))
        {
            return false;
        }
        g_pl_initialised = true;
    }
    PlFontData font;
    if (R_FAILED(plGetSharedFontByType(&font, PlSharedFontType_Standard)))
    {
        return false;
    }
    *data = font.address; // shared memory, mapped until plExit
    *size = font.size;
    return true;
}

void switch_suspend_on_focus_loss(void)
{
    appletSetFocusHandlingMode(AppletFocusHandlingMode_SuspendHomeSleep);
}

void switch_show_message(const char *text)
{
    consoleInit(NULL);
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    printf("\n%s\n\nPress + to exit.\n", text);
    while (appletMainLoop())
    {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus)
        {
            break;
        }
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

void switch_system_exit(void)
{
    if (g_profile_changed)
    {
        // Do not undo another component's later profile change.
        u32 current = 0;
        Result rc = apmGetPerformanceConfiguration(ApmPerformanceMode_Normal, &current);
        if (R_SUCCEEDED(rc) && current == kHandheldProfile)
        {
            rc = apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, g_previous_handheld_profile);
            fprintf(stderr, "[th16-switch] restore handheld profile: 0x%x\n", (unsigned)rc);
        }
        g_profile_changed = false;
    }
    if (g_pl_initialised)
    {
        plExit();
        g_pl_initialised = false;
    }
}
