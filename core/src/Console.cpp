#include "core/Console.hpp"
#include <thread>
#include <chrono>
#include <algorithm>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

namespace core {

    Console::Console(const Config& cfg) : cfg_(cfg) {
#ifdef _WIN32
        if (cfg_.dedicatedWindow) {
            AllocConsole();
            FILE* fp;
            freopen_s(&fp, "CONOUT$", "w", stdout);
            freopen_s(&fp, "CONOUT$", "w", stderr);
        }
        if (cfg_.enableColors) {
            enableAnsi();
        }
#endif
    }

    Console::~Console() = default;

    void Console::beginFrame() {
        if (cfg_.clearOnFrame) {
            clear();
        }
        else if (printedLines_ > 0) {
            moveCursorUp(printedLines_);
        }
        printedLines_ = 0;
    }

    void Console::endFrame() {
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    void Console::print(const std::string& text) {
        std::cout << text;
        countLines(text);
    }

    void Console::println(const std::string& text) {
        std::cout << text << "\n";
        printedLines_++;
    }

    void Console::hr(int width) {
        std::cout << '+' << std::string(width - 2, '-') << "+\n";
        printedLines_++;
    }

    void Console::header(const std::string& title, int width, bool endHr) {
        hr(width);
        int pad = std::max(0, width - 4 - static_cast<int>(title.size()));
        std::cout << std::format("| {}{} |\n", title, std::string(pad, ' '));
        if (endHr)
        {
            hr(width);
        }
    }

    std::ostream& Console::stream() {
        return std::cout;
    }

    void Console::countLines(const std::string& s) {
        printedLines_ += std::count(s.begin(), s.end(), '\n');
    }

    void Console::clear() {
#ifdef _WIN32
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        GetConsoleScreenBufferInfo(hOut, &csbi);
        DWORD cellCount = csbi.dwSize.X * csbi.dwSize.Y;
        DWORD count;
        COORD homeCoords = { 0, 0 };
        FillConsoleOutputCharacter(hOut, (TCHAR)' ', cellCount, homeCoords, &count);
        FillConsoleOutputAttribute(hOut, csbi.wAttributes, cellCount, homeCoords, &count);
        SetConsoleCursorPosition(hOut, homeCoords);
#else
        std::cout << "\033[2J\033[H"; // clear screen, move cursor to home
#endif
    }

    void Console::moveCursorUp(size_t lines) {
        if (lines > 0)
            std::cout << "\033[" << lines << "A";
    }

#ifdef _WIN32
    void Console::enableAnsi() {
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD dwMode = 0;
        GetConsoleMode(hOut, &dwMode);
        SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif

} // namespace core
