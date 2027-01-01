#pragma once
// The game's adapter for ps2/wide.hpp, which includes this file. This one is empty: a game without an adapter keeps its 4:3 camera.
// A profile replaces it. It has to say:
//   adapter       true
//   centre        the middle of the picture in pixels of the game's frame
//   tick          every vblank: finds the camera in the game's memory, widens it to `target` and says so in `active`, or puts `active` back to
//                 `original` when it does not find it. The player can switch the wide camera off at any time: a changed value in memory goes
//                 back then, so follow wish() and not `target`, and after a quick load (after_load) a changed value from the save too. A camera that the translated code widens sets `active` there, and `remaining`.
//   flat          whether a shape belongs to the flat layer, which keeps its form
//   clips         whether a scissor around such a shape has to move with it
// Recognise the camera by its values or by the code that uses it, never by an address alone: another edition has other addresses, and
// has to keep its 4:3 picture then.
namespace ps2::wide::game {
inline constexpr bool adapter = false;
inline constexpr int centre = 320;
inline void tick(unsigned char *, unsigned) {}
template <class Shape>
inline bool flat(const Shape &) { return false; }
inline bool clips(unsigned, unsigned) { return false; }
}  // namespace ps2::wide::game
