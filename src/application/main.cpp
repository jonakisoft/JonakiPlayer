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
        if (arg == "--version" || arg == "-v") {
#ifdef _WIN32
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            if ((hOut == nullptr || hOut == INVALID_HANDLE_VALUE || GetFileType(hOut) == FILE_TYPE_UNKNOWN) &&
                AttachConsole(ATTACH_PARENT_PROCESS)) {
                std::freopen("CONOUT$", "w", stdout);
                std::freopen("CONOUT$", "w", stderr);
            }
#endif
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
