module;
#include <csignal>

export module etabli.application_entry;

import std;

namespace {
    std::atomic_flag interrupted;

    void handleInterrupt(int) { interrupted.test_and_set(std::memory_order_relaxed); }
}

export namespace etabli {
    void installInterruptHandler() {
        if (std::signal(SIGINT, handleInterrupt) == SIG_ERR) {
            throw std::runtime_error("Unable to install the SIGINT handler");
        }
    }

    bool isInterrupted() { return interrupted.test(std::memory_order_relaxed); }
}
