#pragma once
// Finds the programs of both vector units in a game's boot program, so that they can be compiled before the game starts them (PS2_VU_PREPARE=boot).
//
// Many games keep their vector code unpacked in the boot program, as the upload commands (VIF MPG) that they later send to the unit. A program can
// start at the head of an uploaded module and behind every end, jump and call: there the game goes on with the next start command, enters through a
// table of jumps, or comes back from a routine. No address is written down, so every edition of a disc works the same way. A game that packs its
// code, or builds it while it runs, needs another way.
//
// The method comes from my own ports (tools/vectors.py of Kaido Battle 2, Warm-Programs.py of Tokyo Xtreme Racer Zero).
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace ps2::vu::find {

inline constexpr std::size_t kMemory = 16384;  // bytes of code memory of vector unit 1

struct Module {
    std::uint32_t start;  // where the code goes in the unit's memory
    std::vector<std::uint8_t> code;
};

inline std::uint32_t word(std::span<const std::uint8_t> p, std::size_t at) {
    std::uint32_t w;
    std::memcpy(&w, p.data() + at, 4);
    return w;
}

struct Upload {
    std::size_t to, at, size;
};
// The upload command at this offset: where its code goes, where the code lies and how long it is.
inline std::optional<Upload> upload(std::span<const std::uint8_t> p, std::size_t at) {
    if (at > p.size() || p.size() - at < 4) return std::nullopt;
    const std::uint32_t w = word(p, at), count = w >> 16 & 255u;
    const Upload u{(w & 0xFFFFu) * std::size_t{8}, at + 4, (count ? count : 256u) * std::size_t{8}};
    if ((w >> 24 & 127u) != 0x4Au || u.to + u.size > kMemory || p.size() - u.at < u.size) return std::nullopt;
    return u;
}

// Data can look like an upload command. In vector code many instruction pairs do nothing in one half.
inline bool looks_like_code(std::span<const std::uint8_t> code) {
    std::size_t idle = 0;
    for (std::size_t i = 0; i + 8 <= code.size(); i += 8) {
        const std::uint32_t low = word(code, i), up = word(code, i + 4);
        idle += low == 0x8000033Cu || low == 0x80000000u || (up & 0x7FFFFFFu) == 0x2FFu;
    }
    return idle * 100 > code.size() / 8 * 8;
}

// Upload commands that follow each other without a gap in the unit's memory are one module.
inline std::vector<Module> modules(std::span<const std::uint8_t> p) {
    std::vector<Module> found;
    std::size_t at = 4;  // the code is aligned to 8 bytes, so its command lies 4 bytes before that
    while (at < p.size()) {
        auto part = upload(p, at);
        if (!part) {
            at += 8;
            continue;
        }
        Module m{static_cast<std::uint32_t>(part->to), {}};
        while (part && part->to == m.start + m.code.size()) {
            const auto code = p.subspan(part->at, part->size);
            m.code.insert(m.code.end(), code.begin(), code.end());
            at = part->at + part->size;
            while (p.size() - at >= 4 && word(p, at) == 0 && (at & 7) != 4) at += 4;  // a command that does nothing, up to the next aligned place
            part = upload(p, at);
        }
        at += (4 - at) & 7;
        if (looks_like_code(m.code)) found.push_back(std::move(m));
    }
    return found;
}

// Vector unit 0 gets its code by the same command, and nothing in the boot program says which unit it is for. Its memory holds 4 KB, and some instructions
// exist on unit 1 only: XGKICK, XTOP, WAITP, MFP and the elementary functions. Small code without any of them can be for either.
inline constexpr std::size_t kMemory0 = 4096;
inline bool fits_unit0(const Module &m) {
    if (m.start + m.code.size() > kMemory0) return false;
    for (std::size_t i = 0; i + 8 <= m.code.size(); i += 8) {
        const std::uint32_t low = word(m.code, i), kind = low & 0x7FFu;
        if (word(m.code, i + 4) >> 31 || low >> 25 != 0x40) continue;  // a number, or not of this group
        if (kind == 0x67C || kind == 0x6BC || kind == 0x6FC || (kind >= 0x73C && (kind & 0x3Cu) == 0x3Cu)) return false;
    }
    return true;
}

// The places of a module where a program can start, as addresses in the unit's memory.
inline std::vector<std::uint32_t> starts(const Module &m) {
    std::vector<std::uint32_t> places{m.start};
    for (std::size_t i = 0; i + 8 <= m.code.size(); i += 8) {
        const std::uint32_t low = word(m.code, i), up = word(m.code, i + 4), op = low >> 25;
        const bool jump = !(up >> 31) && (op == 0x20 || op == 0x21 || op == 0x24 || op == 0x25);  // B, BAL, JR, JALR; with bit 31 the lower half is a number
        if ((jump || (up >> 30 & 1u)) && i + 16 < m.code.size()) places.push_back(m.start + static_cast<std::uint32_t>(i + 16));  // behind the pair that still runs
    }
    return places;
}

}  // namespace ps2::vu::find
