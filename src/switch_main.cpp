// main() of the Switch build, in place of upstream's port/src/main.cpp: finds
// the game data on the SD card, logs to a file beside it and runs the game's
// WinMain. Settings, scores, replays and snapshots are kept beside the data.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>
#include <string>
#include <vector>

#include <SDL.h>

#include <windows.h>

#include "port_platform.h"
#include "port_vfs.h"
#include "switch_platform.h"

namespace
{

const char LOG_NAME[] = "th16-switch.log";

bool is_file(const std::string &path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// The folder of the program: hbmenu passes its path, as in
// "sdmc:/switch/touhou/touhou16/touhou16.nro".
std::string program_dir(int argc, char **argv)
{
    if (argc < 1 || argv[0] == NULL)
    {
        return "";
    }
    std::string path = argv[0];
    if (path.compare(0, 5, "sdmc:") == 0)
    {
        path.erase(0, 5);
    }
    size_t slash = path.rfind('/');
    if (path.empty() || path[0] != '/' || slash == 0 || slash == std::string::npos)
    {
        return "";
    }
    return path.substr(0, slash);
}

std::vector<std::string> data_dirs(const std::string &own)
{
    std::vector<std::string> dirs;
    if (!own.empty())
    {
        dirs.push_back(own);
    }
    for (const char *root : {"", "/switch", "/touhou", "/switch/touhou", "/games", "/roms"})
    {
        for (const char *name : {"th16", "touhou16"})
        {
            std::string dir = std::string(root) + "/" + name;
            if (std::find(dirs.begin(), dirs.end(), dir) == dirs.end())
            {
                dirs.push_back(dir);
            }
        }
    }
    return dirs;
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> dirs = data_dirs(program_dir(argc, argv));
    auto found = std::find_if(dirs.begin(), dirs.end(),
                              [](const std::string &dir) { return is_file(dir + "/th16.dat"); });
    if (found == dirs.end())
    {
        std::string message = "th16.dat was not found.\n\n"
                              "Copy th16.dat and thbgm.dat from your own copy of Touhou 16\n"
                              "(version 1.00a) into one of these folders:\n";
        for (const std::string &dir : dirs)
        {
            message += "  sd:" + dir + "\n";
        }
        switch_show_message(message.c_str());
        return 0;
    }
    const std::string dir = *found;

    std::string log = dir + "/" + LOG_NAME;
    if (freopen(log.c_str(), "w", stderr) != NULL)
    {
        setvbuf(stderr, NULL, _IOLBF, BUFSIZ);
    }
    port_log("th16-switch %s release candidate, data in sd:%s", TH16_SWITCH_VERSION, dir.c_str());
    if (!is_file(dir + "/thbgm.dat"))
    {
        port_log("no thbgm.dat: the game has no music");
    }
    if (!port_vfs_init(dir, dir))
    {
        switch_show_message(("Cannot use sd:" + dir + ".").c_str());
        return 0;
    }

    // As upstream's main(): DirectInput reads the pad in the background.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    if (SDL_Init(SDL_INIT_EVENTS | SDL_INIT_VIDEO) != 0)
    {
        std::string error = SDL_GetError();
        port_log("SDL video failed to start: %s", error.c_str());
        SDL_Quit();
        switch_show_message(("The display could not be started:\n" + error).c_str());
        return 0;
    }
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
    {
        port_log("SDL game controllers failed to start: %s", SDL_GetError());
    }
    switch_suspend_on_focus_loss();
    switch_request_handheld_performance();

    char command_line[] = "";
    WinMain(GetModuleHandleA(NULL), NULL, command_line, SW_SHOWNORMAL);

    bool joined = port_join_threads();
    SDL_Quit();
    port_log("exiting%s", joined ? "" : " with a thread still running");

    // Set when the game stopped with an error (its text is Japanese, which
    // the console cannot show).
    if (!port_message_box_text().empty())
    {
        std::string message = "The game stopped with an error.\n\n"
                              "Details are in log.txt and " +
                              std::string(LOG_NAME) + " in sd:" + dir +
                              ".\n\nCheck that th16.dat is the version 1.00a full game's (not the trial's).";
        switch_show_message(message.c_str());
    }
    switch_system_exit();
    fflush(stderr);
    return 0;
}
