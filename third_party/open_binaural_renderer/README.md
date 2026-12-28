# Open Binaural Renderer filters

The binaural filters of the Open Binaural Renderer, part of the
[Open Audio Renderer](https://github.com/AOMediaCodec/oar), at
3ef592f218db94c474d4156d0e066115925b9717. BSD 3-Clause Clear License, which
grants no patent rights (see LICENSE and PATENTS).

First to third order. `generate_obr_filters.py <oar checkout>` writes
`generated/*.cc`; the samples are unchanged.

- Direct: anechoic HRIRs, 256 samples
- Ambient: BRIRs with moderate room reflections, 8192 samples
- Reverberant: BRIRs with a stronger room response, 8192 samples

The last two are large. `pack_obr_filters.py ambient|reverberant <output file>`
writes one to a file, for programs that load it with
`SetBinauralProfileFilters()` instead of compiling it in.
