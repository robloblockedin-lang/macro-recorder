#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <fstream>
#include <vector>

using namespace geode::prelude;

struct Action {
    uint32_t frame;
    uint8_t  button;
    bool     down;
    bool     player1;
};

enum class State { Idle, Recording, Playing };

namespace {
    State g_state = State::Idle;
    std::vector<Action> g_macro;
    uint32_t g_frame = 0;
    size_t   g_index = 0;
    bool     g_injecting = false;

    std::filesystem::path macroPath() {
        return Mod::get()->getSaveDir() / "macro.bin";
    }

    void notify(std::string const& text) {
        if (Mod::get()->getSettingValue<bool>("show-notifs")) {
            Notification::create(text, NotificationIcon::Info, 1.f)->show();
        }
    }

    void saveMacro() {
        std::ofstream f(macroPath(), std::ios::binary);
        uint32_t n = static_cast<uint32_t>(g_macro.size());
        f.write(reinterpret_cast<char*>(&n), sizeof(n));
        for (auto const& a : g_macro) {
            f.write(reinterpret_cast<char const*>(&a.frame), sizeof(a.frame));
            uint8_t flags = (a.down ? 1 : 0) | (a.player1 ? 2 : 0);
            f.write(reinterpret_cast<char const*>(&a.button), 1);
            f.write(reinterpret_cast<char const*>(&flags), 1);
        }
    }

    bool loadMacro() {
        std::ifstream f(macroPath(), std::ios::binary);
        if (!f) return false;
        uint32_t n = 0;
        f.read(reinterpret_cast<char*>(&n), sizeof(n));
        std::vector<Action> out;
        out.reserve(n);
        for (uint32_t i = 0; i < n && f; i++) {
            Action a{};
            uint8_t flags = 0;
            f.read(reinterpret_cast<char*>(&a.frame), sizeof(a.frame));
            f.read(reinterpret_cast<char*>(&a.button), 1);
            f.read(reinterpret_cast<char*>(&flags), 1);
            a.down = flags & 1;
            a.player1 = flags & 2;
            out.push_back(a);
        }
        g_macro = std::move(out);
        return !g_macro.empty();
    }

    void restartLevel(PlayLayer* pl) {
        if (pl) pl->resetLevel();
    }

    void stopAll() {
        if (g_state == State::Recording) {
            saveMacro();
            notify("Recording stopped (" + std::to_string(g_macro.size()) + " inputs saved)");
        } else if (g_state == State::Playing) {
            notify("Playback stopped");
        }
        g_state = State::Idle;
    }

    void toggleRecord() {
        auto pl = PlayLayer::get();
        if (!pl) return;
        if (g_state == State::Recording) {
            stopAll();
            return;
        }
        g_state = State::Recording;
        g_macro.clear();
        notify("Recording...");
        restartLevel(pl);
    }

    void togglePlay() {
        auto pl = PlayLayer::get();
        if (!pl) return;
        if (g_state == State::Playing) {
            stopAll();
            return;
        }
        if (g_state == State::Recording) stopAll();
        if (g_macro.empty() && !loadMacro()) {
            notify("No macro to play");
            return;
        }
        g_state = State::Playing;
        notify("Playback ON");
        restartLevel(pl);
    }

    std::optional<enumKeyCodes> keyFromName(std::string const& s) {
        if (s.size() == 1 && s[0] >= 'A' && s[0] <= 'Z') {
            return static_cast<enumKeyCodes>(s[0]);
        }
        if (s.size() >= 2 && s[0] == 'F') {
            int n = std::atoi(s.c_str() + 1);
            if (n >= 1 && n <= 12) {
                return static_cast<enumKeyCodes>(static_cast<int>(enumKeyCodes::KEY_F1) + n - 1);
            }
        }
        return std::nullopt;
    }
}

class $modify(MacroGameLayer, GJBaseGameLayer) {
    void processCommands(float dt) {
        if (!typeinfo_cast<PlayLayer*>(this) || g_state == State::Idle) {
            return GJBaseGameLayer::processCommands(dt);
        }

        if (g_state == State::Playing) {
            while (g_index < g_macro.size() && g_macro[g_index].frame <= g_frame) {
                auto const& a = g_macro[g_index++];
                g_injecting = true;
                GJBaseGameLayer::handleButton(a.down, a.button, a.player1);
                g_injecting = false;
            }
        }

        GJBaseGameLayer::processCommands(dt);
        g_frame++;

        if (g_state == State::Playing && g_index >= g_macro.size()) {
            g_state = State::Idle;
            notify("Playback finished");
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (typeinfo_cast<PlayLayer*>(this)) {
            if (g_state == State::Playing && !g_injecting) {
                return;
            }
            if (g_state == State::Recording) {
                g_macro.push_back({
                    g_frame, static_cast<uint8_t>(button), down, isPlayer1
                });
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(MacroPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        g_frame = 0;
        g_index = 0;
        if (g_state == State::Recording) g_macro.clear();
    }

    void levelComplete() {
        if (g_state == State::Recording) stopAll();
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (g_state != State::Idle) stopAll();
        PlayLayer::onQuit();
    }
};

class $modify(MacroKeys, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat) {
        if (down && !repeat && PlayLayer::get()) {
            auto mod = Mod::get();
            auto rec  = keyFromName(mod->getSettingValue<std::string>("record-key"));
            auto play = keyFromName(mod->getSettingValue<std::string>("play-key"));
            auto stop = keyFromName(mod->getSettingValue<std::string>("stop-key"));

            if (rec && key == *rec)       { toggleRecord(); return true; }
            if (play && key == *play)     { togglePlay();   return true; }
            if (stop && key == *stop)     { stopAll();      return true; }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat);
    }
};
