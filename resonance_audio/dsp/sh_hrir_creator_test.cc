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

#include <cmath>
#include <vector>

#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "dsp/resampler.h"

namespace vraudio {

namespace {

const char kSadieFilename[] = "WAV/Subject_002/SH/sh_hrir_order_3.wav";

// Magnitude response of a filter in dB.
double Magnitude(const AudioBuffer::Channel& filter, double frequency,
                 double sample_rate) {
  double real = 0.0, imaginary = 0.0;
  for (size_t i = 0; i < filter.size(); ++i) {
    const double phase = 2.0 * M_PI * frequency * i / sample_rate;
    real += filter[i] * std::cos(phase);
    imaginary += filter[i] * std::sin(phase);
  }
  return 10.0 * std::log10(real * real + imaginary * imaginary);
}

}  // namespace

// Tests that the gain of the filters does not depend on the sample rate.
TEST(ShHrirCreatorTest, GainIsIndependentOfSampleRateTest) {
  Resampler resampler;
  const auto reference =
      CreateShHrirsFromAssets(kSadieFilename, 48000, &resampler);
  for (const int rate : {44100, 96000}) {
    const auto resampled =
        CreateShHrirsFromAssets(kSadieFilename, rate, &resampler);
    for (const double frequency : {500.0, 1000.0, 4000.0}) {
      EXPECT_NEAR(Magnitude((*reference)[0], frequency, 48000.0),
                  Magnitude((*resampled)[0], frequency, rate), 0.2);
    }
  }
}

// Tests the size and the level of the filters of every profile and order.
TEST(ShHrirCreatorTest, ProfilesTest) {
  Resampler resampler;
  const auto sadie = CreateShHrirsForProfile(kSadie, 3, kSadieFilename, 48000,
                                             &resampler);
  EXPECT_EQ(sadie.right, nullptr);
  const double level = Magnitude((*sadie.left)[0], 500.0, 48000.0);
  for (const auto profile : {kObrDirect, kObrAmbient, kObrReverberant}) {
    const size_t num_frames = profile == kObrDirect ? 256 : 8192;
    EXPECT_NEAR(GetShHrirLengthSeconds(profile), num_frames / 48000.0, 1e-6);
    for (int order = 1; order <= 3; ++order) {
      const auto hrirs =
          CreateShHrirsForProfile(profile, order, "", 48000, &resampler);
      ASSERT_NE(hrirs.right, nullptr);
      for (const auto* ear : {hrirs.left.get(), hrirs.right.get()}) {
        EXPECT_EQ(ear->num_channels(),
                  static_cast<size_t>((order + 1) * (order + 1)));
        EXPECT_EQ(ear->num_frames(), num_frames);
        EXPECT_NEAR(Magnitude((*ear)[0], 500.0, 48000.0), level, 6.0);
      }
    }
  }
}

// Tests that filters set from memory replace the compiled ones, and that their
// layout is orders 1 to 3, left ear before right.
TEST(ShHrirCreatorTest, FiltersFromMemoryTest) {
  const size_t kNumFrames = 8192;
  std::vector<int16> samples;
  for (int order = 1; order <= 3; ++order) {
    for (const int ear : {0, 1}) {
      samples.insert(samples.end(), kNumFrames * (order + 1) * (order + 1),
                     static_cast<int16>(1000 * order + 100 * ear));
    }
  }
  EXPECT_FALSE(SetShHrirsForProfile(kSadie, samples.data(), samples.size()));
  EXPECT_FALSE(
      SetShHrirsForProfile(kObrDirect, samples.data(), samples.size()));
  EXPECT_FALSE(
      SetShHrirsForProfile(kObrAmbient, samples.data(), samples.size() - 1));

  Resampler resampler;
  for (const auto profile : {kObrAmbient, kObrReverberant}) {
    const auto compiled =
        CreateShHrirsForProfile(profile, 2, "", 48000, &resampler);
    EXPECT_TRUE(SetShHrirsForProfile(profile, samples.data(), samples.size()));
    for (int order = 1; order <= 3; ++order) {
      const auto hrirs =
          CreateShHrirsForProfile(profile, order, "", 48000, &resampler);
      const size_t last_channel = (order + 1) * (order + 1) - 1;
      for (const size_t frame : {size_t(0), kNumFrames - 1}) {
        EXPECT_NEAR((*hrirs.left)[last_channel][frame], 1000 * order / 32767.0,
                    1e-4);
        EXPECT_NEAR((*hrirs.right)[last_channel][frame],
                    (1000 * order + 100) / 32767.0, 1e-4);
      }
    }
    EXPECT_TRUE(SetShHrirsForProfile(profile, nullptr, 0));
    const auto restored =
        CreateShHrirsForProfile(profile, 2, "", 48000, &resampler);
    for (size_t frame = 0; frame < kNumFrames; ++frame) {
      ASSERT_EQ((*restored.left)[0][frame], (*compiled.left)[0][frame]);
    }
  }
}

}  // namespace vraudio
