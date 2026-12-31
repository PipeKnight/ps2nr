#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ps2 {

struct Cpu;

// At the start of the one function that looks at the depth values the game reads back into this piece of main memory (the translator's
// --late-depth): waits for values still on their way and puts them there. From the first call on, reading them back no longer waits (gs.cpp).
// With `step` there are two such places, at address and address + step, read back one after the other; one call takes the values of both.
void late_depth(std::uint32_t address, std::uint32_t bytes, std::uint32_t step = 0);

// The same for the first two WRC games, which read a row of 32 depth values into the scratchpad, look at one of them at once and store only that:
// whether it is 0 (SB) or the value itself (SW). PS2_LATE_SUN=PLACE,STORE,X,CODE[,CODE...] (hexadecimal): PLACE is where the row goes, STORE the
// instruction that stores the answer, X the distance from there to the x that was asked about (-8 is fine), and CODE all the places that touch an
// answer afterwards, none of them in a delay slot. The read returns at once, and the answer is worked out from the late values before the game goes
// on at one of the places. The translated code calls probe() at them: the live translator by itself, eerecomp with --probes.
struct LateSun {
    std::uint32_t place = 0, store = 0, x = 0;
    std::vector<std::uint32_t> code;  // STORE and the places; empty without the setting
    std::string text;                 // the setting: translations made with another one do not fit
};
const LateSun &late_sun();
// probe() at one of the addresses above, with the registers' lower words. False: another address.
bool late_sun_at(std::uint32_t pc, const Cpu &c);

// The same for Racing Battle: C1 Grand Prix. It copies up to 16 x 16 depth values of 16 bits from the sun's place, fills 512 bytes of main memory with
// 0xFF, reads the copy back into them, counts how many of the 256 are 1 (nothing drawn there) and stores that share as a float. It does all that at the
// end of a picture and uses only the share, in the next one. PS2_LATE_COUNT=PLACE,ANSWER,STORE,CODE[,CODE...] (hexadecimal): PLACE holds the address of
// the 512 bytes, ANSWER is where the share goes, STORE an instruction between the count and the store, with the share in f0, and CODE all the places
// where the game begins to count, uses the share or gives the 512 bytes back. No address may lie in a delay slot. --probes as above.
struct LateCount {
    std::uint32_t place = 0, answer = 0, store = 0;
    std::vector<std::uint32_t> code;  // empty without the setting
    std::string text;                 // the setting, as above
};
const LateCount &late_count();
bool late_count_at(std::uint32_t pc, Cpu &c);

// For the live translator: every address of both settings that calls probe(), and the settings' text ("" without one).
std::vector<std::uint32_t> late_probes();
std::string late_probes_text();

}
