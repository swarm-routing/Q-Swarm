// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// The control header (golden rule 3): the layout, a deterministic roundtrip,
// every malformed frame rejected, and a seeded fuzz over random and mutated
// frames.
#include "q-swarm-header.h"
#include "q-swarm-test.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace qswarm::core::test {

namespace {

std::vector<std::uint8_t> Bytes(const Header& h) {
    std::vector<std::uint8_t> out;
    Encode(h, out);
    return out;
}

bool SameBits(double a, double b) {
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

bool Same(const Header& a, const Header& b) {
    return a.sender == b.sender && SameBits(a.value, b.value) && a.hops == b.hops &&
           SameBits(a.residualFraction, b.residualFraction);
}

}  // namespace

void TestHeaderLayout(Checker& c) {
    // sender 0x01020304, V = -1.5, 3 hops, residual 0.25: little-endian
    const std::vector<std::uint8_t> want{
        0x01,                                            // version
        0x04, 0x03, 0x02, 0x01,                          // sender
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0xBF,  // -1.5
        0x03, 0x00,                                      // hops
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xD0, 0x3F,  // 0.25
    };
    const auto got = Bytes(Header{0x01020304, -1.5, 3, 0.25});
    c.Expect(got == want, "the bytes follow the documented layout");
    c.Expect(got.size() == kHeaderSize, "kHeaderSize bytes");

    const auto unknown = Bytes(Header{7, 0.0, kUnknownHops, kNoEnergyReading});
    c.Expect(unknown.size() == kHeaderSize && unknown[13] == 0xFF && unknown[14] == 0xFF,
             "kUnknownHops is 0xFFFF on the wire");

    std::vector<std::uint8_t> prefix{0xAA};
    c.Expect(Encode(Header{7, 0.0, 1, 1.0}, prefix) && prefix.size() == 1 + kHeaderSize &&
                 prefix[0] == 0xAA,
             "Encode appends after what the buffer holds");
}

void TestHeaderRoundtrip(Checker& c) {
    const std::vector<Header> cases{
        {0, 0.0, 0, 1.0},
        {1, -2.25, 1, 0.0},
        {std::numeric_limits<std::int32_t>::max(), -15.0, kMaxWireHops, 0.5},
        {std::numeric_limits<std::int32_t>::min(), 3.0, kUnknownHops, kNoEnergyReading},
        {42, -0.0, 17, 0.123456789},
        {42, std::numeric_limits<double>::denorm_min(), 2, 1e-300},
    };
    for (const Header& h : cases) {
        const auto bytes = Bytes(h);
        const auto back = Decode(bytes);
        c.Expect(back.has_value() && Same(*back, h),
                 "roundtrip, sender " + std::to_string(h.sender));
        c.Expect(back.has_value() && Bytes(*back) == bytes,
                 "re-encodes to the same bytes, sender " + std::to_string(h.sender));
    }
    // any NaN residual goes on the wire as kNoEnergyReading
    const auto otherNan = Bytes(Header{5, 0.0, 1, -std::numeric_limits<double>::quiet_NaN()});
    const auto back = Decode(otherNan);
    c.Expect(back.has_value() && SameBits(back->residualFraction, kNoEnergyReading),
             "a NaN residual is written as kNoEnergyReading");
}

void TestHeaderRejectsInvalid(Checker& c) {
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const std::vector<std::pair<Header, const char*>> bad{
        {{swarm::core::kInvalidAddress, 0.0, 1, 1.0}, "kInvalidAddress"},
        {{1, nan, 1, 1.0}, "a NaN value"},
        {{1, inf, 1, 1.0}, "an infinite value"},
        {{1, 0.0, -2, 1.0}, "negative hops"},
        {{1, 0.0, kMaxWireHops + 1, 1.0}, "hops past kMaxWireHops"},
        {{1, 0.0, 1, 1.5}, "a residual above 1"},
        {{1, 0.0, 1, -0.1}, "a negative residual"},
        {{1, 0.0, 1, inf}, "an infinite residual"},
    };
    for (const auto& [h, what] : bad) {
        std::vector<std::uint8_t> out{0x55};
        c.Expect(!IsValid(h), std::string("not valid: ") + what);
        c.Expect(!Encode(h, out) && out.size() == 1, std::string("not written: ") + what);
    }
}

void TestHeaderDecodeFailsClosed(Checker& c) {
    const auto good = Bytes(Header{9, -1.0, 4, 0.75});
    c.Expect(Decode(good).has_value(), "the control frame decodes");
    for (std::size_t n = 0; n < good.size(); ++n) {
        c.Expect(!Decode(std::span(good).first(n)).has_value(),
                 "a frame cut to " + std::to_string(n) + " bytes is a drop");
    }
    auto longer = good;
    longer.push_back(0);
    c.Expect(!Decode(longer).has_value(), "a trailing byte is a drop");
    for (const std::uint8_t v : std::vector<std::uint8_t>{0x00, 0x02, 0xFF}) {
        auto other = good;
        other.at(0) = v;
        c.Expect(!Decode(other).has_value(), "version " + std::to_string(v) + " is a drop");
    }
    auto invalidSender = good;
    for (std::size_t i = 1; i <= 4; ++i)
        invalidSender[i] = 0xFF;  // -1
    c.Expect(!Decode(invalidSender).has_value(), "sender kInvalidAddress is a drop");

    auto put64 = [](std::vector<std::uint8_t> b, std::size_t at, std::uint64_t v) {
        for (std::size_t i = 0; i < 8; ++i)
            b[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
        return b;
    };
    const auto inf = std::bit_cast<std::uint64_t>(std::numeric_limits<double>::infinity());
    c.Expect(!Decode(put64(good, 5, inf)).has_value(), "an infinite value is a drop");
    c.Expect(!Decode(put64(good, 15, std::bit_cast<std::uint64_t>(2.0))).has_value(),
             "a residual above 1 is a drop");
    const std::uint64_t otherNan = std::bit_cast<std::uint64_t>(kNoEnergyReading) | 1u;
    c.Expect(std::isnan(std::bit_cast<double>(otherNan)) &&
                 !Decode(put64(good, 15, otherNan)).has_value(),
             "a residual NaN other than kNoEnergyReading is a drop");
}

void TestHeaderFuzz(Checker& c) {
    // Seeded (golden rule 5): the same frames on every run. Random frames of
    // every length near kHeaderSize, then single-byte mutations of valid ones.
    SeededRng rng(0x51D3);
    auto byte = [&] { return static_cast<std::uint8_t>(rng.uniformInt(256)); };
    int accepted = 0;
    int mismatched = 0;
    auto check = [&](const std::vector<std::uint8_t>& frame) {
        const auto h = Decode(frame);
        if (!h) return;
        ++accepted;
        if (!IsValid(*h) || Bytes(*h) != frame) ++mismatched;
    };
    for (int i = 0; i < 20000; ++i) {
        std::vector<std::uint8_t> frame(
            static_cast<std::size_t>(rng.uniformInt(static_cast<int>(2 * kHeaderSize))));
        for (auto& b : frame)
            b = byte();
        if (!frame.empty() && rng.uniformInt(2) == 0) frame[0] = kHeaderVersion;
        check(frame);
    }
    for (int i = 0; i < 20000; ++i) {
        const Header h{rng.uniformInt(1000), -3.0 * rng.uniform(), rng.uniformInt(32) - 1,
                       rng.uniform()};
        auto frame = Bytes(h);
        frame[static_cast<std::size_t>(rng.uniformInt(static_cast<int>(kHeaderSize)))] = byte();
        check(frame);
    }
    c.Expect(accepted > 0, "the fuzz reaches accepted frames");
    c.Expect(mismatched == 0, "every accepted frame is valid and re-encodes to the same bytes (" +
                                  std::to_string(mismatched) + " did not)");
}

void TestHeaderAdvertise(Checker& c) {
    FixedEnergy energy(1.0);
    SeededRng rng(1);
    QEnergyUpdater node(Config{}, energy, rng);
    Header h = Advertise(node, 3, kNoEnergyReading);
    c.Expect(h.sender == 3 && h.hops == kUnknownHops && h.value == Config{}.initialQ,
             "a node that knows no route advertises kUnknownHops and initialQ");
    node.Hear(1, -0.5, 2, 1.0, 0.0);
    node.Learn(1);
    h = Advertise(node, 3, 1.7);
    c.Expect(h.hops == 3 && h.value == node.Value() && h.residualFraction == 1.0,
             "V, 1 + the neighbour's hops, and the residual clamped to 1");
    const auto back = Decode(Bytes(h));
    c.Expect(back.has_value() && Same(*back, h), "an advertisement roundtrips");

    QEnergyUpdater far(Config{}, energy, rng);
    far.Hear(1, 0.0, kMaxWireHops, 1.0, 0.0);
    c.Expect(Advertise(far, 4, 0.5).hops == kUnknownHops,
             "a hop count past kMaxWireHops is advertised as kUnknownHops");

    // what a receiver does with it: QEnergyUpdater::Hear takes the fields
    QEnergyUpdater rx(Config{}, energy, rng);
    rx.Hear(back->sender, back->value, back->hops, back->residualFraction, 1.0);
    c.Expect(rx.neighbours().size() == 1 && rx.neighbours()[0].address == 3 && rx.HopsToSink() == 4,
             "the decoded fields feed Hear");
}

}  // namespace qswarm::core::test
