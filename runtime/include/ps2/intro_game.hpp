#pragma once
// The game's adapter for ps2/intro.hpp, which includes this file. This one is empty: F1 and the start window do not offer the choice then.
// A profile replaces it, sets adapter to true, and skips the films where ps2::intro::wanted() says so. What it has to keep to:
//   - Only films that the player could skip by a button, or that the game never needs: what the game loads or sets up behind a film has to happen.
//   - The first start with an empty memory card comes to the same menu as without this, and so does a start with a full one.
//   - Recognise the place by the game's code or by the film's name, never by an address alone: another edition has other addresses.
//   - It changes what the game does, so a recording plays back only with the choice that it was made with.
namespace ps2::intro::game {
inline constexpr bool adapter = false;
}  // namespace ps2::intro::game
