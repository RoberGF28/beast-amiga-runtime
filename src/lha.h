// Reads .lha archives (header levels 0-2; methods -lh0-, -lhd-, -lh4- to -lh7-).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct LhaFile {
    std::string name;               // '/' separated
    std::vector<uint8_t> data;
    bool crcOk = false;
};

bool readLha(const std::vector<uint8_t>& archive, std::vector<LhaFile>& out, std::string& err);
