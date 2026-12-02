// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// The package version the library was built as, for a consumer to check which
// q-swarm-core it linked (core/test/consumer-package prints it).
#ifndef Q_SWARM_VERSION_H
#define Q_SWARM_VERSION_H

#include <string_view>

namespace qswarm::core {

/// The q-swarm-core package version this library was built as: the CMake
/// cache variable QSWARM_CORE_VERSION when it is set (a release tarball, a
/// port; it wins in a checkout too), else .cz.toml's, else 0.0.0.
std::string_view Version() noexcept;

}  // namespace qswarm::core

#endif  // Q_SWARM_VERSION_H
