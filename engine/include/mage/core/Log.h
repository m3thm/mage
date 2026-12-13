#pragma once

#include <iostream>

namespace mage {

    class Log {
    public:
        /*
        The three dots indicate that Args is a template parameter pack. 
        It allows a function to accept a variable number of arguments of potentially different types.
        Consequently, all these calls are valid:
            mage::Log::info("Renderer initialized");
            mage::Log::info("Loaded texture: ", path);
            mage::Log::info("Resolution: ", width, " x ", height);
        The compiler generates the appropriate function specialization for each combination of argument types.
        */
        template<typename... Args>
        static void info(const Args&... args) {
            write(std::clog, "INFO", args...);
        }

        template<typename... Args>
        static void warn(const Args&... args) {
            write(std::clog, "WARN", args...);
        }

        template<typename... Args>
        static void error(const Args&... args) {
            write(std::cerr, "ERROR", args...);
        }

    private:
        template<typename... Args>
        static void write(std::ostream& stream, const char* level, const Args&... args) {

            stream << "[mage][" << level << "] ";

            /*
            This is a C++17 fold expression.
            Suppose we call:
                Log::info("Resolution: ", 800, " x ", 600);
            The expression effectively expands to:
                stream << "Resolution: " << 800 << " x " << 600;
            This allows us to construct log messages without manually concatenating strings.
            */

            (stream << ... << args);

            stream << '\n';
        }
    };

}