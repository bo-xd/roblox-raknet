# roblox-raknet

technical notes + a scanner for **raknet inside the roblox client** — the
transport layer under roblox's own protocol, present in both the windows
client and the android client (sober).

## TL;DR

roblox embedded raknet as its UDP packet transport, stripped it down to the
core (no replica manager, no NAT punchthrough, no TCP helpers), wrapped it in
`RBX::Network`, patched the congestion control, and put their own encrypted
protocol on top. raknet handles reliability, ordering, acks and congestion
control; everything above it is roblox's.

## what's compiled in (verified both platforms)

| subsystem | windows 0.751 | android 2.750 | evidence |
|---|---|---|---|
| core (RakPeer, BitStream) | ✅ | ✅ | RTTI + 50+ string hits |
| congestion control (CCRakNetSlidingWindow + 2) | ✅ | ✅ | RTTI |
| reliability layer | ✅ | ✅ | 4 string sites |
| connection lifecycle IDs | ✅ | ✅ | `ID_CONNECTION_REQUEST_ACCEPTED`, `ID_CONNECTION_LOST`, `ID_DISCONNECTION_NOTIFICATION`, `ID_NEW_INCOMING_CONNECTION`, `ID_MAX_CONNECTIONS` |
| stats | ✅ | ✅ | bandwidth/ping/roundtrip format strings |
| **roblox integration layer** | ✅ | ✅ | see below |
| replica manager / file transfer / nat punch / router / tcp helpers | ❌ stripped | ❌ stripped | zero string hits |

**roblox's integration classes** (RTTI, both platforms):

```
windows:  RBX::Network::RakNetConnection · RBX::Network::RakNetClientConnection
          RBX::NetworkBase::RakNetFactory · RBX::Network::RakNetIpv6Retry::{Host,Commands}
android:  RBX::Network::RakNetConnection · RBX::Network::RakNetClientConnection
          RBX::NetworkBase::RakNetFactory
```

## roblox's modifications (vs stock raknet 4.x)

- **congestion control patched**: the ACK-failure path adapts
  `maxDatagramPayload` dynamically (`"RakNet ACKs failed. Increasing
  maxDatagramPayload ({}) by {}"`) — not stock 4.081 behavior, which works
  from fixed MTU. `CCRakNetSlidingWindow2` (the newer CC) is compiled in
  alongside the original.
- **key exchange config embedded**: `RakNetEarlyPublicKey` — a JSON template
  (`{"versions":[{"id":5,"value":"%s",...}]}`) for transport public-key
  rotation. windows builds also carry `RBX::Security::EarlyAuthData`.
- **live tuning strings**: `RakNet BCS/BSC Queue Time` — queue-time
  instrumentation added to the send path.
- ipv6 fallback: `RakNetIpv6Retry` — roblox-added connection retry logic.

## platform parity

windows (`RobloxPlayerBeta.exe` 0.751.x) and android (`libroblox.so`
2.750.2046 via sober) carry **identical** raknet strings and class sets —
same shared engine source, so transport-level research transfers across
platforms. example inventories for both are in `examples/`.

## what this means for packet analysis

the wire format is raknet-framed: datagrams with raknet message identifiers
(the connection lifecycle IDs listed above are in the binary via the
compiled-in string table), reliability layers on top, then roblox's own
payload. treat upstream raknet source (4.x) as a map for framing and the
reliability layer — but expect roblox's CC modifications and their custom
payload format above `ID_USER_PACKET_ENUM`.

## examples

runnable code:

```
examples/raknet_scan_minimal.cpp  the 30-line "does this game embed raknet" check
examples/datagram_parse.cpp       raknet datagram framing, parsed by hand
```

```bash
g++ -O2 -o scan examples/raknet_scan_minimal.cpp
./scan libroblox.so   # or any game binary
```

the full inventory scanner (RTTI types + message IDs, JSON out) is
`src/raknet_inventory.cpp` — same zero dependencies.

## license

MIT — see LICENSE.
