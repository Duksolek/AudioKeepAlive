//
// Created by david on 9.07.2026.
//

#include "Logger.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <filesystem>

Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}

void Logger::init() {
    std::lock_guard<std::mutex> lock(logMutex);
    try {
        std::string homeDir = std::getenv("HOME") ? std::getenv("HOME") : ".";
        std::filesystem::path logDir = std::filesystem::path(homeDir) / ".local" / "share" / "AudioKeepAlive";
        std::filesystem::create_directories(logDir);

        logFile.open(logDir / "log.txt", std::ios::out | std::ios::app);
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize logger: " << e.what() << std::endl;
    }
}

Logger::~Logger() {
    if (logFile.is_open()) {
        logFile.close();
    }
}

std::string Logger::getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

void Logger::log(const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    std::string formatted = "[" + getTimestamp() + "] " + message;

    // Wypisuj na konsolę (dla journald / systemd) oraz do pliku
    std::cout << formatted << std::endl;
    if (logFile.is_open()) {
        logFile << formatted << std::endl;
    }
}