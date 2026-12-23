// Redraws the Amiga's screen in high resolution: edges become clean lines at their real angle,
// and neighbouring shades run into each other, instead of every pixel growing into a block.
#pragma once
#include <cstdint>
#include <vector>

// src: w x h Amiga pixels, each two hires pixels wide in the frame buffer. out: w*n x h*n.
void hires(const uint32_t* src, int pitch, int w, int h, int n, std::vector<uint32_t>& out);
