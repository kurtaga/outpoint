#pragma once
#include "core/Console.hpp"
#include "renderer/Vram.hpp"
#include <format>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <string>

#include <iostream> // for std::cout, std::flush
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifdef _WIN32
#include <windows.h>    // for HANDLE, CONSOLE_SCREEN_BUFFER_INFO, etc.
#undef near
#undef far
#else
#include <cstdio>       // (optional, for std::printf if you ever use it)
#endif

namespace renderer::debug
{
    inline std::string fmtMiB(uint64_t bytes)
    {
        return std::format("{:.2f}", core::to_MiB(bytes));
    }

    inline std::string fmtPercent(float value)
    {
        return std::format("{:>5.1f}%", value * 100.0f);
    }

    inline std::string usageBar(float ratio, int width = 40)
    {
        ratio = std::clamp(ratio, 0.0f, 1.0f);
        int filled = int(ratio * width + 0.5f);
        return std::string(filled, '#') + std::string(std::max(0, width - filled), '.');
    }

    inline void printLine(core::Console& c, const std::string& s, int width)
    {
        int pad = std::max(0, width - 4 - static_cast<int>(s.size()));
        c.println(std::format("| {}{} |", s, std::string(pad, ' ')));
    }

    inline void printSeparator(core::Console& c, int width)
    {
        c.println("+" + std::string(width - 2, '-') + "+");
    }

    constexpr int W = 119;

    inline void printVramPages(const VramPoolSnapshot& pool, core::Console& c)
    {
        printLine(c,
            "VramPage | Used / Total (Util%)       | Free (MiB) | Larg (MiB) | Frag | Memory Layout",
            W);
        printSeparator(c, W);

        for (size_t i = 0; i < pool.pages.size(); ++i)
        {
            const auto& p = pool.pages[i];
            const float usedMiB = core::to_MiB(p.usedBytes);
            const float totalMiB = core::to_MiB(p.totalBytes);
            const float freeMiB = totalMiB - usedMiB;
            const float largestMiB = core::to_MiB(p.largestFreeRange);
            const std::string bar = usageBar(p.utilization, 41);

            std::ostringstream oss;
            oss << std::format(
                "{:<8} | {:>5.2f} / {:>5.2f} MiB ({:>5.1f}%) | {:>10.2f} | {:>10.2f} | {:>3.1f}% | {}",
                i,
                usedMiB, totalMiB, p.utilization * 100.0f,
                freeMiB,
                largestMiB,
                p.fragmentation * 100.0f,
                bar
            );

            printLine(c, oss.str(), W);
        }
    }

    inline void printVramCache(const VramCacheSnapshot& cache, core::Console& c)
    {
        constexpr int W = 119;
        c.header("VramCache", W);

        printLine(c, std::format("Entries: {} | Tick: {}", cache.entries, cache.currentTick), W);
        printSeparator(c, W);

        static constexpr const char* gradient = ".oO#";
        static constexpr int gradLevels = 4;

        for (const auto& [usage, lastAccesses] : cache.lastAccesses)
        {
            std::string bar;
            bar.reserve(lastAccesses.size());

            for (float v : lastAccesses)
            {
                v = 1.0f - std::clamp(v, 0.0f, 1.0f);
                int idx = static_cast<int>(v * (gradLevels - 1));
                bar += gradient[idx];
            }

            // limit width to something reasonable (e.g., 60)
            if (bar.size() > 60)
                bar.resize(60);

            std::ostringstream oss;
            oss << std::format("Usage: {:<8} | Heat: {}", to_string(usage), bar);
            printLine(c, oss.str(), W);
        }

        printSeparator(c, W);
    }


