#pragma once

#include <cstdint>

namespace eqol::hooks {

bool Init();
void Shutdown();

// Inline function detour via MinHook.
bool CreateDetour(void* target, void* detour, void** originalOut);
bool EnableAllDetours();

// Redirects a single 5-byte `E8 rel32` call instruction via a near +-2GB jump stub.
bool RedirectCallSite(uint8_t* callSite, void* newTarget, void** originalTargetOut = nullptr);

} // namespace eqol::hooks
