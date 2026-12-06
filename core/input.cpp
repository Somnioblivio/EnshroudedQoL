#include "core/input.h"

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <sstream>

namespace eqol::input {

namespace {

std::string TrimUpper(std::string s) {
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

int ParseSingleKey(const std::string& tok) {
    if (tok == "MBUTTON" || tok == "MIDDLE" || tok == "MIDDLEMOUSE" || tok == "MOUSE3") return VK_MBUTTON;
    if (tok == "XBUTTON1" || tok == "MOUSE4") return VK_XBUTTON1;
    if (tok == "XBUTTON2" || tok == "MOUSE5") return VK_XBUTTON2;
    if (tok == "TAB") return VK_TAB;
    if (tok == "SPACE") return VK_SPACE;
    if (tok == "INSERT" || tok == "INS") return VK_INSERT;
    if (tok == "DELETE" || tok == "DEL") return VK_DELETE;
    if (tok == "HOME") return VK_HOME;
    if (tok == "END") return VK_END;
    if (tok == "PGUP" || tok == "PAGEUP") return VK_PRIOR;
    if (tok == "PGDN" || tok == "PAGEDOWN") return VK_NEXT;
    if (tok == "TILDE" || tok == "GRAVE") return VK_OEM_3;
    if (tok.size() == 1 && ((tok[0] >= 'A' && tok[0] <= 'Z') || (tok[0] >= '0' && tok[0] <= '9'))) {
        return static_cast<int>(tok[0]);
    }
    if (tok.size() >= 2 && tok[0] == 'F') {
        int num = std::atoi(tok.c_str() + 1);
        if (num >= 1 && num <= 24) return VK_F1 + (num - 1);
    }
    if (tok.rfind("0X", 0) == 0) {
        return static_cast<int>(std::strtol(tok.c_str(), nullptr, 16));
    }
    return 0;
}

bool IsProcessForeground() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

bool IsKeyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

} // namespace

Hotkey ParseHotkey(const std::string& spec, const Hotkey& fallback) {
    Hotkey out{};
    std::stringstream ss(spec);
    std::string part;
    while (std::getline(ss, part, '+')) {
        std::string tok = TrimUpper(part);
        if (tok.empty()) continue;
        if (tok == "ALT" || tok == "MENU") {
            out.needAlt = true;
        } else if (tok == "CTRL" || tok == "CONTROL") {
            out.needCtrl = true;
        } else if (tok == "SHIFT") {
            out.needShift = true;
        } else {
            int vk = ParseSingleKey(tok);
            if (vk != 0) out.vk = vk;
        }
    }
    return out.vk != 0 ? out : fallback;
}

std::string FormatHotkey(const Hotkey& hk) {
    std::string s;
    if (hk.needCtrl) s += "CTRL+";
    if (hk.needAlt) s += "ALT+";
    if (hk.needShift) s += "SHIFT+";
    if (hk.vk == VK_MBUTTON) s += "MBUTTON";
    else if (hk.vk == VK_XBUTTON1) s += "XBUTTON1";
    else if (hk.vk == VK_XBUTTON2) s += "XBUTTON2";
    else if (hk.vk >= 'A' && hk.vk <= 'Z') s.push_back(static_cast<char>(hk.vk));
    else if (hk.vk >= '0' && hk.vk <= '9') s.push_back(static_cast<char>(hk.vk));
    else if (hk.vk >= VK_F1 && hk.vk <= VK_F24) s += "F" + std::to_string(hk.vk - VK_F1 + 1);
    else {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "0x%02X", hk.vk);
        s += buf;
    }
    return s;
}

bool HotkeyTracker::PollJustPressed() {
    if (hotkey_.vk == 0 || !IsProcessForeground()) {
        wasDown_ = false;
        return false;
    }

    const SHORT state = GetAsyncKeyState(hotkey_.vk);
    bool down = (state & 0x8000) != 0;
    const bool tappedSinceLast = !wasDown_ && ((state & 0x0001) != 0);

    bool modsOk = true;
    if (hotkey_.needAlt && !IsKeyDown(VK_MENU)) modsOk = false;
    if (hotkey_.needCtrl && !IsKeyDown(VK_CONTROL)) modsOk = false;
    if (hotkey_.needShift && !IsKeyDown(VK_SHIFT)) modsOk = false;

    if (!modsOk) {
        down = false;
    }

    const bool justPressed = (down && !wasDown_) || (tappedSinceLast && modsOk);
    wasDown_ = down;
    return justPressed;
}

} // namespace eqol::input
