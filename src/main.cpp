#include "KeepAlive.h"
#include "Logger.h"
#include <csignal>

KeepAlive* globalKeepAlive = nullptr;

void signalHandler(int signal) {
    if (globalKeepAlive) {
        Logger::getInstance().log("Received termination signal, shutting down gracefully...");
        globalKeepAlive->stop();
    }
}

int main() {
    Logger::getInstance().init();

    KeepAlive app;
    globalKeepAlive = &app;

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    if (!app.init()) {
        Logger::getInstance().log("Critical: Initialization failed.");
        return 1;
    }

    app.run();

    return 0;
}