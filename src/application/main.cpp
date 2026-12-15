#include "JonakiApplication.h"
#include "../core/Logger.h"
#include "core/Constants.h"
#include "core/Version.h"
#include <iostream>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#endif

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--version" || arg == "-v" || arg == "--help" || arg == "-h") {
#ifdef _WIN32
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            if ((hOut == nullptr || hOut == INVALID_HANDLE_VALUE || GetFileType(hOut) == FILE_TYPE_UNKNOWN) &&
                AttachConsole(ATTACH_PARENT_PROCESS)) {
                std::freopen("CONOUT$", "w", stdout);
                std::freopen("CONOUT$", "w", stderr);
            }
#endif
            if (arg == "--help" || arg == "-h") {
                std::cout << "JonakiPlayer " << Jonaki::APP_VERSION << " (" << Jonaki::GIT_COMMIT << ")\n"
                          << "Usage: JonakiPlayer [media_or_playlist ...] [options]\n"
                          << "Options:\n"
                          << "  -v, --version       Print version and exit\n"
                          << "  -h, --help          Show this help message and exit\n"
                          << "  --new-instance,/new Launch a separate window instance\n"
                          << "  /current            Forward to existing instance\n"
                          << "  /add                Enqueue media without replacing playlist\n"
                          << "  /insert             Insert media after currently playing item\n"
                          << "  /autoplay           Resume last opened media item\n"
                          << "  /sort               Sort queued media by name\n"
                          << "  /randomize          Shuffle queued media before adding\n"
                          << "  /clipboard          Open/enqueue path or URL from clipboard\n"
                          << "  /filedlg            Show Open File dialog on startup\n"
                          << "  /folderdlg          Show Open Folder dialog on startup\n"
                          << "  /urldlg             Show Open URL dialog on startup\n"
                          << "  /simple             Open File Navigator on startup\n"
                          << "  /cap                Capture frame after media playback starts\n"
                          << "  config=<name>       Load named profile INI from config directory\n"
                          << "  /sub=<path>         Load external subtitle file\n"
                          << "  /aud=<path>         Load external audio file\n"
                          << "  /seek=<time>        Seek to seconds or hh:mm:ss on start\n"
                          << "  /user_agent=<ua>    HTTP User-Agent string\n"
                          << "  /referer=<ref>      HTTP Referer string\n"
                          << "  /headers=<hdrs>     Additional HTTP headers\n"
                          << "  /title=<title>      Override display window title\n"
                          << "  /volume=<0-200>     Set initial audio volume\n"
                          << "  -                   Play media stream from stdin pipe\n"
                          << "  --hwdec <profile>   Set hardware decoding profile\n"
                          << "  --start-muted       Mute audio on startup\n"
                          << "  --loop              Loop current media\n"
                          << "  --capture <png>     Capture window screenshot and exit\n"
                          << "  --exit-after <sec>  Exit automatically after N seconds" << std::endl;
                return 0;
            }
            std::cout << "JonakiPlayer " << Jonaki::APP_VERSION << " (" << Jonaki::GIT_COMMIT << ")" << std::endl;
            return 0;
        }
    }

    try {
        Jonaki::JonakiApplication app(argc, argv);
        int exitCode = 0;
        if (!app.init(&exitCode)) {
            if (exitCode != 0) {
                Jonaki::Logger::error("Application initialization failed.");
            }
            return exitCode;
        }
        return app.exec();
    } catch (const std::exception& e) {
        Jonaki::Logger::error(std::string("Unhandled exception: ") + e.what());
        return 1;
    } catch (...) {
        Jonaki::Logger::error("Unknown fatal error encountered.");
        return 1;
    }
}
