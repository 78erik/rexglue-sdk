#if defined(__APPLE__) && !defined(_XOPEN_SOURCE)
// Darwin exposes ucontext only with a feature level set before <ucontext.h>.
#define _XOPEN_SOURCE 700
#endif

#include <rex/platform.h>
#if (REX_PLATFORM_LINUX || REX_PLATFORM_MAC) && !REX_PLATFORM_ANDROID

#include <rex/platform/thread.h>

#if defined(__APPLE__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"  // Darwin deprecates the ucontext API
#endif

#include <cassert>
#include <memory>

namespace rex::platform {

namespace {
thread_local Fiber* g_current_fiber = nullptr;
}  // namespace

Fiber* Fiber::GetCurrent() {
  return g_current_fiber;
}

Fiber* Fiber::ConvertCurrentThread() {
  auto f = std::make_unique<Fiber>();
  if (getcontext(&f->context_) == -1) {
    return nullptr;
  }
  f->is_thread_fiber_ = true;
  g_current_fiber = f.get();
  return f.release();
}

Fiber* Fiber::Create(size_t stack_size, void (*entry)(void*), void* arg) {
  auto f = std::make_unique<Fiber>();
  f->entry_ = entry;
  f->arg_ = arg;
  f->stack_.resize(stack_size);

  if (getcontext(&f->context_) == -1) {
    return nullptr;
  }
  f->context_.uc_stack.ss_sp = f->stack_.data();
  f->context_.uc_stack.ss_size = f->stack_.size();
  f->context_.uc_link = nullptr;
  makecontext(&f->context_, &Fiber::Trampoline, 0);
  return f.release();
}

/*static*/ void Fiber::Trampoline() {
  Fiber* f = g_current_fiber;
  f->entry_(f->arg_);
}

void Fiber::SwitchTo(Fiber* target) {
  Fiber* from = g_current_fiber;
  g_current_fiber = target;
  swapcontext(&from->context_, &target->context_);
}

void Fiber::Destroy() {
  if (is_thread_fiber_) {
    g_current_fiber = nullptr;
  } else {
    assert(this != g_current_fiber && "Destroy called on the currently running fiber");
  }
  delete this;
}

}  // namespace rex::platform

#elif REX_PLATFORM_ANDROID

#include <rex/platform/thread.h>

#include <cassert>
#include <cstdint>
#include <memory>

namespace rex::platform {

namespace {
thread_local Fiber* g_current_fiber = nullptr;
}  // namespace

extern "C" void rex_fiber_swap(void* from, const void* to);

#if defined(__aarch64__)
__asm__(
    ".text\n"
    ".globl rex_fiber_swap\n"
    ".type rex_fiber_swap, %function\n"
    "rex_fiber_swap:\n"
    "  stp x19, x20, [x0, #0]\n"
    "  stp x21, x22, [x0, #16]\n"
    "  stp x23, x24, [x0, #32]\n"
    "  stp x25, x26, [x0, #48]\n"
    "  stp x27, x28, [x0, #64]\n"
    "  stp x29, x30, [x0, #80]\n"
    "  mov x9, sp\n"
    "  str x9, [x0, #96]\n"
    "  stp d8,  d9,  [x0, #104]\n"
    "  stp d10, d11, [x0, #120]\n"
    "  stp d12, d13, [x0, #136]\n"
    "  stp d14, d15, [x0, #152]\n"
    "  ldp x19, x20, [x1, #0]\n"
    "  ldp x21, x22, [x1, #16]\n"
    "  ldp x23, x24, [x1, #32]\n"
    "  ldp x25, x26, [x1, #48]\n"
    "  ldp x27, x28, [x1, #64]\n"
    "  ldp x29, x30, [x1, #80]\n"
    "  ldr x9, [x1, #96]\n"
    "  mov sp, x9\n"
    "  ldp d8,  d9,  [x1, #104]\n"
    "  ldp d10, d11, [x1, #120]\n"
    "  ldp d12, d13, [x1, #136]\n"
    "  ldp d14, d15, [x1, #152]\n"
    "  ret\n"
    ".size rex_fiber_swap, .-rex_fiber_swap\n");
#endif

Fiber* Fiber::GetCurrent() {
  return g_current_fiber;
}

Fiber* Fiber::ConvertCurrentThread() {
  auto f = std::make_unique<Fiber>();
  f->is_thread_fiber_ = true;
  g_current_fiber = f.get();
  return f.release();
}

Fiber* Fiber::Create(size_t stack_size, void (*entry)(void*), void* arg) {
  auto f = std::make_unique<Fiber>();
  f->entry_ = entry;
  f->arg_ = arg;
  f->stack_.resize(stack_size);

  // AArch64 stack must be 16-byte aligned.
  uintptr_t sp = reinterpret_cast<uintptr_t>(f->stack_.data() + f->stack_.size());
  sp &= ~static_cast<uintptr_t>(0xF);
  f->context_.sp = static_cast<u64>(sp);
  f->context_.x[0] = reinterpret_cast<u64>(f.get());  // x19 = fiber (callee-saved)
  f->context_.lr = reinterpret_cast<u64>(&Fiber::Trampoline);
  return f.release();
}

/*static*/ void Fiber::Trampoline(Fiber* /*self*/) {
  // x19 holds the fiber pointer (set at creation, preserved across swaps).
  Fiber* f;
  __asm__ volatile("mov %0, x19" : "=r"(f));
  auto entry = f->entry_;
  void* arg = f->arg_;
  entry(arg);
  // Entry must not return; trap if it does.
  __builtin_trap();
}

void Fiber::SwitchTo(Fiber* target) {
  Fiber* from = g_current_fiber;
  g_current_fiber = target;
  rex_fiber_swap(&from->context_, &target->context_);
}

void Fiber::Destroy() {
  if (is_thread_fiber_) {
    g_current_fiber = nullptr;
  } else {
    assert(this != g_current_fiber && "Destroy called on the currently running fiber");
  }
  delete this;
}

}  // namespace rex::platform

#endif  // (REX_PLATFORM_LINUX || REX_PLATFORM_MAC) && !REX_PLATFORM_ANDROID
