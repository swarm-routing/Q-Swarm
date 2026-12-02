// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// The control header's codec (q-swarm-header.h), on swarm-core's wire helpers.
#include "q-swarm-header.h"

#include "swarm-wire.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace qswarm::core {

namespace {

constexpr std::uint16_t kWireUnknownHops = 0xFFFF;

bool IsNoEnergyReading(double v) noexcept {
    return std::bit_cast<std::uint64_t>(v) == std::bit_cast<std::uint64_t>(kNoEnergyReading);
}

}  // namespace

bool IsValid(const Header& h) noexcept {
    return h.sender != swarm::core::kInvalidAddress && std::isfinite(h.value) &&
           (h.hops == kUnknownHops || (h.hops >= 0 && h.hops <= kMaxWireHops)) &&
           (std::isnan(h.residualFraction) ||
            (h.residualFraction >= 0.0 && h.residualFraction <= 1.0));
}

bool Encode(const Header& h, std::vector<std::uint8_t>& out) {
    if (!IsValid(h)) return false;
    swarm::core::WireWriter w(out);
    w.reserve(kHeaderSize);
    w.version(kHeaderVersion);
    w.i32(h.sender);
    w.f64(h.value);
    w.u16(h.hops == kUnknownHops ? kWireUnknownHops : static_cast<std::uint16_t>(h.hops));
    w.f64(std::isnan(h.residualFraction) ? kNoEnergyReading : h.residualFraction);
    return true;
}

std::optional<Header> Decode(std::span<const std::uint8_t> bytes) {
    // the size first, in O(1): a frame of any other length is never read
    if (bytes.size() != kHeaderSize) return std::nullopt;
    swarm::core::WireReader r(bytes);
    if (!r.expectVersion(kHeaderVersion)) return std::nullopt;
    Header h;
    h.sender = r.i32();
    h.value = r.f64();
    const std::uint16_t hops = r.u16();
    h.hops = hops == kWireUnknownHops ? kUnknownHops : static_cast<int>(hops);
    h.residualFraction = r.f64();
    if (!r.atEnd() || !IsValid(h)) return std::nullopt;
    if (std::isnan(h.residualFraction) && !IsNoEnergyReading(h.residualFraction)) {
        return std::nullopt;
    }
    return h;
}

Header Advertise(const QEnergyUpdater& node, swarm::core::NodeAddress self,
                 double residualFraction) {
    const int hops = node.HopsToSink();
    const double residual =
        std::isnan(residualFraction) ? kNoEnergyReading : std::clamp(residualFraction, 0.0, 1.0);
    return Header{self, node.Value(), hops > kMaxWireHops ? kUnknownHops : hops, residual};
}

}  // namespace qswarm::core
