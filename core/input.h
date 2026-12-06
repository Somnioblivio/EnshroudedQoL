#pragma once

#include <string>

namespace eqol::input {

struct Hotkey {
    int vk = 0;           // Primary virtual key (e.g. VK_MBUTTON, 'K', 'L', VK_F3)
    bool needAlt = false;
    bool needCtrl = false;
    bool needShift = false;
};

// Parses strings like "MBUTTON", "XBUTTON1", "K", "ALT+L", "CTRL+SHIFT+K", "F4".
Hotkey ParseHotkey(const std::string& spec, const Hotkey& fallback);
std::string FormatHotkey(const Hotkey& hk);

// Edge-triggered key poller (returns true once per press while this process owns foreground).
class HotkeyTracker {
public:
    explicit HotkeyTracker(const Hotkey& hk = {}) : hotkey_(hk) {}
    void SetHotkey(const Hotkey& hk) { hotkey_ = hk; wasDown_ = false; }
    const Hotkey& GetHotkey() const { return hotkey_; }

    // Call once per UI frame (or on a regular tick). Returns true on the rising edge.
    bool PollJustPressed();

private:
    Hotkey hotkey_{};
    bool wasDown_ = false;
};

} // namespace eqol::input
