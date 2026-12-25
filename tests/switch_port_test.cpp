// The Switch code paths of the platform layer (upstream/port built with
// -D__SWITCH__) on a PC, without game data: threads, the pad's buttons and
// the keys they add, text with the fallback system font (a Noto CJK font
// stands in for the console's) and with font files beside the data, the
// single data/save folder, MessageBoxA capture and the 720p SDL surface.
// Usage: switch_port_test WORK_DIR (deleted and recreated).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <atomic>
#include <string>
#include <vector>

#include <SDL.h>

#include <dinput.h>
#include <mmsystem.h>
#include <process.h>
#include <windows.h>

#include "port_input.h"
#include "port_platform.h"
#include "port_vfs.h"
#include "switch_platform.h"

// src/Supervisor.cpp's, with the Switch default (pause on +).
short g_pad_mapping[10] = {0, 1, 2, 4, -1, -1, -1, -1, -1, 3};

// The DirectInput ids the game defines (SupervisorSetup.cpp).
#define DINPUT_ID(name, a) \
    extern "C" const GUID name = {a, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
DINPUT_ID(GUID_XAxis, 0xa36d02e0)
DINPUT_ID(GUID_YAxis, 0xa36d02e1)
DINPUT_ID(GUID_ZAxis, 0xa36d02e2)
DINPUT_ID(GUID_RxAxis, 0xa36d02f4)
DINPUT_ID(GUID_RyAxis, 0xa36d02f5)
DINPUT_ID(GUID_RzAxis, 0xa36d02e3)
DINPUT_ID(GUID_Slider, 0xa36d02e4)
DINPUT_ID(GUID_POV, 0xa36d02f2)
extern "C" const GUID GUID_Key = {0x55728220, 0xd33c, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
extern "C" const GUID GUID_SysKeyboard = {0x6f1d2b61, 0xd5a0, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
extern "C" const GUID IID_IDirectInput8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};

static const char *const FONT_FILE = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc";

// Stand-ins for src/switch_system.cpp.
bool switch_shared_font(const void **data, size_t *size)
{
    static std::vector<char> font;
    if (font.empty())
    {
        FILE *f = fopen(FONT_FILE, "rb");
        if (f == NULL)
        {
            return false;
        }
        fseek(f, 0, SEEK_END);
        font.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        if (fread(font.data(), 1, font.size(), f) != font.size())
        {
            font.clear();
        }
        fclose(f);
    }
    *data = font.data();
    *size = font.size();
    return !font.empty();
}

static int g_failures;
static int g_checks;

#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        g_checks++;                                                          \
        if (!(cond))                                                         \
        {                                                                    \
            g_failures++;                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

// ---------------------------------------------------------------------------
// Threads

static std::atomic<int> g_runs;

static DWORD WINAPI deep_stack_thread(void *arg)
{
    volatile char buffer[1536 * 1024]; // newlib's default stack is 128 KiB
    for (size_t i = 0; i < sizeof(buffer); i += 4096)
    {
        buffer[i] = 1;
    }
    g_runs++;
    return (DWORD)(uintptr_t)arg + buffer[0];
}

static void self_closing_thread(void *)
{
    g_runs++;
}

static void test_threads()
{
    for (int i = 0; i < 100; i++)
    {
        HANDLE thread = CreateThread(NULL, 0, deep_stack_thread, (void *)(uintptr_t)i, 0, NULL);
        CHECK(thread != NULL);
        DWORD code = 0;
        CHECK(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
        CHECK(GetExitCodeThread(thread, &code) && code == (DWORD)i + 1);
        CHECK(CloseHandle(thread));
    }
    HANDLE threads[4];
    for (int i = 0; i < 4; i++)
    {
        threads[i] = CreateThread(NULL, 0, deep_stack_thread, NULL, 0, NULL);
    }
    CHECK(WaitForMultipleObjects(4, threads, TRUE, 5000) == WAIT_OBJECT_0);
    for (HANDLE thread : threads)
    {
        CloseHandle(thread);
    }
    CHECK(_beginthread(self_closing_thread, 0, NULL) != (uintptr_t)-1);
    // A handle closed while its thread runs: still joined at exit.
    CloseHandle(CreateThread(NULL, 0, deep_stack_thread, NULL, 0, NULL));
    CHECK(port_join_threads());
    CHECK(g_runs == 106);
}

// ---------------------------------------------------------------------------
// The pad

static SDL_Joystick *g_virtual;

// The pad as the game reads it (winmm), and the keys (DirectInput codes).
static void read_input(DWORD *buttons, BYTE *keys)
{
    SDL_GameControllerUpdate();
    JOYINFOEX info;
    memset(&info, 0, sizeof(info));
    info.dwSize = sizeof(info);
    info.dwFlags = JOY_RETURNALL;
    CHECK(joyGetPosEx(JOYSTICKID1, &info) == JOYERR_NOERROR);
    *buttons = info.dwButtons;
    port_input_get_dik_state(keys);
}

static void expect(int sdl_button, int pad_button, int dik)
{
    SDL_JoystickSetVirtualButton(g_virtual, sdl_button, 1);
    DWORD buttons;
    BYTE keys[256];
    read_input(&buttons, keys);
    CHECK(buttons == (1u << pad_button));
    static const int added[] = {DIK_LCONTROL, DIK_ESCAPE, DIK_RETURN, DIK_R, DIK_P};
    for (int key : added)
    {
        CHECK((keys[key] != 0) == (key == dik));
    }
    SDL_JoystickSetVirtualButton(g_virtual, sdl_button, 0);
}

static void test_pad()
{
    CHECK(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0);
    int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                          SDL_CONTROLLER_BUTTON_MAX, 0);
    CHECK(index >= 0);
    g_virtual = SDL_JoystickOpen(index);
    CHECK(g_virtual != NULL);
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);

    // SDL's A is the bottom button (Switch B), B the right one (Switch A),
    // X the left one (Switch Y) and Y the top one (Switch X).
    expect(SDL_CONTROLLER_BUTTON_A, 0, 0);
    expect(SDL_CONTROLLER_BUTTON_B, 1, 0);
    expect(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 2, 0);
    expect(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 3, DIK_LCONTROL);
    expect(SDL_CONTROLLER_BUTTON_START, 4, DIK_ESCAPE);
    expect(SDL_CONTROLLER_BUTTON_Y, 5, DIK_RETURN);
    expect(SDL_CONTROLLER_BUTTON_X, 6, DIK_R);
    expect(SDL_CONTROLLER_BUTTON_BACK, 7, DIK_P);

    DWORD buttons;
    BYTE keys[256];
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);
    read_input(&buttons, keys);
    CHECK(buttons == 1u << 2 && !keys[DIK_LCONTROL]);
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767);
    read_input(&buttons, keys);
    CHECK(buttons == 1u << 3 && keys[DIK_LCONTROL]);
    CHECK(GetKeyboardState(keys) && keys[VK_CONTROL] == 0x80);
    SDL_JoystickSetVirtualAxis(g_virtual, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    read_input(&buttons, keys);
    CHECK(buttons == 0 && !keys[DIK_LCONTROL]);

    // Key Config: a button given to an action loses its extra key.
    short saved[10];
    memcpy(saved, g_pad_mapping, sizeof(saved));
    g_pad_mapping[9] = 6; // season release on Switch Y
    expect(SDL_CONTROLLER_BUTTON_X, 6, 0);
    g_pad_mapping[0] = 3; // shot on R/ZR
    expect(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 3, 0);
    memcpy(g_pad_mapping, saved, sizeof(saved));

    SDL_JoystickClose(g_virtual);
}

// ---------------------------------------------------------------------------
// Files: the data folder is also the save folder.

static void test_files(const std::string &root)
{
    CHECK(port_vfs_init(root, root));
    HANDLE f = CreateFileA("C:\\AppData\\ShanghaiAlice\\th16\\th16.cfg", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    CHECK(f != INVALID_HANDLE_VALUE && WriteFile(f, "cfg", 3, &written, NULL) && written == 3);
    CloseHandle(f);
    CHECK(access((root + "/th16.cfg").c_str(), F_OK) == 0);
    f = CreateFileA("C:\\th16\\TH16.CFG", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    char buffer[8] = {};
    DWORD read = 0;
    CHECK(f != INVALID_HANDLE_VALUE && ReadFile(f, buffer, sizeof(buffer), &read, NULL) && read == 3 &&
          memcmp(buffer, "cfg", 3) == 0);
    CloseHandle(f);
}

// ---------------------------------------------------------------------------
// Text

struct Canvas
{
    int width, height;
    uint16_t *pixels; // A4R4G4B4; drawing clears the alpha bits
    HBITMAP bitmap;
    HDC dc;
};

static Canvas make_canvas(int width, int height)
{
    struct
    {
        BITMAPINFOHEADER header;
        DWORD masks[4];
    } info;
    memset(&info, 0, sizeof(info));
    info.header.biSize = 108;
    info.header.biWidth = width;
    info.header.biHeight = -height;
    info.header.biPlanes = 1;
    info.header.biBitCount = 16;
    info.header.biCompression = BI_BITFIELDS;
    info.masks[0] = 0x0f00;
    info.masks[1] = 0x00f0;
    info.masks[2] = 0x000f;
    info.masks[3] = 0xf000;
    Canvas c = {width, height, NULL, NULL, NULL};
    void *bits = NULL;
    c.bitmap = CreateDIBSection(NULL, (BITMAPINFO *)&info, 0, &bits, NULL, 0);
    c.pixels = (uint16_t *)bits;
    for (int i = 0; i < width * height; i++)
    {
        c.pixels[i] = 0xf000;
    }
    c.dc = CreateCompatibleDC(NULL);
    SelectObject(c.dc, c.bitmap);
    SetBkMode(c.dc, TRANSPARENT);
    SetTextColor(c.dc, RGB(255, 255, 255));
    return c;
}

#define MS_GOTHIC "\x82l\x82r \x83S\x83V\x83" "b\x83N"

static HFONT make_font(int height, int weight, const char *face)
{
    return CreateFontA(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, PROOF_QUALITY, FF_ROMAN | FIXED_PITCH, face);
}

static std::string sjis(const char *utf8)
{
    std::string out;
    CHECK(port_utf8_to_sjis(utf8, &out));
    return out;
}

static void test_text(const std::string &root)
{
    CHECK(port_sjis_to_utf8("\x93\x8c\x95\xfb Project") == "\xe6\x9d\xb1\xe6\x96\xb9 Project");

    // The system font, laid out in MS Gothic's cells.
    Canvas c = make_canvas(640, 200);
    HFONT font = make_font(24, FW_NORMAL, MS_GOTHIC);
    HGDIOBJ old = SelectObject(c.dc, font);
    SIZE size;
    CHECK(GetTextExtentPoint32A(c.dc, "A\x93\x8c", 3, &size) && size.cx == 36 && size.cy == 24);
    // Every printable ASCII character stays in its half-width cell.
    for (int ch = 0x21; ch < 0x7f; ch++)
    {
        Canvas one = make_canvas(64, 32);
        SelectObject(one.dc, font);
        char text = (char)ch;
        TextOutA(one.dc, 20, 2, &text, 1);
        bool outside = false;
        for (int y = 0; y < 32; y++)
        {
            for (int x = 0; x < 64; x++)
            {
                if ((one.pixels[y * 64 + x] & 0xf000) == 0 && (x < 19 || x > 32))
                {
                    outside = true;
                }
            }
        }
        if (outside)
        {
            fprintf(stderr, "'%c' leaves its cell\n", ch);
        }
        CHECK(!outside);
        DeleteDC(one.dc);
        DeleteObject(one.bitmap);
    }
    const char *lines[] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz",
                           "0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~ WWMM@@ ilil",
                           "東方天空璋　～ Hidden Star in Four Seasons.",
                           "ＭＳ ゴシック　ｱｲｳｴｵ　春夏秋冬の霊夢と魔理沙 Lv.4"};
    int y = 4;
    for (const char *line : lines)
    {
        std::string text = sjis(line);
        CHECK(TextOutA(c.dc, 4, y, text.data(), (int)text.size()));
        y += 26;
    }
    HFONT bold = make_font(32, FW_SEMIBOLD, MS_GOTHIC);
    SelectObject(c.dc, bold);
    std::string text = sjis("Spell Card「季節解放」 1234567890");
    CHECK(TextOutA(c.dc, 4, 120, text.data(), (int)text.size()));
    HFONT small = make_font(15, FW_BOLD, MS_GOTHIC);
    SelectObject(c.dc, small);
    text = sjis("Power 4.00 / Score 123,456,789 霊力");
    CHECK(TextOutA(c.dc, 4, 160, text.data(), (int)text.size()));
    SelectObject(c.dc, old);
    FILE *out = fopen((root + "/text.pgm").c_str(), "wb");
    CHECK(out != NULL);
    if (out != NULL)
    {
        fprintf(out, "P5\n%d %d\n255\n", c.width, c.height);
        for (int i = 0; i < c.width * c.height; i++)
        {
            fputc((c.pixels[i] & 0xf000) == 0 ? (c.pixels[i] & 0xf) * 17 : 0, out);
        }
        fclose(out);
    }

    // Font files beside th16.dat: the game then finds them (the Meiryo probe
    // included).
    auto found = [&c](const char *face) {
        LOGFONTA lf = {};
        lf.lfCharSet = SHIFTJIS_CHARSET;
        strcpy(lf.lfFaceName, face);
        int called = 0;
        EnumFontFamiliesExA(c.dc, &lf,
                            [](const LOGFONTA *, const TEXTMETRICA *, DWORD, LPARAM ref) -> int {
                                *(int *)ref = 1;
                                return 0;
                            },
                            (LPARAM)&called, 0);
        return called != 0;
    };
    const char *meiryo = "\x83\x81\x83" "C\x83\x8a\x83I";
    CHECK(!found(MS_GOTHIC) && !found(meiryo));
    CHECK(symlink(FONT_FILE, (root + "/msgothic.ttc").c_str()) == 0);
    CHECK(symlink(FONT_FILE, (root + "/meiryo.ttc").c_str()) == 0);
    CHECK(found(MS_GOTHIC) && found(meiryo));
    DeleteObject(font);
    DeleteObject(bold);
    DeleteObject(small);
}

// ---------------------------------------------------------------------------
// The window and the message box

static void test_window()
{
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.lpszClassName = "test";
    CHECK(RegisterClassA(&wc) != 0);
    HWND hwnd = CreateWindowExA(0, "test", "test", WS_OVERLAPPEDWINDOW, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    CHECK(hwnd != NULL);
    SDL_Window *window = port_sdl_window(hwnd);
    CHECK(window != NULL);
    if (window != NULL)
    {
        CHECK((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0);
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        CHECK(w == 1280 && h == 720);
    }
    CHECK(DestroyWindow(hwnd));

    CHECK(port_message_box_text().empty());
    CHECK(MessageBoxA(NULL, "\x83G\x83\x89\x81[\r\n", "th16", MB_ICONHAND) == IDOK);
    CHECK(port_message_box_text() == "\xe3\x82\xa8\xe3\x83\xa9\xe3\x83\xbc\n");
}

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        fprintf(stderr, "usage: %s WORK_DIR\n", argv[0]);
        return 2;
    }
    std::string root = argv[1];
    if (system(("rm -rf '" + root + "' && mkdir -p '" + root + "'").c_str()) != 0)
    {
        return 2;
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    CHECK(SDL_Init(SDL_INIT_EVENTS | SDL_INIT_VIDEO) == 0);
    test_threads();
    test_files(root);
    test_pad();
    test_text(root);
    test_window();
    SDL_Quit();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures != 0;
}