    // ────────────────────────────────────────────────────────────────────────────────
    // Pool printer
    // ────────────────────────────────────────────────────────────────────────────────
    inline void printVramPool(const VramPoolSnapshot& pool, core::Console& c)
    {
        printSeparator(c, W);

        float usedMiB = core::to_MiB(pool.usedBytes);
        float totalMiB = core::to_MiB(pool.totalBytes);

        std::ostringstream header;
        header << std::format(
            "VramPool | Usage: {:<8} | Used: {:>6.2f} / {:>6.2f} MiB ({:>5.1f}%) | Avg. frag: {:>5.1f}%",
            to_string(pool.usage),
            usedMiB, totalMiB, pool.utilization * 100.0f,
            pool.avgFragmentation * 100.0f);

        printLine(c, header.str(), W);
        printSeparator(c, W);
        printVramPages(pool, c);
    }

    inline void printVramHeap(const VramHeapSnapshot& heap, const VramSnapshot& snap, core::Console& c)
    {
        c.header("Vram", W);

        std::ostringstream l1;
        l1 << std::format(
            "Handles: {:<6} | Alloc. segments: {:<6}",
            snap.totalHandles, snap.activeSegments);

        printLine(c, l1.str(), W);
        printSeparator(c, W);

        printVramCache(snap.cache, c);

        c.header("VramHeap", W);

        const float usedMiB = core::to_MiB(heap.usedBytes);
        const float committedMiB = core::to_MiB(heap.currentHeapSize);
        const float maxMiB = core::to_MiB(heap.maxHeapSize);
        const float minPageMiB = core::to_MiB(heap.minPageSize);

        std::ostringstream l2;
        l2 << std::format(
            "Used: {:>6.2f} / {:>6.2f} (max. {:>6.2f} MiB) | Min. page: {:>6.2f} MiB",
            usedMiB, committedMiB, maxMiB, minPageMiB);

        printLine(c, l2.str(), W);

        for (auto& pool : heap.pools)
        {
            printVramPool(pool, c);
        }

        printSeparator(c, W);
    }

   

#ifdef _WIN32
    struct ConsoleBuffer {
        HANDLE handle = nullptr;
        COORD size{ 120, 40 }; // fixed width & height; adjust as needed

        ConsoleBuffer() {
            handle = GetStdHandle(STD_OUTPUT_HANDLE);

            // Set a fixed screen buffer and window size (prevents scrollback)
            SMALL_RECT rect = { 0, 0, size.X - 1, size.Y - 1 };
            SetConsoleWindowInfo(handle, TRUE, &rect);
            SetConsoleScreenBufferSize(handle, size);

            hideCursor();
        }

        void hideCursor() {
            CONSOLE_CURSOR_INFO cursorInfo;
            GetConsoleCursorInfo(handle, &cursorInfo);
            cursorInfo.bVisible = FALSE;
            SetConsoleCursorInfo(handle, &cursorInfo);
        }

        void drawFrame(const std::string& frame) {
            // Erase everything by writing spaces
            DWORD written;
            COORD home = { 0, 0 };
            DWORD cells = size.X * size.Y;
            FillConsoleOutputCharacterA(handle, ' ', cells, home, &written);

            // Reset position
            SetConsoleCursorPosition(handle, home);

            // Write the new frame
            WriteConsoleA(handle, frame.c_str(), (DWORD)frame.size(), &written, nullptr);
        }
    };
#endif

    inline void printSnapshotUnifiedDetailed(const VramSnapshot& snap, core::Console& c)
    {

#ifdef _WIN32
        static ConsoleBuffer buffer; // persistent

        // build frame in memory
        std::ostringstream frame;
        std::streambuf* oldBuf = std::cout.rdbuf(frame.rdbuf());
        c.beginFrame();
        system("cls");
        printVramHeap(snap.heap, snap, c);
        c.endFrame();
        std::cout.rdbuf(oldBuf);

        buffer.drawFrame(frame.str());

#else
        std::cout << "\033[H\033[2J";
        printVramHeap(snap.heap, snap, c);
        std::cout.flush();
#endif
    }

}
