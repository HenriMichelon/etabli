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
#include <cstdio>
export module etabli.log;

import std;
import etabli.types;

export namespace etabli {

    /**
     * Where to log messages
     */
    enum LoggingMode : uint32 {
        /** Disable logging */
        LOGGING_MODE_NONE = 0,
        /**
         * Log the messages into a file named 'log.txt'
         */
        LOGGING_MODE_FILE = 0x010,
        /**
         * Log the messages to std::cout. WIN32 applications needs to be linked with `-mconsole`
         */
        LOGGING_MODE_STDOUT = 0x100,
        /**
         * Forward each complete log line to the callback registered via Log::setLogCallback().
         */
        LOGGING_MODE_CALLBACK = 0x1000,
        LOGGING_MODE_HISTORY = 0x2000
    };

    /**
     * Log levels
     */
    enum class LogLevel : int32 {
        TRACE = -1,
        DEBUG = 0,
        INFO = 1,
        GAME1 = 2,
        GAME2 = 3,
        GAME3 = 4,
        WARNING = 5,
        ERROR = 6,
        CRITICAL = 7,
        INTERNAL = 100,
    };

    struct LoggingConfiguration {
        //! Where to log a message using Logger
        int loggingMode{LOGGING_MODE_NONE};
        //! Minimum level for the log messages
        LogLevel logLevelMin{LogLevel::INFO};
        std::filesystem::path logFilePath{"log.txt"};
        bool allowFileOpenFailure = false;
    };

#ifndef DISABLE_LOG
    class LogStreamBuf : public std::streambuf {
    public:
        std::streamsize xsputn(
            const char *s,
            std::streamsize n) override;

        int_type overflow(int_type c) override;

        void setLevel(const LogLevel level) { this->level = level; }

    private:
        LogLevel level{LogLevel::ERROR};
        bool newLine{true};
        std::string lineBuffer;
        void log(const std::string &message);
    };

#endif

#ifdef DISABLE_LOG

    constexpr bool ENABLE_LOG = false;

    class LogStream : public std::ostream {
    public:
        LogStream(LogLevel) : std::ostream{nullptr} {}
    };

#else

    /// Indicates at compile-time that logging is enabled.
    constexpr bool ENABLE_LOG = true;

    class LogStream : public std::ostream {
    public:
        LogStream(LogLevel level);

    private:
        LogStreamBuf logStreamBuf;
    };

#endif
    /**
     * Global manager exposing one stream per log level.
     *
     * The effective outputs (stdout/file) are controlled by the logging configuration
     */
    class Log {
    public:
        /**
         * %A log callback
         */
        using LogCallback = std::function<void(LogLevel level, const std::string &line)>;

        static void init(const LoggingConfiguration &loggingConfiguration);

        static void shutdown();

        static std::string formatPrefix(LogLevel level);

        /**
         * Registers the log callback or `nullptr` to unregister.
         */
        static void setLogCallback(LogCallback callback);

        static std::optional<std::vector<std::string>> readHistory(std::size_t &revision);

        /**
         * Compile-time switch indicating whether logging produces output.
         * @return true when logging helpers emit; false when compiled out.
         */
        static consteval bool isLoggingEnabled() { return ENABLE_LOG; }

        /**
         * Internal helper to write to the INTERNAL stream.
         * @param args Elements to write.
         */
        template <typename... Args> static void log(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_internal << ... << args) << std::endl;
            }
        }

        /**
         * Emit a short trace with the calling function name and line.
         * @param location Automatically provided via std::source_location.
         */
        static void trace(const std::source_location &location = std::source_location::current()) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                loggingStreams->_trace << location.function_name() << " line " << location.line() << std::endl;
            }
        }

        /// @name Log helpers per level
        /// @{
        template <typename... Args> static void debug(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_debug << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void info(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_info << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void game1(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_game1 << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void game2(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_game2 << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void game3(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_game3 << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void warning(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_warning << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void error(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_error << ... << args) << std::endl;
            }
        }

        template <typename... Args> static void critical(Args... args) {
            if constexpr (ENABLE_LOG) {
                if (loggingStreams == nullptr) {
                    return;
                }
                const std::lock_guard lock{loggingStreams->streamMutex};
                (loggingStreams->_critical << ... << args) << std::endl;
            }
        }
        /// @}

        Log(const LoggingConfiguration &loggingConfiguration) : loggingConfiguration{loggingConfiguration} {}

    private:
        friend class LogStreamBuf;

        LogStream _trace{LogLevel::TRACE};
        LogStream _internal{LogLevel::INTERNAL};
        LogStream _debug{LogLevel::DEBUG};
        LogStream _info{LogLevel::INFO};
        LogStream _game1{LogLevel::GAME1};
        LogStream _game2{LogLevel::GAME2};
        LogStream _game3{LogLevel::GAME3};
        LogStream _warning{LogLevel::WARNING};
        LogStream _error{LogLevel::ERROR};
        LogStream _critical{LogLevel::CRITICAL};

        std::mutex streamMutex;
        std::deque<std::string> history;
        std::size_t historyBytes{};
        std::size_t historyRevision{};
        LogCallback logCallback;
        std::mutex logCallbackMutex;

        FILE *logFile{nullptr};

        LoggingConfiguration loggingConfiguration;

        static std::unique_ptr<Log> loggingStreams;

        LogCallback getLogCallback();
        void appendHistory(const std::string &line);
    };

}
