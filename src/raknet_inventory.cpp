// raknet_inventory.cpp — RakNet presence/feature inventory for any game binary.
//
// Scans a PE or ELF image for RakNet embed markers and reports:
//   - RakNet string hits, categorized (core / CC / stats / integration)
//   - RTTI type names (MSVC `.?AV...RakNet...@@` on PE, Itanium mangled
//     `N...RakNet...E` names on ELF)
//   - connection-lifecycle message identifiers (ID_CONNECTION_* etc.)
//   - subsystem presence: ReliabilityLayer, ReplicaManager, NatPunchthrough,
//     Router2, TCPInterface, FileListTransfer (absence = stripped to core)
//
// Works on stripped binaries — everything is string/RTTI based, no symbols.
// Verified on: RobloxPlayerBeta.exe 0.751.x (Windows x64, decrypted) and
// libroblox.so 2.750.2046 (Android x86_64 via Sober).
//
// Build: g++ -std=c++17 -O2 -o raknet_inventory raknet_inventory.cpp
// Usage: ./raknet_inventory <binary> [out.json]

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <regex>
#include <map>
#include <algorithm>

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <binary> [out.json]\n", argv[0]); return 1; }
    std::ifstream in(argv[1], std::ios::binary);
    std::string d((std::istreambuf_iterator<char>(in)), {});

    bool is_pe = d.size() > 0x40 && !memcmp(d.data(), "MZ", 2);
    bool is_elf = d.size() > 0x20 && !memcmp(d.data(), "\x7f""ELF", 4);
    printf("[*] %s: %zu bytes (%s)\n", argv[1], d.size(),
           is_pe ? "PE" : is_elf ? "ELF" : "unknown");

    // ---- categorized string scan ----
    struct Cat { const char* name; std::string rx; };
    std::vector<Cat> cats = {
        {"core",        "RakPeer|RakPeerInterface|BitStream|RakString"},
        {"congestion",  "CCRakNetBase|CCRakNetSlidingWindow"},
        {"reliability", "ReliabilityLayer|ReliabilityLayerCounters"},
        {"lifecycle",   "ID_CONNECTION_REQUEST_ACCEPTED|ID_CONNECTION_LOST|ID_DISCONNECTION_NOTIFICATION|ID_NEW_INCOMING_CONNECTION|ID_MAX_CONNECTIONS"},
        {"stats",       "RakNet Bandwidth|RakNet Ping|RakNet Time \\(roundtrip\\)|RakNet Socket"},
        {"integration", "RakNetConnection|RakNetClientConnection|RakNetFactory|RakNetIpv6Retry"},
        {"crypto",      "RakNetEarlyPublicKey|publicKey"},
        {"stripped-subs","ReplicaManager|FileListTransfer|NatPunchthrough|Router2|ConnectionGraph|TCPInterface|HTTPConnection|RakVoice"},
    };
    for (auto& c : cats) {
        std::regex rx(c.rx, std::regex::optimize);
        auto begin = std::sregex_iterator(d.begin(), d.end(), rx);
        int n = (int)std::distance(begin, std::sregex_iterator());
        printf("    %-12s %5d hits\n", c.name, n);
    }

    // ---- RTTI inventory (format-agnostic: printable runs containing RakNet) ----
    std::map<std::string,int> types;
    for (size_t o = 0; o + 6 < d.size(); ++o) {
        if (d[o] != '.' && d[o] != 'N') continue;
        if (d[o] == '.' && d.compare(o, 4, ".?AV") != 0) continue;
        size_t e = o;
        while (e < d.size() && e - o < 96 && (isalnum((unsigned char)d[e]) || d[e]=='_' || d[e]=='@' || d[o]=='.')) ++e;
        std::string run(d.substr(o, e-o));
        if (run.find("RakNet") == std::string::npos) continue;
        bool msvc = run.find('@') != std::string::npos;
        bool itanium = run.size() > 2 && run[0] == 'N' && isdigit((unsigned char)run[1]);
        if (!msvc && !itanium) continue;
        types[run]++;
    }
    printf("\n== RakNet RTTI types (%zu) ==\n", types.size());
    for (auto& [k, v] : types) printf("    %s\n", k.c_str());

    // ---- connection-lifecycle message identifiers ----
    std::vector<std::string> ids;
    for (size_t o = 0; o + 6 < d.size(); ++o) {
        if (d.compare(o, 3, "ID_") != 0) continue;
        size_t e = o;
        while (e < d.size() && e - o < 64 && (isalnum((unsigned char)d[e]) || d[e]=='_')) ++e;
        std::string id(d.substr(o, e-o));
        if (id.size() < 8) continue;
        if (id.find("CONNECTION") == std::string::npos &&
            id.find("NEW_INCOMING") == std::string::npos &&
            id.find("MAX_CONNECTIONS") == std::string::npos) continue;
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    printf("\n== connection-lifecycle message IDs (%zu) ==\n", ids.size());
    for (auto& i : ids) printf("    %s\n", i.c_str());

    if (argc > 2) {
        std::ofstream js(argv[2]);
        js << "{\"binary\": \"" << argv[1] << "\", \"pe\": " << is_pe
           << ", \"elf\": " << is_elf << ", \"types\": {";
        bool first = true;
        for (auto& [k, v] : types) { if (!first) js << ","; js << "\"" << k << "\":" << v; first = false; }
        js << "}, \"message_ids\": [";
        first = true;
        for (auto& i : ids) { if (!first) js << ","; js << "\"" << i << "\""; first = false; }
        js << "]}\n";
        printf("[*] wrote %s\n", argv[2]);
    }
    return 0;
}
