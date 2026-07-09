//
// Created by david on 9.07.2026.
//

#ifndef AUDIOKEEPALIVE_LOGGER_H
#define AUDIOKEEPALIVE_LOGGER_H

#pragma once
#include <string>
#include <fstream>
#include <mutex>

class Logger {
public:
    static Logger& getInstance();
    void init();
    void log(const std::string& message);

private:
    Logger() = default;
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::ofstream logFile;
    std::mutex logMutex;
    std::string getTimestamp();
};


#endif //AUDIOKEEPALIVE_LOGGER_H
