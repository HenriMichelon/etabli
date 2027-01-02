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

export module etabli.edit.projects.cmake.debug.debug_commands;

export namespace etabli::edit {
    struct DebugCommands {
        static constexpr char LLDB_SETTINGS_SET_EXISTS_TARGET_PRELOAD_SYMBOLS_FALSE
            [] = "settings set --exists target.preload-symbols false";
        static constexpr char LLDB_SETTINGS_SET_EXISTS_SYMBOLS_ENABLE_EXTERNAL_LOOKUP_FALSE
            [] = "settings set --exists symbols.enable-external-lookup false";
        static constexpr char LLDB_PROCESS_HANDLE_SIGCHLD_PASS_TRUE_STOP_FALSE_NOTIFY_FALSE
            [] = "process handle SIGCHLD --pass true --stop false --notify false";
        static constexpr char GDB_QUIET[] = "--quiet";
        static constexpr char GDB_NX[] = "--nx";
        static constexpr char GDB_SET_PAGINATION_OFF[] = "set pagination off";
        static constexpr char GDB_SET_CONFIRM_OFF[] = "set confirm off";
        static constexpr char GDB_SET_BREAKPOINT_PENDING_ON[] = "set breakpoint pending on";
        static constexpr char GDB_SET_STYLE_ENABLED_OFF[] = "set style enabled off";
        static constexpr char GDB_HANDLE_SIGCHLD_NOSTOP_NOPRINT_PASS[] = "handle SIGCHLD nostop noprint pass";
        static constexpr char GDB_BREAK[] = "break \"{}\":{}";
        static constexpr char GDB_CLEAR[] = "clear \"{}\":{}";
        static constexpr char GDB_RUN[] = "run";
        static constexpr char GDB_CONTINUE[] = "continue";
        static constexpr char GDB_STEP[] = "step";
        static constexpr char GDB_NEXT[] = "next";
        static constexpr char GDB_FINISH[] = "finish";
        static constexpr char GDB_INFO_THREADS[] = "info threads";
        static constexpr char GDB_THREAD[] = "thread ";
        static constexpr char GDB_BACKTRACE[] = "backtrace";
        static constexpr char GDB_FRAME[] = "frame ";
        static constexpr char GDB_INFO_ARGS[] = "info args";
        static constexpr char GDB_INFO_LOCALS[] = "info locals";
        static constexpr char GDB_PRINT_THIS[] = "print *this";
        static constexpr char GDB_PRINT[] = "print ";
        static constexpr char LLDB_NO_LLDBINIT[] = "--no-lldbinit";
        static constexpr char LLDB_SOURCE_QUIETLY[] = "--source-quietly";
        static constexpr char LLDB_NO_USE_COLORS[] = "--no-use-colors";
        static constexpr char LLDB_ONE_LINE_BEFORE_FILE[] = "--one-line-before-file";
        static constexpr char
            LLDB_SETTINGS_SET_EXISTS_SHOW_STATUSLINE_FALSE[] = "settings set --exists show-statusline false";
        static constexpr char
            LLDB_SETTINGS_SET_EXISTS_SHOW_AUTOSUGGESTION_FALSE[] = "settings set --exists show-autosuggestion false";
        static constexpr char LLDB_ARGUMENT_SEPARATOR[] = "--";
        static constexpr char LLDB_SETTINGS_SET_AUTO_CONFIRM_TRUE[] = "settings set auto-confirm true";
        static constexpr char LLDB_SETTINGS_SET_FRAME_FORMAT[] =
            R"(settings set frame-format "frame #${frame.index}: ${frame.pc}{ ${module.file.basename}`}{${function.name-with-args}{${frame.no-debug}${function.pc-offset}}}\n{ at ${line.file.fullpath}:${line.number}{:${line.column}}\n}")";
        static constexpr char LLDB_BREAKPOINT_SET[] = "breakpoint set --file \"{}\" --line {}";
        static constexpr char LLDB_BREAKPOINT_CLEAR[] = "breakpoint clear --file \"{}\" --line {}";
        static constexpr char LLDB_PROCESS_LAUNCH[] = "process launch";
        static constexpr char LLDB_CONTINUE[] = "continue";
        static constexpr char LLDB_THREAD_STEP_IN[] = "thread step-in";
        static constexpr char LLDB_THREAD_STEP_OVER[] = "thread step-over";
        static constexpr char LLDB_THREAD_STEP_OUT[] = "thread step-out";
        static constexpr char LLDB_THREAD_LIST[] = "thread list";
        static constexpr char LLDB_THREAD_SELECT[] = "thread select ";
        static constexpr char LLDB_THREAD_BACKTRACE[] = "thread backtrace";
        static constexpr char LLDB_FRAME_SELECT[] = "frame select ";
        static constexpr char LLDB_FRAME_VARIABLE[] = "frame variable";
        static constexpr char LLDB_FRAME_VARIABLE_PTR_DEPTH_1_THIS[] = "frame variable --ptr-depth 1 this";
        static constexpr char LLDB_EXPRESSION[] = "expression -- ";
        static constexpr char LLDB_PROCESS_LAUNCH_STDOUT[] = "process launch --stdout ";
        static constexpr char LLDB_DEREFERENCE[] = "frame variable -- *(";
    };
}
