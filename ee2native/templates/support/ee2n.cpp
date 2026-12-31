// EE2Native support code. Written by the tool on every recompile: do not edit.
#include "ee2n.h"
#include "crash.h"
#include "game_overrides.h"
#include "ps2_stubs.h"
#include "Stubs/Pad.h"
#include "runtime/ee_scheduler.h"
#if defined(PS2X_ENABLE_DEBUG_UI)
#include "ps2_debug_panel.h"
#endif

#include <raylib.h>
#include <rlgl.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace
{
    struct ReplacementEntry
    {
        uint32_t address;
        const char *name;
        ee2n::Function function;
        ee2n::Function *original;
    };

    struct Poke
    {
        uint32_t address;
        uint32_t value;
        int size;
    };

    std::vector<ReplacementEntry> &replacements()
    {
        static std::vector<ReplacementEntry> list;
        return list;
    }

    std::unordered_map<uint32_t, ee2n::Function> &hooks()
    {
        static std::unordered_map<uint32_t, ee2n::Function> list;
        return list;
    }

    PS2Runtime *g_runtime = nullptr;
    std::vector<Poke> g_framePokes;
    std::atomic<uint64_t> g_frames{0};
    std::atomic<int> g_picture{0}; // 0 nothing shown yet, 1 one flat colour, 2 a picture
    bool g_report = false;
    std::string g_snapshotPath;
    bool g_autoplay = false;

    void poke(uint8_t *rdram, const Poke &p)
    {
        std::memcpy(rdram + (p.address & 0x01FFFFFFu), &p.value, static_cast<size_t>(p.size));
    }

    std::ifstream openBeside(const char *file, const char *program)
    {
        std::error_code ec;
        const std::filesystem::path folder = std::filesystem::absolute(program, ec).parent_path();
        return std::ifstream(folder / file);
    }

    // fixes.txt: "<handler> <address>" per line, for example "ret0 0x0010A7E8".
    void applyFixes(PS2Runtime &runtime, const char *program)
    {
        std::ifstream file = openBeside("fixes.txt", program);
        std::string line;
        while (std::getline(file, line))
        {
            std::istringstream words(line.substr(0, line.find('#')));
            std::string handler, address;
            if (words >> handler >> address)
            {
                const bool ok = ps2_game_overrides::bindAddressHandler(
                    runtime, static_cast<uint32_t>(std::stoul(address, nullptr, 0)), handler);
                std::cerr << "[ee2n] fix " << handler << " " << address << (ok ? " applied" : " FAILED") << std::endl;
            }
        }
    }

    // memory.txt: "<boot|frame> <1|2|4> <address> <value>" per line.
    void applyMemoryPatches(PS2Runtime &runtime, const char *program)
    {
        std::ifstream file = openBeside("memory.txt", program);
        std::string line;
        size_t count = 0;
        while (std::getline(file, line))
        {
            std::istringstream words(line.substr(0, line.find('#')));
            std::string when, address, value;
            int size = 0;
            if (words >> when >> size >> address >> value && (size == 1 || size == 2 || size == 4))
            {
                const Poke p{static_cast<uint32_t>(std::stoul(address, nullptr, 0)),
                             static_cast<uint32_t>(std::stoul(value, nullptr, 0)), size};
                poke(runtime.memory().getRDRAM(), p);
                if (when == "frame")
                {
                    g_framePokes.push_back(p);
                }
                ++count;
            }
        }
        if (count != 0)
        {
            std::cerr << "[ee2n] " << count << " memory patches applied" << std::endl;
        }
    }

    void applyReplacements(PS2Runtime &runtime)
    {
        for (const ReplacementEntry &entry : replacements())
        {
            if (runtime.hasFunction(entry.address))
            {
                *entry.original = runtime.lookupFunction(entry.address);
            }
            const bool ok = runtime.replaceFunction(entry.address, entry.function);
            std::cerr << "[ee2n] replacement " << entry.name << " at 0x" << std::hex << entry.address << std::dec
                      << (ok ? " active" : " FAILED") << std::endl;
        }
    }

    void lookAtPicture()
    {
        rlDrawRenderBatchActive();
        Image image = LoadImageFromScreen();
        if (!image.data)
        {
            return;
        }
        const Color first = GetImageColor(image, 0, 0);
        bool flat = true;
        for (int y = 0; flat && y < image.height; y += 4)
        {
            for (int x = 0; x < image.width; x += 4)
            {
                const Color c = GetImageColor(image, x, y);
                if (c.r != first.r || c.g != first.g || c.b != first.b)
                {
                    flat = false;
                    break;
                }
            }
        }
        // The runtime shows pure magenta until the game has set up the display.
        const bool nothing = flat && first.r == 255 && first.g == 0 && first.b == 255;
        g_picture = nothing ? 0 : (flat ? 1 : 2);
        if (!g_snapshotPath.empty())
        {
            const std::string part = g_snapshotPath + ".part.png";
            if (ExportImage(image, part.c_str()))
            {
                std::error_code ec;
                std::filesystem::rename(part, g_snapshotPath, ec);
            }
        }
        UnloadImage(image);
    }

    // Presses Start and Cross in turn, so unattended test runs get past title screens.
    void autoplay(uint64_t frame)
    {
        constexpr uint16_t kStart = 1u << 3;
        constexpr uint16_t kCross = 1u << 14;
        const uint64_t step = frame % 180;
        uint16_t pressed = 0;
        if (step < 8)
        {
            pressed = kStart;
        }
        else if (step >= 90 && step < 98)
        {
            pressed = kCross;
        }
        ps2_stubs::setPadOverrideState(static_cast<uint16_t>(~pressed), 128, 128, 128, 128);
    }

    void reportLoop(PS2Runtime &runtime)
    {
        while (!runtime.isStopRequested())
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            uint32_t pc = runtime.m_debugPc.load(std::memory_order_relaxed);
            uint32_t ra = runtime.m_debugRa.load(std::memory_order_relaxed);
            int thread = 0, wait = 0;
            if (!runtime.eeScheduler().isExecutingGuest())
            {
                const EeKernelSnapshot kernel = runtime.eeScheduler().snapshot();
                for (const EeThreadSnapshot &t : kernel.threads)
                {
                    if (t.id == kernel.runningThreadId || (thread == 0 && t.status != EeThreadStatus::Dormant))
                    {
                        pc = t.pc;
                        ra = t.ra;
                        thread = t.id;
                        wait = static_cast<int>(t.waitReason);
                    }
                }
            }
            std::ostringstream line;
            line << "\n[ee2n:beat] pc=0x" << std::hex << pc << " ra=0x" << ra << std::dec << " frames=" << g_frames.load()
                 << " picture=" << g_picture.load() << " thread=" << thread << " wait=" << wait << "\n";
            std::cerr << line.str() << std::flush;
        }
    }

    struct Ui
    {
#if defined(PS2X_ENABLE_DEBUG_UI)
        PS2DebugPanel panel;
        bool panelShown = false;
#endif
    };

    void uiStart(PS2Runtime &, [[maybe_unused]] void *data)
    {
        SetWindowState(FLAG_WINDOW_RESIZABLE);
        SetExitKey(KEY_NULL); // Escape is a game button here; close the window to quit
#if defined(PS2X_ENABLE_DEBUG_UI)
        static_cast<Ui *>(data)->panel.initialize();
#endif
    }

    void uiDraw(PS2Runtime &runtime, [[maybe_unused]] void *data)
    {
        const uint64_t frame = g_frames.fetch_add(1) + 1;
        for (const Poke &p : g_framePokes)
        {
            poke(runtime.memory().getRDRAM(), p);
        }
        if (g_autoplay)
        {
            autoplay(frame);
        }
        if (g_report && frame % 60 == 0)
        {
            lookAtPicture();
        }
        if (IsKeyPressed(KEY_F11))
        {
            ToggleBorderlessWindowed();
        }
#if defined(PS2X_ENABLE_DEBUG_UI)
        // F1 opens PS2Recomp's debugger; the first press only switches it on.
        Ui &ui = *static_cast<Ui *>(data);
        if (ui.panelShown)
        {
            ui.panel.draw(runtime);
        }
        else if (IsKeyPressed(KEY_F1))
        {
            ui.panelShown = true;
        }
#endif
    }

    void uiStop(PS2Runtime &, [[maybe_unused]] void *data)
    {
#if defined(PS2X_ENABLE_DEBUG_UI)
        static_cast<Ui *>(data)->panel.shutdown();
#endif
    }
}

