#include "JonakiApplication.h"
#include "../core/Logger.h"
#include "core/Constants.h"
#include "core/Version.h"
#include <iostream>
#include <string_view>

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--version" || arg == "-v") {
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
