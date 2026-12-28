// Copyright (c) 2025, Alliance for Open Media. All rights reserved
// BSD 3-Clause Clear License: see ../LICENSE and ../PATENTS.

#ifndef OPEN_BINAURAL_RENDERER_OBR_FILTERS_H_
#define OPEN_BINAURAL_RENDERER_OBR_FILTERS_H_

#include <cstdint>

// Spherical harmonic-encoded binaural filters, by Ambisonic order and ear.
// Interleaved, (order + 1)^2 channels in ACN order, SN3D, 48 kHz.
namespace obr_filters {

constexpr int kDirectFrames = 256;
extern const int16_t kDirect1L[1024];
extern const int16_t kDirect1R[1024];
extern const int16_t kDirect2L[2304];
extern const int16_t kDirect2R[2304];
extern const int16_t kDirect3L[4096];
extern const int16_t kDirect3R[4096];

constexpr int kAmbientFrames = 8192;
extern const int16_t kAmbient1L[32768];
extern const int16_t kAmbient1R[32768];
extern const int16_t kAmbient2L[73728];
extern const int16_t kAmbient2R[73728];
extern const int16_t kAmbient3L[131072];
extern const int16_t kAmbient3R[131072];

constexpr int kReverberantFrames = 8192;
extern const int16_t kReverberant1L[32768];
extern const int16_t kReverberant1R[32768];
extern const int16_t kReverberant2L[73728];
extern const int16_t kReverberant2R[73728];
extern const int16_t kReverberant3L[131072];
extern const int16_t kReverberant3R[131072];

}  // namespace obr_filters

#endif  // OPEN_BINAURAL_RENDERER_OBR_FILTERS_H_
