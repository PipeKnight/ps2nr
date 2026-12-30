#pragma once
// Which disc is in the image, and whether this build is for it: ps2run --check-disc <image>, and a line in the log when a game starts from its image.
// It names what it finds and says what to do. It refuses nothing by itself: the setup decides with the exit code (docs/new-game.md, step 2).
#include "ps2/disc.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace ps2::host {

struct KnownDisc {
    std::string serial, boot, played;  // boot: the programs it starts by; played: the versions somebody has really played. Both "a, b"
};
struct KnownGame {
    std::string title;
    std::vector<KnownDisc> discs;
};

// The game and disc lines of the capability report (scripts/capabilities.py): the profile's list as the export wrote it.
inline KnownGame known_game(std::string_view report) {
    KnownGame game;
    while (!report.empty()) {
        const auto end = report.find('\n');
        std::string_view line = report.substr(0, end);
        report = end == std::string_view::npos ? std::string_view{} : report.substr(end + 1);
        std::vector<std::string> cells;
        for (std::size_t at = 0; at != std::string_view::npos;) {
            const auto tab = line.find('\t', at);
            cells.emplace_back(line.substr(at, tab == std::string_view::npos ? tab : tab - at));
            at = tab == std::string_view::npos ? tab : tab + 1;
        }
        if (cells.size() == 2 && cells[0] == "game") game.title = cells[1];
        if (cells.size() == 4 && cells[0] == "disc") {
            constexpr std::string_view played = "played: ";
            game.discs.push_back({cells[1], cells[2], cells[3].starts_with(played) ? cells[3].substr(played.size()) : std::string()});
        }
    }
    return game;
}

enum class DiscVerdict {
    played,      // on the list, and this version has been played
    untried,     // on the list, but nobody has played this edition or version
    unlisted,    // this build has no list (the engine itself, or a game without a profile)
    other,       // a PlayStation 2 disc of another game or edition
    incomplete,  // the image ends before its files do
    no_disc,     // no PlayStation 2 disc
};
constexpr const char *verdict_name(DiscVerdict v) {
    constexpr const char *names[] = {"played", "untried", "unlisted", "other", "incomplete", "no-disc"};
    return names[static_cast<int>(v)];
}
constexpr bool usable(DiscVerdict v) { return v == DiscVerdict::played || v == DiscVerdict::untried || v == DiscVerdict::unlisted; }

struct DiscCheck {
    DiscVerdict verdict = DiscVerdict::no_disc;
    std::string serial, version, text;
};

// An image in a form the engine cannot read, by its first bytes: what it is, or an empty text.
inline std::string other_form(const std::vector<std::uint8_t> &head) {
    const auto begins = [&](const char *with, std::size_t n) { return head.size() >= n && std::memcmp(head.data(), with, n) == 0; };
    if (begins("MComprHD", 8)) return "a CHD image";
    if (begins("CISO", 4)) return "a CSO image";
    if (begins("ZISO", 4)) return "a ZSO image";
    if (begins("\x00\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\x00", 12)) return "a raw image with 2352 bytes in each sector";
    if (begins("PK\x03\x04", 4) || begins("7z\xBC\xAF\x27\x1C", 6) || begins("Rar!", 4)) return "an archive that still has to be unpacked";
    return {};
}

// SLES_511.91 -> SLES-51191; anything else stays as it is
inline std::string serial_of(const std::string &boot) {
    if (boot.size() != 11 || boot[4] != '_' || boot[8] != '.') return boot;
    return boot.substr(0, 4) + "-" + boot.substr(5, 3) + boot.substr(9);
}

// whether list, "a, b", holds this one
inline bool one_of(const std::string &list, const std::string &one) {
    return !one.empty() && one.find(',') == std::string::npos && (", " + list + ",").find(", " + one + ",") != std::string::npos;
}

