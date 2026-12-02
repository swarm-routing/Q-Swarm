// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// swarm-core's protocol contract suite (testbench/swarm-contract-tests.h)
// run against Q-Swarm's core (#38 item 3), through a testbench adapter: the
// least a node needs to run QEnergyUpdater on the testbench's network.
//
// The adapter (test code, not the ns-3 adapter of v0.2.0):
//   - every node broadcasts a beacon, its encoded control header (Advertise),
//     each second plus a jitter of up to 0.1 s drawn from its IRng, so beacons
//     do not collide in lockstep and the seed reaches the air;
//   - node 0 sends a data packet toward the sink (the last node) every 0.5 s
//     from t = 2 s; each hop drops it when its hop limit is spent or it is
//     back at its origin, then picks the next hop by ChooseNextHop (the
//     previous hop excluded), applies Learn, and sends it on with its own
//     header, as [ZCX21] §5.2 has every packet carry it;
//   - a receiver decodes the header (a frame that fails is dropped) and hands
//     it to Hear; the energy port, when null, reads NaN, as "no evidence".
#include "q-swarm-header.h"
#include "q-swarm-updater.h"
#include "testbench/swarm-contract-tests.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>

namespace {

namespace sc = swarm::core;
namespace tb = swarm::core::testbench;
using qswarm::core::QEnergyUpdater;

enum class Kind : std::uint8_t { Beacon = 1, Data = 2 };

struct Msg {
    Kind kind = Kind::Beacon;
    sc::NodeAddress origin = sc::kInvalidAddress;  ///< data: the source
    int hopLimit = 0;                              ///< data: hops left
    std::vector<std::uint8_t> header;              ///< the sender's encoded header
};

constexpr int kNodes = 6;
constexpr sc::NodeAddress kSink = kNodes - 1;
constexpr sc::NodeAddress kSource = 0;
constexpr int kDataHopLimit = 16;
constexpr sc::Time kBeaconInterval = 1.0;
constexpr sc::Time kBeaconJitter = 0.1;
constexpr sc::Time kDataInterval = 0.5;
constexpr sc::Time kDataStart = 2.0;

/// The energy port of a node without one: no reading.
class NoEnergy final : public sc::IEnergy {
public:
    double residualEnergyFraction() const override {
        return std::numeric_limits<double>::quiet_NaN();
    }
};

class QSwarmNode final : public tb::INodeAdapter<Msg> {
public:
    QSwarmNode(tb::NodePorts<Msg>& ports, const tb::ContractProviders& providers)
        : ports_(ports), energy_(providers.energy != nullptr ? *providers.energy : noEnergy_),
          updater_(qswarm::core::Config{}, energy_, ports.rng(), ports.address() == kSink) {}

    void start() override {
        scheduleBeacon();
        if (ports_.address() == kSource) ports_.timers().schedule(kDataStart, [this] { source(); });
    }

    void receive(sc::NodeAddress from, const Msg& msg) override {
        if (msg.kind == Kind::Data && (msg.hopLimit <= 0 || msg.origin == ports_.address())) {
            return;  // spent, or back at its origin: dropped before anything changes
        }
        const auto h = qswarm::core::Decode(msg.header);
        if (!h || h->sender != from) return;
        updater_.Hear(h->sender, h->value, h->hops, h->residualFraction, ports_.clock().now());
        if (msg.kind == Kind::Data) forward(msg, from);
    }

private:
    std::vector<std::uint8_t> ownHeader() const {
        std::vector<std::uint8_t> out;
        qswarm::core::Encode(
            qswarm::core::Advertise(updater_, ports_.address(), energy_.residualEnergyFraction()),
            out);
        return out;
    }

    void scheduleBeacon() {
        const sc::Time delay = kBeaconInterval + kBeaconJitter * ports_.rng().uniform();
        ports_.timers().schedule(delay, [this] {
            updater_.Expire(ports_.clock().now());
            ports_.broadcast(Msg{Kind::Beacon, sc::kInvalidAddress, 0, ownHeader()});
            scheduleBeacon();
        });
    }

    void source() {
        forward(Msg{Kind::Data, ports_.address(), kDataHopLimit, {}}, sc::kInvalidAddress);
        ports_.timers().schedule(kDataInterval, [this] { source(); });
    }

    void forward(const Msg& msg, sc::NodeAddress previous) {
        if (updater_.IsSink()) return;  // delivered
        const sc::NodeAddress next = updater_.ChooseNextHop(previous);
        if (next == sc::kInvalidAddress) return;
        updater_.Learn(next);
        ports_.unicast(next, Msg{Kind::Data, msg.origin, msg.hopLimit - 1, ownHeader()});
    }

    tb::NodePorts<Msg>& ports_;
    NoEnergy noEnergy_;
    const sc::IEnergy& energy_;
    QEnergyUpdater updater_;
};

std::uint64_t Hash(const Msg& m) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&h](std::uint64_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            h ^= (v >> (8 * i)) & 0xFFu;
            h *= 0x100000001B3ull;
        }
    };
    mix(static_cast<std::uint8_t>(m.kind), 1);
    mix(static_cast<std::uint32_t>(m.origin), 4);
    mix(static_cast<std::uint32_t>(m.hopLimit), 4);
    for (const std::uint8_t b : m.header)
        mix(b, 1);
    return h;
}

}  // namespace

int main() {
    tb::ContractSpec<Msg> spec;
    spec.factory = [](tb::NodePorts<Msg>& p, const tb::ContractProviders& prov) {
        return std::make_unique<QSwarmNode>(p, prov);
    };
    spec.topology = tb::Topology::line(kNodes);
    spec.kindOf = [](const Msg& m) { return static_cast<std::uint8_t>(m.kind); };
    spec.payloadHash = Hash;
    // The suite hands every probe to node 1 from node 0, so the header names
    // node 0 as its sender; only Msg::origin changes between the probes, and
    // the self-loop probe reaches the origin check, not the sender check.
    spec.hopLimited = [](sc::NodeAddress origin, sc::NodeAddress /*dest*/, int hopLimit) {
        std::vector<std::uint8_t> header;
        qswarm::core::Encode(qswarm::core::Header{kSource, 0.0, qswarm::core::kUnknownHops,
                                                  qswarm::core::kNoEnergyReading},
                             header);
        return Msg{Kind::Data, origin, hopLimit, header};
    };
    const int failed = tb::runProtocolContract(spec);
    std::printf("%d failed\n", failed);
    return failed == 0 ? 0 : 1;
}
