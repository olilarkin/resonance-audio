/*
Copyright 2018 Google Inc. All Rights Reserved.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS-IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
*/

#include "dsp/sh_hrir_creator.h"

#include "third_party/SADIE_hrtf_database/generated/hrtf_assets.h"
#include "third_party/open_binaural_renderer/generated/obr_filters.h"
#include "ambisonics/utils.h"
#include "base/logging.h"
#include "base/simd_utils.h"
#include "dsp/resampler.h"
#include "utils/planar_interleaved_conversion.h"

namespace vraudio {

namespace {

const int kObrSampleRateHz = 48000;

// Creates SH HRIRs from interleaved samples, resampled if necessary.
std::unique_ptr<AudioBuffer> CreateShHrirs(const int16* interleaved,
                                           size_t sh_hrir_length,
                                           size_t num_channels,
                                           int source_sample_rate_hz,
                                           int target_sample_rate_hz,
                                           Resampler* resampler) {
  DCHECK(resampler);
  CHECK(IsValidAmbisonicOrder(num_channels));

  std::unique_ptr<AudioBuffer> sh_hrirs(
      new AudioBuffer(num_channels, sh_hrir_length));
  FillAudioBuffer(interleaved, sh_hrir_length, num_channels, sh_hrirs.get());

  CHECK_GT(source_sample_rate_hz, 0);
  CHECK_GT(target_sample_rate_hz, 0);
  if (source_sample_rate_hz != target_sample_rate_hz) {
    if (!Resampler::AreSampleRatesSupported(source_sample_rate_hz,
                                            target_sample_rate_hz)) {
      LOG(FATAL) << "Unsupported sampling rates for loading HRIRs: "
                 << source_sample_rate_hz << ", " << target_sample_rate_hz;
    }
    resampler->ResetState();
    // Resample the SH HRIRs if necessary.
    resampler->SetRateAndNumChannels(source_sample_rate_hz, target_sample_rate_hz,
                                     num_channels);
    std::unique_ptr<AudioBuffer> resampled_sh_hrirs(new AudioBuffer(
        num_channels, resampler->GetNextOutputLength(sh_hrir_length)));
    resampler->Process(*sh_hrirs, resampled_sh_hrirs.get());
    // The resampler preserves the waveform, but the gain of a filter grows with
    // the number of taps that sample it.
    const float gain = static_cast<float>(source_sample_rate_hz) /
                       static_cast<float>(target_sample_rate_hz);
    for (auto& channel : *resampled_sh_hrirs) {
      ScalarMultiply(channel.size(), gain, channel.begin(), channel.begin());
    }
    return resampled_sh_hrirs;
  }
  return sh_hrirs;
}

// Samples of one ear and order of the Open Binaural Renderer's filters.
struct ObrFilter {
  const int16* left;
  const int16* right;
  int num_frames;
};

const int kNumObrOrders = 3;

// Filters of the profiles that have a room, in the layout of
// |SetShHrirsForProfile|, where they replace those that are compiled in.
const int16* external_ambient = nullptr;
const int16* external_reverberant = nullptr;

// Finds the filter of an order in the layout of |SetShHrirsForProfile|.
ObrFilter GetExternalFilter(const int16* samples, int num_frames,
                            int ambisonic_order) {
  for (int order = 1; order < ambisonic_order; ++order) {
    samples += 2 * num_frames * GetNumPeriphonicComponents(order);
  }
  return {samples,
          samples + num_frames * GetNumPeriphonicComponents(ambisonic_order),
          num_frames};
}

// The pointers are null if the filters are neither compiled in nor set.
ObrFilter GetObrFilter(BinauralProfile profile, int ambisonic_order) {
  using namespace obr_filters;  // NOLINT
  CHECK_GE(ambisonic_order, 1);
  CHECK_LE(ambisonic_order, kNumObrOrders);
  const int index = ambisonic_order - 1;
  if (profile == kObrAmbient) {
    if (external_ambient != nullptr) {
      return GetExternalFilter(external_ambient, kAmbientFrames,
                               ambisonic_order);
    }
#ifdef RESONANCE_AUDIO_EXTERNAL_ROOM_FILTERS
    return {nullptr, nullptr, kAmbientFrames};
#else
    static const ObrFilter kFilters[kNumObrOrders] = {
        {kAmbient1L, kAmbient1R, kAmbientFrames},
        {kAmbient2L, kAmbient2R, kAmbientFrames},
        {kAmbient3L, kAmbient3R, kAmbientFrames}};
    return kFilters[index];
#endif
  }
  if (profile == kObrReverberant) {
    if (external_reverberant != nullptr) {
      return GetExternalFilter(external_reverberant, kReverberantFrames,
                               ambisonic_order);
    }
#ifdef RESONANCE_AUDIO_EXTERNAL_ROOM_FILTERS
    return {nullptr, nullptr, kReverberantFrames};
#else
    static const ObrFilter kFilters[kNumObrOrders] = {
        {kReverberant1L, kReverberant1R, kReverberantFrames},
        {kReverberant2L, kReverberant2R, kReverberantFrames},
        {kReverberant3L, kReverberant3R, kReverberantFrames}};
    return kFilters[index];
#endif
  }
  static const ObrFilter kFilters[kNumObrOrders] = {
      {kDirect1L, kDirect1R, kDirectFrames},
      {kDirect2L, kDirect2R, kDirectFrames},
      {kDirect3L, kDirect3R, kDirectFrames}};
  return kFilters[index];
}

}  // namespace

std::unique_ptr<AudioBuffer> CreateShHrirsFromWav(const Wav& wav,
                                                  int target_sample_rate_hz,
                                                  Resampler* resampler) {
  const size_t num_channels = wav.GetNumChannels();
  return CreateShHrirs(wav.interleaved_samples().data(),
                       wav.interleaved_samples().size() / num_channels,
                       num_channels, wav.GetSampleRateHz(),
                       target_sample_rate_hz, resampler);
}

std::unique_ptr<AudioBuffer> CreateShHrirsFromAssets(
    const std::string& filename, int target_sample_rate_hz,
    Resampler* resampler) {
  // Read SH HRIR from asset store.
  sadie::HrtfAssets hrtf_assets;
  std::unique_ptr<std::string> sh_hrir_data = hrtf_assets.GetFile(filename);
  CHECK_NOTNULL(sh_hrir_data.get());
  std::istringstream wav_data_stream(*sh_hrir_data);
  std::unique_ptr<const Wav> wav = Wav::CreateOrNull(&wav_data_stream);
  return CreateShHrirsFromWav(*wav, target_sample_rate_hz, resampler);
}

ShHrirPair CreateShHrirsForProfile(BinauralProfile profile, int ambisonic_order,
                                   const std::string& sadie_filename,
                                   int target_sample_rate_hz,
                                   Resampler* resampler) {
  ShHrirPair sh_hrirs;
  if (profile == kSadie) {
    sh_hrirs.left = CreateShHrirsFromAssets(sadie_filename,
                                            target_sample_rate_hz, resampler);
    return sh_hrirs;
  }
  const ObrFilter filter = GetObrFilter(profile, ambisonic_order);
  CHECK_NOTNULL(filter.left);
  const size_t num_channels = GetNumPeriphonicComponents(ambisonic_order);
  sh_hrirs.left =
      CreateShHrirs(filter.left, filter.num_frames, num_channels,
                    kObrSampleRateHz, target_sample_rate_hz, resampler);
  sh_hrirs.right =
      CreateShHrirs(filter.right, filter.num_frames, num_channels,
                    kObrSampleRateHz, target_sample_rate_hz, resampler);
  return sh_hrirs;
}

bool SetShHrirsForProfile(BinauralProfile profile, const int16* samples,
                          size_t num_samples) {
  if (profile != kObrAmbient && profile != kObrReverberant) {
    return false;
  }
  size_t expected = 0;
  for (int order = 1; order <= kNumObrOrders; ++order) {
    expected += 2 * GetObrFilter(profile, order).num_frames *
                GetNumPeriphonicComponents(order);
  }
  if (samples != nullptr && num_samples != expected) {
    return false;
  }
  (profile == kObrAmbient ? external_ambient : external_reverberant) = samples;
  return true;
}

float GetShHrirGroupDelaySeconds(BinauralProfile profile) {
  // The delays that best align the output of |NearFieldProcessor| with the
  // HRIRs, over all horizontal directions.
  return profile == kSadie ? 0.00066667f : 0.00225f;
}

float GetShHrirLengthSeconds(BinauralProfile profile) {
  // The SADIE HRIRs are as long as OBR's direct ones.
  return static_cast<float>(GetObrFilter(profile, 1).num_frames) /
         static_cast<float>(kObrSampleRateHz);
}

}  // namespace vraudio
