#pragma once

#include "core/module.h"

namespace eqol::slot_lock {

struct SlotLockConfig {
    float ghostOpacity = 0.35f;
    bool protectPlayerSlots = true;
    bool depositEmptyReserved = true;
    bool refillEmptyReserved = true;
    bool blockMismatchedAuto = true;
};

class SlotLockModule final : public IModule {
public:
    const char* Id() const override { return "slot_lock"; }
    const char* DisplayName() const override { return "Per-Slot Item Reservation (Slot Lock)"; }

    bool Init() override;
    void Shutdown() override;
};

const SlotLockConfig& GetConfig();

} // namespace eqol::slot_lock
