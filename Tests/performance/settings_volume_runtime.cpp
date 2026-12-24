// Links the production configuration reader/writer; never opens a game window.
#include "SexyAppBase.h"
using namespace Sexy;
#include "JsonDoc.h"
#include <filesystem>
#include <iostream>
#include <cmath>
#include <algorithm>



int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("Pass an isolated settings directory");
    const auto directory = std::filesystem::absolute(argv[1]);
    std::filesystem::create_directories(directory);
    const auto path = (directory / "settings.json").string();
    Sexy::App::Initialize();
    App::changeDirTo = directory.string();
    for (const long long input : {-999LL, -1LL, 0LL, 1LL, 37LL, 65LL, 99LL, 100LL, 101LL, 999LL}) {
        JsonDoc source;
        source.SetBool("autoDetectFrameRate", false);
        source.SetInt("targetFps", 240);
        source.SetInt("musicVolume", input);
        source.SetInt("sfxVolume", input);
        if (!source.SaveFile(path)) throw std::runtime_error("Cannot write fixture config");
        Sexy::App::ReadFromRegistry();
        const auto value = std::clamp(input, 0LL, 100LL);
        if (std::abs(App::musicVolume - value / 100.0) > 1e-7 ||
            std::abs(App::sfxVolume - value / 100.0 * .65) > 1e-12)
            throw std::runtime_error("Config percentages were not clamped/mapped to mixer gains");
        if(App::landscapeUI) throw std::runtime_error("Missing landscapeUI must default to false");
        Sexy::App::WriteToRegistry();
        JsonDoc result;
        if (!result.LoadFile(path) || result.GetInt("musicVolume", -1) != value ||
            result.GetInt("sfxVolume", -1) != value)
            throw std::runtime_error("Clamped slider percentages did not round-trip");
    }
    for (int value = 0; value <= 100; ++value) {
        App::SetMusicVolume(value / 100.0f);
        App::SetSfxVolume(value / 100.0 * .65);
        Sexy::App::WriteToRegistry();
        JsonDoc result;
        if (!result.LoadFile(path) || result.GetInt("musicVolume", -1) != value ||
            result.GetInt("sfxVolume", -1) != value)
            throw std::runtime_error("Slider value lost precision while saving");
    }
    for (bool enabled : {true,false}) {
        JsonDoc source;source.SetBool("landscapeUI",enabled);source.SaveFile(path);
        Sexy::App::ReadFromRegistry();
        if(App::landscapeUI!=enabled) throw std::runtime_error("landscapeUI input lost");
        Sexy::App::WriteToRegistry();JsonDoc result;result.LoadFile(path);
        if(result.GetBool("landscapeUI",!enabled)!=enabled) throw std::runtime_error("landscapeUI did not round-trip");
    }
    std::cout << "PASS production settings: clamped input, 0..100 sliders, original SFX gain, all 101 integer round-trips\n";
    Sexy::App::Release();
    return 0;
} catch (const std::exception& error) {
    Sexy::App::Release();
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
}
