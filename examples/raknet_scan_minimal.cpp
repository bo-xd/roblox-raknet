// raknet_scan_minimal.cpp — the smallest possible "does this game embed
// raknet, and what's left of it" check. Condensed from src/raknet_inventory.
//
// logic: raknet survives stripping through its strings and RTTI names.
// categorize the hits and you can tell whether the game ships the full
// raknet (replica manager, nat punchthrough, ...) or just the core UDP
// transport — and whether it's wrapped by an integration layer.
//
// build: g++ -std=c++17 -O2 -o raknet_scan_minimal raknet_scan_minimal.cpp
// run:   ./raknet_scan_minimal <any game binary>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <binary>\n", argv[0]); return 1; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) return 1;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    std::vector<char> d(sz);
    fread(d.data(), 1, sz, f); fclose(f);

    auto count = [&](const char* s) {
        int n = 0;
        for (long o = 0; o + strlen(s) < sz; ++o)
            if (!memcmp(d.data()+o, s, strlen(s))) ++n;
        return n;
    };

    struct { const char* name; const char* marker; const char* meaning; } checks[] = {
        {"core transport",  "RakPeer",          "raknet is the live transport"},
        {"bitstream",       "BitStream",        "packet serialization present"},
        {"congestion ctrl", "CCRakNetSlidingWindow", "modern CC compiled in"},
        {"reliability",     "ReliabilityLayer", "reliability layer present"},
        {"replica mgr",     "ReplicaManager",   "object replication (often stripped)"},
        {"nat punch",       "NatPunchthrough",  "NAT helper (often stripped)"},
        {"tcp interface",   "TCPInterface",     "TCP helper (often stripped)"},
    };
    printf("[*] %s (%ld KB)\n", argv[1], sz/1024);
    for (auto& c : checks)
        printf("    %-16s %4d hits  %s\n", c.name, count(c.marker), c.meaning);

    // integration layer: look for the game's own namespace wrapping raknet
    // (roblox example: RBX::Network::RakNetConnection -> mangled
    //  "N3RBX7Network16RakNetConnectionE" on elf, ".?AVRakNetConnection@Network@RBX@@" on pe)
    const char* wraps[] = {"RakNetConnection", "RakNetFactory", "RakNetWrapper"};
    for (auto* w : wraps) {
        int n = count(w);
        if (n) printf("    integration      %4d hits  ('%s' — the game wraps raknet)\n", n, w);
    }
    return 0;
}
