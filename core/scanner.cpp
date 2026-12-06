#include "core/scanner.h"

#include <windows.h>
#include <cstdlib>
#include <cstring>

namespace eqol::scanner {

namespace {

CodeRange g_main{};

struct ParsedPattern {
    uint8_t bytes[128]{};
    uint8_t mask[128]{};
    size_t length = 0;
};

bool ParsePattern(const char* text, ParsedPattern& out) {
    out.length = 0;
    if (!text) return false;
    while (*text) {
        if (*text == ' ' || *text == '\t') {
            ++text;
            continue;
        }
        if (out.length >= sizeof(out.bytes) || !text[1]) {
            return false;
        }
        if (text[0] == '?' && text[1] == '?') {
            out.bytes[out.length] = 0;
            out.mask[out.length] = 0;
        } else {
            char hex[3] = {text[0], text[1], 0};
            char* end = nullptr;
            out.bytes[out.length] = static_cast<uint8_t>(std::strtoul(hex, &end, 16));
            if (end != hex + 2) return false;
            out.mask[out.length] = 1;
        }
        ++out.length;
        text += 2;
    }
    return out.length > 0;
}

bool MatchesAt(const uint8_t* at, const ParsedPattern& pat) {
    for (size_t i = 0; i < pat.length; ++i) {
        if (pat.mask[i] && at[i] != pat.bytes[i]) {
            return false;
        }
    }
    return true;
}

} // namespace

bool Init() {
    auto* image = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
    if (!image) return false;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    g_main.imageBase = image;
    g_main.imageSize = nt->OptionalHeader.SizeOfImage;
    g_main.timestamp = nt->FileHeader.TimeDateStamp;

    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
        if (std::memcmp(sec->Name, ".text", 5) == 0) {
            g_main.textStart = image + sec->VirtualAddress;
            g_main.textEnd = g_main.textStart + sec->Misc.VirtualSize;
            return true;
        }
    }
    return false;
}

const CodeRange& GetMainModule() { return g_main; }

std::vector<uint8_t*> FindAll(uint8_t* start, uint8_t* end, const char* pattern, size_t maxMatches) {
    std::vector<uint8_t*> hits;
    ParsedPattern pat;
    if (!start || !end || !ParsePattern(pattern, pat)) return hits;
    if (static_cast<size_t>(end - start) < pat.length) return hits;

    uint8_t* limit = end - pat.length;
    const uint8_t first = pat.bytes[0];
    const bool checkFirst = pat.mask[0] != 0;

    for (uint8_t* at = start; at <= limit; ++at) {
        if (checkFirst && *at != first) continue;
        if (MatchesAt(at, pat)) {
            hits.push_back(at);
            if (hits.size() >= maxMatches) break;
        }
    }
    return hits;
}

uint8_t* FindUnique(uint8_t* start, uint8_t* end, const char* pattern) {
    auto hits = FindAll(start, end, pattern, 2);
    return hits.size() == 1 ? hits[0] : nullptr;
}

std::vector<uint8_t*> FindAllInText(const char* pattern, size_t maxMatches) {
    return FindAll(g_main.textStart, g_main.textEnd, pattern, maxMatches);
}

uint8_t* FindUniqueInText(const char* pattern) {
    return FindUnique(g_main.textStart, g_main.textEnd, pattern);
}

uint8_t* ResolveCallTarget(const uint8_t* callSite) {
    if (!callSite || callSite[0] != 0xE8) return nullptr;
    int32_t disp = 0;
    std::memcpy(&disp, callSite + 1, sizeof(disp));
    return const_cast<uint8_t*>(callSite + 5 + disp);
}

uint8_t* ResolveRipRelative(const uint8_t* instr, size_t dispOffset, size_t instrLength) {
    if (!instr) return nullptr;
    int32_t disp = 0;
    std::memcpy(&disp, instr + dispOffset, sizeof(disp));
    return const_cast<uint8_t*>(instr + instrLength + disp);
}

} // namespace eqol::scanner
