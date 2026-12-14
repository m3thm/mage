#include <mage/core/Paths.h>

#include <stdexcept>
#include <vector>
#include <cstdint>
#include <string>

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <Windows.h>

#elif defined(__APPLE__)

#include <mach-o/dyld.h>

#elif defined(__linux__)

// std::filesystem handles the required
// symbolic link operation.

#else

#error Unsupported platform

#endif

namespace mage::Paths {

    static std::filesystem::path executablePath() {

#if defined(_WIN32)

        std::vector<wchar_t> buffer(512);

        /*
        Passing nullptr requests the path of the current process's executable.
        The W suffix indicates the wide-character Unicode version of the function.
        If our buffer is too small, Windows reports truncation, allowing us to increase the buffer size and try again.
        */
        while (true) {
            const DWORD length = GetModuleFileNameW(
                nullptr,
                buffer.data(),
                static_cast<DWORD>(buffer.size())
            );

            if (length == 0) {
                throw std::runtime_error(
                    "Failed to locate executable"
                );
            }

            if (length < buffer.size()) {
                return std::filesystem::path(
                    std::wstring(buffer.data(), length)
                );
            }

            if (buffer.size() >= 32768) {
                throw std::runtime_error(
                    "Executable path is too long"
                );
            }

            buffer.resize(buffer.size() * 2);
        }

#elif defined(__APPLE__)

        std::uint32_t size = 1024;

        std::vector<char> buffer(size);

        if (_NSGetExecutablePath(
            buffer.data(),
            &size
        ) != 0) {

            buffer.resize(size);

            if (_NSGetExecutablePath(
                buffer.data(),
                &size
            ) != 0) {

                throw std::runtime_error(
                    "Failed to locate executable"
                );
            }
        }

        return std::filesystem::path(buffer.data());

#elif defined(__linux__)

        return std::filesystem::read_symlink(
            "/proc/self/exe"
        );

#endif
    }

    std::filesystem::path executableDirectory() {
        return std::filesystem::canonical(executablePath()).parent_path();
    }

}