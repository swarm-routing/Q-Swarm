// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Q-Swarm's control header: what a node advertises to its neighbours, the
// routing knowledge of [ZCX21] §5.2 and Fig. 5 (docs/fidelity.md, rows
// "Routing knowledge exchange" and "Control header encoding"): the sender's
// ID, its V-value, its hop count to the sink (in place of depth) and its
// residual energy fraction. A receiver hands the fields to
// QEnergyUpdater::Hear.
//
// The wire format (golden rule 3), on swarm-core's swarm-wire.h, little-endian:
//
//   offset  0  u8   version        kHeaderVersion; any other value is a drop
//   offset  1  i32  sender         a NodeAddress; kInvalidAddress is a drop
//   offset  5  f64  value          V; must be finite
//   offset 13  u16  hops           to the sink; 0xFFFF is kUnknownHops
//   offset 15  f64  residual       e_res / e_ini in [0, 1], or the one quiet
//                                  NaN of kNoEnergyReading (no energy model)
//   offset 23  end: kHeaderSize bytes, nothing may follow
//
// Changing a field or its units bumps kHeaderVersion. The decoder fails
// closed: a short or long frame, a wrong version or a field out of its range
// is nullopt, and every frame it accepts re-encodes to the same bytes.
#ifndef Q_SWARM_HEADER_H
#define Q_SWARM_HEADER_H

#include "q-swarm-updater.h"
#include "swarm-types.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace qswarm::core {

/// The header's wire version, byte 0.
inline constexpr std::uint8_t kHeaderVersion = 0x01;
/// The encoded size: version, sender, value, hops, residual.
inline constexpr std::size_t kHeaderSize = 1 + 4 + 8 + 2 + 8;
/// The most hops the wire carries; 0xFFFF on the wire is kUnknownHops.
inline constexpr int kMaxWireHops = 0xFFFE;
/// The residual fraction of a node without an energy model: the one NaN the
/// wire carries (EnergyCost reads it as cost 0).
inline constexpr double kNoEnergyReading = std::numeric_limits<double>::quiet_NaN();

/// One advertisement. A plain value; Encode checks it, Decode builds it.
struct Header {
    swarm::core::NodeAddress sender = swarm::core::kInvalidAddress;
    double value = 0.0;
    int hops = kUnknownHops;
    double residualFraction = kNoEnergyReading;
};

/// True when `h` can go on the wire: a sender other than kInvalidAddress, a
/// finite value, hops kUnknownHops or in [0, kMaxWireHops], and a residual
/// fraction in [0, 1] or NaN (written as kNoEnergyReading).
bool IsValid(const Header& h) noexcept;

/// Appends the kHeaderSize bytes of `h` to `out`, with at most one
/// allocation; any NaN residual is written as kNoEnergyReading, so one header
/// has one encoding. Writes nothing and returns false when `h` is not valid.
bool Encode(const Header& h, std::vector<std::uint8_t>& out);

/// Parses untrusted `bytes`, exactly one header. nullopt on any short or
/// trailing byte, another version, or a field out of its range (IsValid; a
/// residual NaN other than kNoEnergyReading's bits too). It checks the frame
/// alone: that `sender` is the neighbour the frame came from is the
/// receiver's check (core/test/test-contract.cc makes it).
std::optional<Header> Decode(std::span<const std::uint8_t> bytes);

/// The header `node` advertises now as `self`: its V and hop count (a count
/// past kMaxWireHops as kUnknownHops), and `residualFraction` clamped to
/// [0, 1] (NaN as kNoEnergyReading).
Header Advertise(const QEnergyUpdater& node, swarm::core::NodeAddress self,
                 double residualFraction);

}  // namespace qswarm::core

#endif  // Q_SWARM_HEADER_H
