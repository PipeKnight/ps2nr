#pragma once

// The SDK exporter supplies the game's own identity. A plain backend build
// has no disc identity and must not accept another game's achievement set.
#define PS2_RA_AGENT "PS2NRRecomp"
#define PS2_RA_MATCH(id, name) false
