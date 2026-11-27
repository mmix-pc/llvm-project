//===-- MMIX catch entry before terminal takeover --------------------------===//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Built without exception landing pads: terminal takeover must not inject a
// second exception through a noexcept cleanup edge in this ABI entry wrapper.
extern "C" void* __cxa_mmix_begin_catch_impl(void*) noexcept;
extern "C" void __libunwind_mmix_propagation_takeover(void*);
extern "C" void __libunwind_mmix_propagation_catch(void*);
extern "C" void __cxa_mmix_end_catch_impl();
extern "C" __attribute__((visibility("hidden"))) void __cxa_mmix_context_completed();
extern "C" __attribute__((visibility("default"))) void* __cxa_begin_catch(void* exception) noexcept {
  __libunwind_mmix_propagation_takeover(exception);
  void* result = __cxa_mmix_begin_catch_impl(exception);
  __libunwind_mmix_propagation_catch(exception);
  __cxa_mmix_context_completed();
  return result;
}

extern "C" __attribute__((visibility("default"))) void __cxa_end_catch() {
  __cxa_mmix_end_catch_impl();
  __cxa_mmix_context_completed();
}
