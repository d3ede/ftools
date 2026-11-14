#include "sources/client_source.hpp"
#include <windows.h>
#include <cwchar>
#include <iostream>
#include <iomanip>

// Developer-only JSON probe. Never injects the DLL or installs remote hooks.
int wmain(int argc, wchar_t** argv) {
    using namespace ftools::source;
    if(argc < 2 || argc > 3) { std::cout << "{\"status\":\"invalid_arguments\"}\n"; return 2; }
    wchar_t* end = nullptr;
    const auto pid = std::wcstoul(argv[1], &end, 10);
    if(!pid || !end || *end || pid > UINT32_MAX) return 2;
    unsigned count = 1;
    if(argc == 3) {
        const auto value = std::wcstoul(argv[2], &end, 10);
        if(!end || *end || !value || value > 300) return 2;
        count = static_cast<unsigned>(value);
    }
    Reader reader;
    const auto status = reader.connect(static_cast<std::uint32_t>(pid));
    if(status != Status::Ok) { std::cout << "{\"status\":" << static_cast<unsigned>(status) << "}\n"; return 3; }
    for(unsigned i = 0; i < count; ++i) {
        Sample sample;
        const auto result = reader.poll(sample);
        std::cout << std::setprecision(12) << "{\"status\":" << static_cast<unsigned>(result);
        if(result == Status::Ok) std::cout << ",\"known\":" << sample.known << ",\"generation\":" << sample.generation
            << ",\"damage\":" << sample.damage << ",\"penya\":" << sample.penya << ",\"kills\":" << sample.killedMobs
            << ",\"level\":" << sample.level << ",\"xp\":" << sample.xpIntoLevel << ",\"requiredXp\":" << sample.xpForLevel
            << ",\"progress\":" << sample.levelProgress << ",\"observedXpGained\":" << sample.experience
            << ",\"observedXpLost\":" << sample.experienceLost;
        std::cout << "}\n" << std::flush;
        if(result == Status::ProcessGone) return 4;
        if(i + 1 < count) Sleep(1000);
    }
}
