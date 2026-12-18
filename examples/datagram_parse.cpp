// datagram_parse.cpp — what a raknet-framed datagram looks like on the wire,
// illustrated with a mock packet. raknet datagrams start with a MessageID
// byte (the enum values in the kick/connection tables), followed by
// structure fields read through BitStream (little-endian, sequential).
//
// this example parses a mock datagram the way raknet's ReliabilityLayer
// would: header bits -> sequence number -> payload. use it as the template
// for a roblox packet dissector: roblox payloads above ID_USER_PACKET_ENUM
// are roblox's own format, but the framing underneath is raknet's.
//
// build: g++ -std=c++17 -O2 -o datagram_parse datagram_parse.cpp

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

// raknet datagram header flags (from the open-source raknet source)
enum DatagramHeaderFlags : uint8_t {
    VALID_FLAG          = 0x80,   // datagram is valid
    IS_ACK              = 0x40,
    IS_NAK              = 0x20,
    HAS_SPLIT_PACKET    = 0x10,
};

// message IDs seen in the client's string table (connection lifecycle)
enum MessageID : uint8_t {
    ID_CONNECTED_PING               = 0x00,
    ID_UNCONNECTED_PING             = 0x01,
    ID_CONNECTION_REQUEST           = 0x09,
    ID_CONNECTION_REQUEST_ACCEPTED  = 0x10,
    ID_DISCONNECTION_NOTIFICATION   = 0x15,
    ID_CONNECTION_LOST              = 0x16,
    ID_USER_PACKET_ENUM             = 0x86,   // roblox payloads live above here
};

struct DatagramView {
    uint8_t flags;
    uint32_t sequence;
    bool is_ack, is_nak, has_split;
};

static bool parse_datagram(const uint8_t* p, size_t len, DatagramView& out) {
    if (len < 5 || !(p[0] & VALID_FLAG)) return false;
    out.flags = p[0];
    out.is_ack = !!(p[0] & IS_ACK);
    out.is_nak = !!(p[0] & IS_NAK);
    out.has_split = !!(p[0] & HAS_SPLIT_PACKET);
    // 3-byte big-endian sequence number (raknet's wire format)
    out.sequence = (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    return true;
}

int main() {
    // mock datagram: valid flag + sequence 0x123456 + a user payload
    std::vector<uint8_t> pkt = { VALID_FLAG, 0x12, 0x34, 0x56,
                                 ID_USER_PACKET_ENUM,
                                 0xDE, 0xAD, 0xBE, 0xEF };
    DatagramView v;
    if (!parse_datagram(pkt.data(), pkt.size(), v)) {
        printf("not a datagram\n"); return 1;
    }
    printf("flags      : %02x (ack=%d nak=%d split=%d)\n",
           v.flags, v.is_ack, v.is_nak, v.has_split);
    printf("sequence   : %u\n", v.sequence);
    printf("payload[0] : %02x", pkt[4]);
    printf("  (>= ID_USER_PACKET_ENUM(0x%02x) -> roblox's own format)\n",
           ID_USER_PACKET_ENUM);

    // the rest of the payload is roblox's custom protocol — the raknet
    // framing ends here. everything above ID_USER_PACKET_ENUM is theirs.
    printf("roblox payload bytes:");
    for (size_t i = 5; i < pkt.size(); ++i) printf(" %02x", pkt[i]);
    printf("\n");
    return 0;
}
