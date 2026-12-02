# Q-Swarm API {#mainpage}

Class documentation for Q-Swarm's simulator-agnostic `core/`: Q-routing with
energy-aware Bellman updates and Boltzmann next-hop selection, on
[swarm-core](https://github.com/swarm-routing/swarm-core)'s ports.

**Status.** `core/` is a v0 built from public sources. Its source is QLFR
(Zhou, Cao & Xiang, 2021, <https://doi.org/10.1109/jiot.2020.3042901>) for the
energy-aware reward and Bellman update, with Boltzmann selection from
Kaelbling, Littman & Moore (1996, <https://doi.org/10.1613/jair.301>). It is
not a reproduction of a paper: no paper is chosen for the anchor
([#23](https://github.com/swarm-routing/Q-Swarm/issues/23)), and no number from
it is a benchmark result. There is no simulator adapter
yet (epic [#3](https://github.com/swarm-routing/Q-Swarm/issues/3)).

## Where to start

- `qswarm::core::QEnergyUpdater` (`q-swarm-updater.h`): the bounded neighbour
  table, the Bellman update and Boltzmann next-hop selection.
- `q-swarm-header.h`: the control header a node advertises (sender, V, hops,
  residual energy), versioned and little-endian.
- `q-swarm-reward.h`: the energy-aware reward.
- `q-swarm-config.h`: the constants, each naming its fidelity-sheet row.

## Documents

- [Install guide](https://github.com/swarm-routing/Q-Swarm/blob/main/docs/install.md)
- [Fidelity sheet](https://github.com/swarm-routing/Q-Swarm/blob/main/docs/fidelity.md):
  what the code reproduces from its sources, and every deviation
- [Roadmap](https://github.com/swarm-routing/Q-Swarm/blob/main/docs/roadmap.md)
- [Developer guide](https://github.com/swarm-routing/Q-Swarm/blob/main/docs/development.md)
- [Licensing](https://github.com/swarm-routing/Q-Swarm/blob/main/LICENSING.md):
  `core/` is MIT OR GPL-2.0-only
