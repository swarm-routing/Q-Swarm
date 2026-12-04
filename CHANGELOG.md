## v0.1.0 (2026-12-04)
### Release status

v0.1.0 is the core's first slice, cut before the comparator gates (docs/roadmap.md), on the maintainer's request of 2026-12-04. It is a **v0 from public sources**: the energy-aware Bellman update from QLFR [ZCX21] (https://doi.org/10.1109/jiot.2020.3042901, accepted as the v0 source on 2026-11-25) and Boltzmann next-hop selection from [KLM96] (https://doi.org/10.1613/jair.301), every value cited in docs/fidelity.md or marked a repo choice. The anchor paper Q-Swarm reproduces is **not named** (#23 stays open), so this release makes **no claim of paper fidelity**. It has **not** cleared the three gates of org golden rule 6 (a fidelity sheet from its source, the per-PR delivery smoke, and an anchor reproducing the source's own trend): no result from this release counts as a benchmark number. It ships `core/` (MIT OR GPL-2.0-only, with `core/LICENSE`) and `docs/`, as they stand on `main` at the release commit.


### Feat

- **core**: the versioned control header with roundtrip and fuzz tests (#84)
- **core**: v0 qenergyupdater from public sources: energy-aware bellman update, boltzmann next hop (#44)
- **core**: empty core/ skeleton as the cmake package q-swarm-core, its ci, and the release workflow (#37)