namespace ee2n
{
    Replacement::Replacement(uint32_t address, const char *name, Function function, Function *original)
    {
        replacements().push_back({address, name, function, original});
    }

    Hook::Hook(uint32_t address, Function function)
    {
        hooks()[address] = function;
    }

    void callHook(uint32_t address, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const auto found = hooks().find(address);
        if (found != hooks().end())
        {
            found->second(rdram, ctx, runtime);
        }
    }

    int runPort(int argc, char *argv[], const char *title)
    {
        if (argc < 2)
        {
            std::cerr << "Usage: " << argv[0] << " <game program> [disc image]" << std::endl;
            return 2;
        }
        g_report = std::getenv("EE2N_REPORT") != nullptr;
        g_autoplay = std::getenv("EE2N_AUTOPLAY") != nullptr;
        if (const char *path = std::getenv("EE2N_SNAPSHOT"))
        {
            g_snapshotPath = path;
        }

        int code = 1;
        try
        {
            PS2Runtime runtime;
            g_runtime = &runtime;
            reportCrashes([]() -> uint32_t { return g_runtime->m_debugPc.load(std::memory_order_relaxed); });
            Ui ui;
            runtime.setDebugUiCallbacks(uiStart, uiDraw, uiStop, &ui);
            if (argc >= 3 && argv[2][0] != '\0')
            {
                // Games that read raw disc sectors find their data in the image.
                PS2Runtime::IoPaths paths = PS2Runtime::getIoPaths();
                paths.cdImage = argv[2];
                PS2Runtime::setIoPaths(paths);
            }
            if (!runtime.initialize(title))
            {
                std::cerr << "[ee2n] the game window could not be opened" << std::endl;
            }
            else if (!runtime.loadELF(argv[1]))
            {
                std::cerr << "[ee2n] could not load " << argv[1] << std::endl;
            }
            else
            {
                applyFixes(runtime, argv[0]);
                applyMemoryPatches(runtime, argv[0]);
                applyReplacements(runtime);
                std::cerr << "[ee2n] running" << std::endl;
                std::thread reporter;
                if (g_report)
                {
                    reporter = std::thread([&runtime]() { reportLoop(runtime); });
                }
                runtime.run();
                if (reporter.joinable())
                {
                    reporter.join();
                }
                std::cerr << "\n[ee2n] stopped" << std::endl;
                code = 0;
            }
            std::cout.flush();
            std::cerr.flush();
            std::_Exit(code);
        }
        catch (const std::exception &e)
        {
            std::cerr << "[ee2n] fatal: " << e.what() << std::endl;
        }
        std::cout.flush();
        std::_Exit(1);
    }
}
