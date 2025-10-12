#pragma once
#include <iostream>
#include <string>
#include <cstddef> // for size_t

namespace core {

    class Console {
    public:
        struct Config {
            bool dedicatedWindow = false; // opens new console window (Windows only)
            bool clearOnFrame = true;     // clears between redraws
            bool enableColors = true;     // enable ANSI colors
        };

        explicit Console(const Config& cfg = {});
        ~Console();

        void beginFrame();
        void endFrame();

        void print(const std::string& text);
        void println(const std::string& text);
        void hr(int width = 60);
        void header(const std::string& title, int width = 60, bool endHr = true);

        std::ostream& stream();

    private:
        Config cfg_;
        size_t printedLines_ = 0;

        void countLines(const std::string& s);
        void clear();
        void moveCursorUp(size_t lines);
        void enableAnsi();
    };

}
