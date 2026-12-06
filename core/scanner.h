#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace eqol::scanner {

struct CodeRange {
    uint8_t* imageBase = nullptr;
    size_t imageSize = 0;
    uint8_t* textStart = nullptr;
    uint8_t* textEnd = nullptr;
    uint32_t timestamp = 0;
};

// Inspects the main executable (enshrouded.exe) PE headers and caches .text bounds.
bool Init();
const CodeRange& GetMainModule();

// Searches [start, end) for an IDA-style pattern ("48 89 5C ?? 08").
std::vector<uint8_t*> FindAll(uint8_t* start, uint8_t* end, const char* pattern, size_t maxMatches = 8);
uint8_t* FindUnique(uint8_t* start, uint8_t* end, const char* pattern);

// Convenience wrappers over main module .text section.
std::vector<uint8_t*> FindAllInText(const char* pattern, size_t maxMatches = 8);
uint8_t* FindUniqueInText(const char* pattern);

// Resolves a 5-byte `E8 rel32` call instruction to its destination address.
uint8_t* ResolveCallTarget(const uint8_t* callSite);

// Resolves a RIP-relative instruction operand: nextInstr + *(int32_t*)(instr + dispOffset).
uint8_t* ResolveRipRelative(const uint8_t* instr, size_t dispOffset, size_t instrLength);

} // namespace eqol::scanner
