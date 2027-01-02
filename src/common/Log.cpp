/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <cerrno>
#include <cstdio>
#include <ctime>
module etabli.log;

import std;

namespace etabli {

    std::unique_ptr<Log> Log::loggingStreams{nullptr};

    void Log::init(const LoggingConfiguration &loggingConfiguration) {
        if (loggingStreams != nullptr) {
            return;
        }
        loggingStreams = std::make_unique<Log>(loggingConfiguration);
        if (loggingStreams->loggingConfiguration.loggingMode & LOGGING_MODE_FILE) {
#ifdef _WIN32
            loggingStreams->logFile = _wfopen(loggingConfiguration.logFilePath.c_str(), L"w");
#else
            loggingStreams->logFile = fopen(loggingConfiguration.logFilePath.c_str(), "w");
#endif
            if (loggingStreams->logFile == nullptr) {
                if (!loggingConfiguration.allowFileOpenFailure) {
                    const std::error_code error{errno, std::generic_category()};
                    loggingStreams.reset();
                    throw std::filesystem::filesystem_error(
                        "Cannot open log file",
                        loggingConfiguration.logFilePath,
                        error);
                }
                loggingStreams->loggingConfiguration.loggingMode &= ~LOGGING_MODE_FILE;
            }
        }
        log("START OF LOG");
    }

    void Log::shutdown() {
        if (loggingStreams == nullptr) {
            return;
        }
        log("END OF LOG");
        if (loggingStreams->loggingConfiguration.loggingMode & LOGGING_MODE_FILE) {
            fclose(loggingStreams->logFile);
        }
        loggingStreams.reset();
    }

    void Log::setLogCallback(LogCallback callback) {
        if (loggingStreams == nullptr) {
            return;
        }
        std::lock_guard lock{loggingStreams->logCallbackMutex};
        loggingStreams->logCallback = std::move(callback);
    }

    Log::LogCallback Log::getLogCallback() {
        std::lock_guard lock{logCallbackMutex};
        return logCallback;
    }

    std::optional<std::vector<std::string>> Log::readHistory(std::size_t &revision) {
        if (!loggingStreams) {
            return std::nullopt;
        }
        const auto &logger = *loggingStreams;
        const std::lock_guard lock{loggingStreams->streamMutex};
        if (revision == logger.historyRevision) {
            return std::nullopt;
        }
        auto lines = std::vector<std::string>{logger.history.begin(), logger.history.end()};
        revision = logger.historyRevision;
        return lines;
    }

    void Log::appendHistory(const std::string &line) {
        constexpr std::size_t maxBytes = 256 * 1024;
        constexpr std::size_t maxLines = 1000;
        if (line.size() > maxBytes) {
            return;
        }
        history.push_back(line);
        historyBytes += line.size();
        while (history.size() > maxLines || historyBytes > maxBytes) {
            historyBytes -= history.front().size();
            history.pop_front();
        }
        ++historyRevision;
    }

    std::string Log::formatPrefix(const LogLevel level) {
        using namespace std::chrono;
        const auto in_time_t = system_clock::to_time_t(system_clock::now());
        std::tm tm;
#ifdef _WIN32
        localtime_s(&tm, &in_time_t);
#else
        localtime_r(&in_time_t, &tm);
#endif
        std::string item = std::format("{:02}:{:02}:{:02}", tm.tm_hour, tm.tm_min, tm.tm_sec);
        item.append(" ");
        switch (level) {
        case LogLevel::TRACE:
            item.append("TRACE");
            break;
        case LogLevel::DEBUG:
            item.append("DEBUG");
            break;
        case LogLevel::INFO:
            item.append("INFO ");
            break;
        case LogLevel::GAME1:
            item.append("GAME1");
            break;
        case LogLevel::GAME2:
            item.append("GAME2");
            break;
        case LogLevel::GAME3:
            item.append("GAME3");
            break;
        case LogLevel::WARNING:
            item.append("WARN ");
            break;
        case LogLevel::ERROR:
            item.append("ERROR");
            break;
        case LogLevel::CRITICAL:
            item.append("CRIT ");
            break;
        case LogLevel::INTERNAL:
            item.append("=====");
            break;
        }
        item.append(" ");
        return item;
    }

#ifndef DISABLE_LOG

    std::streamsize LogStreamBuf::xsputn(
        const char *s,
        const std::streamsize n) {
        const std::string message(s, n);
        log(message);
        return n;
    }

    std::streambuf::int_type LogStreamBuf::overflow(const int_type c) {
        if (c != EOF) {
            const char ch = static_cast<char>(c);
            log(std::string(1, ch));
        }
        return c;
    }

    LogStream::LogStream(const LogLevel level) : std::ostream{&logStreamBuf} { logStreamBuf.setLevel(level); }

    void LogStreamBuf::log(const std::string &message) {
        auto &config = Log::loggingStreams->loggingConfiguration;
        if (config.loggingMode == LOGGING_MODE_NONE || config.logLevelMin > level) {
            return;
        }
        if (newLine) {
            const auto item = Log::formatPrefix(level);
            if (config.loggingMode & LOGGING_MODE_STDOUT) {
                std::cout << item;
            }
            if (config.loggingMode & LOGGING_MODE_FILE) {
                fwrite(item.c_str(), item.size(), 1, Log::loggingStreams->logFile);
            }
            if (config.loggingMode & (LOGGING_MODE_CALLBACK | LOGGING_MODE_HISTORY)) {
                lineBuffer += item;
            }
        }
        newLine = message == "\n";
        if (config.loggingMode & LOGGING_MODE_STDOUT) {
            std::cout << message;
            if (newLine) {
                std::cout.flush();
            }
        }
        if (config.loggingMode & LOGGING_MODE_FILE) {
            fwrite(message.c_str(), message.size(), 1, Log::loggingStreams->logFile);
            if (newLine) {
                fflush(Log::loggingStreams->logFile);
            }
        }
        if (config.loggingMode & (LOGGING_MODE_CALLBACK | LOGGING_MODE_HISTORY)) {
            if (newLine) {
                if (config.loggingMode & LOGGING_MODE_HISTORY) {
                    Log::loggingStreams->appendHistory(lineBuffer);
                }
                if (config.loggingMode & LOGGING_MODE_CALLBACK) {
                    if (const auto callback = Log::loggingStreams->getLogCallback()) {
                        callback(level, lineBuffer);
                    }
                }
                lineBuffer.clear();
            } else {
                lineBuffer += message;
            }
        }
    }

#endif
}
