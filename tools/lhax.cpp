// Development helper: lists an .lha, and unpacks it into a folder if one is given.
#include "../src/lha.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
int main(int c, char** v) {
    if (c < 2) return 1;
    std::ifstream f(v[1], std::ios::binary);
    std::vector<uint8_t> d{std::istreambuf_iterator<char>(f), {}};
    std::vector<LhaFile> l; std::string e;
    if (!readLha(d, l, e)) { printf("error: %s\n", e.c_str()); return 1; }
    for (auto& x : l) {
        printf("%8zu %s %s\n", x.data.size(), x.crcOk ? "ok " : "BAD", x.name.c_str());
        if (c > 2 && x.name.find("..") == std::string::npos && x.name.find(':') == std::string::npos && x.name[0] != '/') {
            auto p = std::filesystem::path(v[2]) / x.name;
            std::filesystem::create_directories(p.parent_path());
            std::ofstream(p, std::ios::binary).write((const char*)x.data.data(), x.data.size());
        }
    }
}
