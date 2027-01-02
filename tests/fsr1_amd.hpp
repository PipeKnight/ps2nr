// AMD's FSR 1 on the processor (tests/fsr1_amd.cpp). Pictures: one word a pixel, red in the low byte.
#pragma once

#include <cstdint>
#include <vector>

void amd_easu(const std::vector<std::uint32_t> &picture, int width, int height, int out_width, int out_height, std::vector<std::uint32_t> &out);
void amd_rcas(const std::vector<std::uint32_t> &picture, int width, int height, float stops, std::vector<std::uint32_t> &out);
