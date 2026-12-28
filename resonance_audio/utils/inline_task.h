/*
LabSound addition. SPDX-License-Identifier: Apache-2.0
Copyright (C) 2026, The LabSound Authors. All rights reserved.
*/

#ifndef RESONANCE_AUDIO_UTILS_INLINE_TASK_H_
#define RESONANCE_AUDIO_UTILS_INLINE_TASK_H_

#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

namespace vraudio {

// A move-only void() callable stored in place. std::function allocates for the
// captures of most API setters, and the audio thread would free them.
class InlineTask {
 public:
  InlineTask() = default;
  InlineTask(std::nullptr_t) {}

  template <typename F, typename = typename std::enable_if<!std::is_same<
                            typename std::decay<F>::type, InlineTask>::value>::type>
  InlineTask(F&& f) {
    typedef typename std::decay<F>::type Callable;
    static_assert(sizeof(Callable) <= kCapacity, "Task captures too much");
    static_assert(alignof(Callable) <= alignof(std::max_align_t),
                  "Task is over-aligned");
    new (storage_) Callable(std::forward<F>(f));
    call_ = [](void* p) { (*static_cast<Callable*>(p))(); };
    // Moves |from| into |to|, or only destroys it if |to| is null.
    relocate_ = [](void* from, void* to) {
      Callable* source = static_cast<Callable*>(from);
      if (to != nullptr) new (to) Callable(std::move(*source));
      source->~Callable();
    };
  }

  InlineTask(InlineTask&& other) noexcept { Take(&other); }
  InlineTask& operator=(InlineTask&& other) noexcept {
    if (this != &other) {
      Reset();
      Take(&other);
    }
    return *this;
  }
  ~InlineTask() { Reset(); }

  void operator()() { call_(storage_); }
  bool operator!=(std::nullptr_t) const { return call_ != nullptr; }

 private:
  static constexpr size_t kCapacity = 96;

  void Reset() {
    if (relocate_ != nullptr) relocate_(storage_, nullptr);
    call_ = nullptr;
    relocate_ = nullptr;
  }
  void Take(InlineTask* other) {
    if (other->relocate_ != nullptr) other->relocate_(other->storage_, storage_);
    call_ = other->call_;
    relocate_ = other->relocate_;
    other->call_ = nullptr;
    other->relocate_ = nullptr;
  }

  alignas(std::max_align_t) unsigned char storage_[kCapacity];
  void (*call_)(void*) = nullptr;
  void (*relocate_)(void*, void*) = nullptr;
};

}  // namespace vraudio

#endif  // RESONANCE_AUDIO_UTILS_INLINE_TASK_H_