// Looks at the image that is open (ps2::disc::open).
inline DiscCheck check_disc(const KnownGame &game) {
    DiscCheck found;
    const std::string wanted = [&] {
        std::string all;
        for (const KnownDisc &d : game.discs) all += (all.empty() ? "" : ", ") + d.serial;
        return all;
    }();
    const std::string title = game.title.empty() ? "this game" : game.title;
    const std::uint64_t size = disc::image_size();
    std::vector<std::uint8_t> sector(disc::kSector);
    if (size < 17u * disc::kSector || !disc::read(16, 1, sector.data()) || std::memcmp(sector.data(), "\x01" "CD001", 6) != 0) {
        std::vector<std::uint8_t> head(disc::kSector);
        if (size) disc::read(0, 1, head.data());
        const std::string form = size ? other_form(head) : std::string();
        found.text = !size          ? "The image is empty."
                     : !form.empty() ? "This is " + form + ". Convert it to a plain .iso image with 2048 bytes in each sector first."
                                     : "This is no disc image that can be read here: it has no ISO 9660 file system.";
        return found;
    }
    const auto word = [&](std::size_t at) { std::uint32_t v; std::memcpy(&v, sector.data() + at, 4); return v; };
    const std::uint64_t whole = std::uint64_t{word(80)} * disc::kSector, files = disc::files_end();
    std::string volume(reinterpret_cast<const char *>(sector.data()) + 40, 32);
    volume.erase(std::find_if(volume.rbegin(), volume.rend(), [](char c) { return c != ' ' && c; }).base(), volume.end());
    for (char &c : volume)
        if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) c = '?';

    // SYSTEM.CNF: the boot program and the version
    std::string boot;
    bool first_console = false;
    if (const auto cnf = disc::find("SYSTEM.CNF"); cnf && !cnf->directory && cnf->size && cnf->size <= 64u << 10) {
        std::vector<std::uint8_t> bytes((cnf->size + disc::kSector - 1) / disc::kSector * disc::kSector);
        disc::read(cnf->sector, static_cast<std::uint32_t>(bytes.size() / disc::kSector), bytes.data());
        std::string text(reinterpret_cast<const char *>(bytes.data()), cnf->size);
        if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
        const auto trim = [](std::string s) {
            const auto from = s.find_first_not_of(" \t\r");
            return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(" \t\r") - from + 1);
        };
        for (std::size_t at = 0; at < text.size();) {
            const auto end = std::min(text.find('\n', at), text.size());
            const std::string line = text.substr(at, end - at);
            at = end + 1;
            const auto equal = line.find('=');
            if (equal == std::string::npos) continue;
            std::string key = trim(line.substr(0, equal)), value = trim(line.substr(equal + 1));
            for (char &c : key) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (key == "BOOT2" && boot.empty()) boot = value;
            if (key == "BOOT") first_console = true;
            if (key == "VER" && found.version.empty() && value.size() <= 8) found.version = value;
        }
        boot = boot.substr(boot.find_last_of("\\/:") + 1);  // npos + 1 is 0
        boot = trim(boot.substr(0, boot.find(';')));
        for (char &c : boot) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    found.serial = serial_of(boot);
    const std::string which = (boot.empty() ? "a disc" : found.serial + (found.version.empty() ? "" : ", version " + found.version)) +
                              (volume.empty() ? "" : " (\"" + volume + "\")");
    const auto megabytes = [](std::uint64_t bytes) { return std::to_string((bytes + (1u << 19)) >> 20) + " MB"; };
    // Before anything else: the end of a file can be missing on the right disc too, and then its name would only mislead.
    if (files > size) {
        found.verdict = DiscVerdict::incomplete;
        found.text = "The image ends too early: " + which + " has files up to " + megabytes(files) + ", the image is " + megabytes(size) +
                     " long. Copy the disc again, or wait until the copy or download is finished.";
        return found;
    }
    if (boot.empty()) {
        found.text = first_console ? "This is a PlayStation 1 disc. Only PlayStation 2 discs work here."
                                   : "This is no PlayStation 2 game disc: SYSTEM.CNF does not name a program to start.";
        return found;
    }
    const std::string shorter = whole > size ? " The image is " + (whole - size < 1u << 20 ? "less than 1 MB" : megabytes(whole - size)) + " shorter than the disc, but all files are there." : "";
    if (game.discs.empty()) {
        found.verdict = DiscVerdict::unlisted;
        found.text = "This is " + which + ". This build has no list of discs to compare it with." + shorter;
        return found;
    }
    const auto known = std::find_if(game.discs.begin(), game.discs.end(), [&](const KnownDisc &d) { return one_of(d.boot, boot); });
    if (known == game.discs.end()) {
        found.verdict = DiscVerdict::other;
        found.text = "This is " + which + ". " + title + " needs " + (game.discs.size() == 1 ? "" : "one of these discs: ") + wanted + ".";
        return found;
    }
    found.serial = known->serial;
    const bool played = one_of(known->played, found.version);
    found.verdict = played ? DiscVerdict::played : DiscVerdict::untried;
    found.text = title + ", " + known->serial + (found.version.empty() ? "" : ", version " + found.version) +
                 (played                  ? ": this version has been played."
                  : known->played.empty() ? ": nobody has played this edition yet. It may work; please say how far you get."
                                          : ": nobody has played this version yet, only " + known->played + ". It may work; please say how far you get.") +
                 shorter;
    return found;
}

}  // namespace ps2::host
