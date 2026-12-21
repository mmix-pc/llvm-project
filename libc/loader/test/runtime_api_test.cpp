//===-- Runtime loading API tests with linked MMIX inputs
//------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "dynamic_fixture.h"
#include "timer_image_test.h"
#include "loader/linux/runtime_api.h"
#include "loader/linux/runtime_unwind.h"
#include "src/dlfcn/dladdr.h"
#include "src/dlfcn/dlclose.h"
#include "src/dlfcn/dlerror.h"
#include "src/dlfcn/dlinfo.h"
#include "src/dlfcn/dlopen.h"
#include "src/dlfcn/dlsym.h"
#include "src/dlfcn/linux/mmix/loading.h"
#include "src/link/dl_iterate_phdr.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace loader_test;
namespace client = LIBC_NAMESPACE::mmix;
static thread_local unsigned disabled;
static thread_local unsigned tls_calls;
static thread_local long tls_storage;
static LoaderAPI production;
static bool inject_nested_error;
static bool fail_query_allocation;
static bool deliver_pending;
static LoaderSignalAPI signal_api;
static uintptr_t signal_callback;
static volatile sig_atomic_t signal_calls;
static bool interrupt_allocation, in_signal;
struct PendingCancellation {};
static uintptr_t caller_pc = bias + 0x2000, observed_pc;
static void check(bool value, int line = __builtin_LINE()) {
  if (!value) {
    std::fprintf(stderr, "runtime API check at %d\n", line);
    std::abort();
  }
}
namespace LIBC_NAMESPACE::loader {
long raw_syscall(long n, long a, long b, long c, long d, long e, long f) {
  check(!in_signal);
  if (n == SYS_mmap && interrupt_allocation) {
    interrupt_allocation = false;
    check(!::raise(SIGUSR1));
  }
  if (n == SYS_mmap && fail_query_allocation) {
    fail_query_allocation = false;
    return -ENOMEM;
  }
  if (n == SYS_mmap && !(d & MAP_FIXED))
    d |= MAP_32BIT;
  long result = ::syscall(n, a, b, c, d, e, f);
  return result == -1 ? -errno : result;
}
} // namespace LIBC_NAMESPACE::loader
static long enter(uint64_t *saved) {
  *saved = disabled++;
  return 0;
}
static long leave(uint64_t saved) {
  check(disabled == saved + 1);
  disabled = static_cast<unsigned>(saved);
  if (!saved && deliver_pending) {
    deliver_pending = false;
    throw PendingCancellation{};
  }
  return 0;
}
namespace LIBC_NAMESPACE::mmix {
loader::LoaderCancellation loader_cancellation_hooks() {
  return {enter, leave};
}
} // namespace LIBC_NAMESPACE::mmix
static Bytes text(const char *s) {
  return {reinterpret_cast<const unsigned char *>(s), std::strlen(s)};
}
static uint64_t tls_module;
static uintptr_t tls_offset;
static void *resolve(void *, const TLSIndex *index) {
  check(disabled && index && index->module_id == tls_module &&
        index->offset == tls_offset);
  ++tls_calls;
  return &tls_storage; // Index bridge only; actual TLS resolver has its own
                       // test.
}
static void *peek(void *, const StartupTLSModule *module) {
  check(disabled && module->module_id == tls_module);
  return tls_calls ? &tls_storage : nullptr;
}
struct Enumeration {
  unsigned count = 0;
  const char *path;
  void *handle;
  bool reopen = false;
};
static int enumerate(dl_phdr_info *info, size_t size, void *opaque) {
  auto &state = *static_cast<Enumeration *>(opaque);
  check(size == sizeof(*info) && info->dlpi_phnum && info->dlpi_phdr);
  check(info->dlpi_adds == 2 && info->dlpi_subs == 0);
  ++state.count;
  // Reentry must not deadlock and must not change the enumerated image set.
  link_map *map = nullptr;
  check(!LIBC_NAMESPACE::dlinfo(state.handle, RTLD_DI_LINKMAP, &map) && map);
  if (state.reopen) {
    pthread_t writer;
    check(!pthread_create(
        &writer, nullptr,
        [](void *p) -> void * {
          auto &state = *static_cast<Enumeration *>(p);
          void *handle = client::loader_open(state.path, RTLD_NOW | RTLD_NOLOAD,
                                             caller_pc);
          check(handle && !LIBC_NAMESPACE::dlclose(handle));
          return nullptr;
        },
        &state));
    check(!pthread_join(
        writer, nullptr)); // Would deadlock if callback held the loader lock.
  }
  return 0;
}
static long record_open(void *p, const char *name, int flags, uintptr_t pc,
                        LoaderCancellation hooks, uint64_t *out) {
  observed_pc = pc;
  long error = production.open(p, name, flags, pc, hooks, out);
  if (!error && inject_nested_error) {
    inject_nested_error = false;
    check(!client::loader_lookup(reinterpret_cast<void *>(999), "foo", pc));
  }
  return error;
}
static long record_lookup(void *p, uint64_t handle, const char *name,
                          uintptr_t pc, LoaderCancellation hooks,
                          uintptr_t *out) {
  // The public wrapper capture probe runs before the concurrent tests.
  return production.lookup(p, handle, name, pc, hooks, out);
}
struct Worker {
  void *handle;
  void *tls;
  char *message;
};
static void *worker(void *opaque) {
  auto &out = *static_cast<Worker *>(opaque);
  check(!client::loader_error());
  out.tls = client::loader_lookup(out.handle, "tls_zero", caller_pc);
  check(out.tls == &tls_storage && tls_calls == 1);
  check(!client::loader_error());
  check(!client::loader_lookup(out.handle, "absent", caller_pc));
  out.message = client::loader_error();
  check(out.message && std::strstr(out.message, "not found"));
  check(!client::loader_error() && !disabled);
  return nullptr;
}
extern "C" void *timer_image_allocate(size_t size) { return std::malloc(size); }
extern "C" void timer_image_free(void *pointer) { std::free(pointer); }

static RuntimeAPI *exit_service;
static Address exit_trace[4];
static unsigned exit_count, exit_initializers;
static void exit_finalizer(Address pc) {
  check(exit_count < 4);
  exit_trace[exit_count++] = pc;
  // A finalizer can reenter process finalization without replaying itself.
  check(!exit_service->finalize({enter, leave}));
}
static void exit_initializer(Address, int, char **, char **) {
  ++exit_initializers;
  check(!exit_service->finalize({enter, leave}));
}

int main(int argc, char **argv) {
  check(argc == 4);
  static_assert(RTLD_LAZY == OpenLazy && RTLD_NOW == OpenNow &&
                RTLD_GLOBAL == OpenGlobal && RTLD_NOLOAD == OpenNoLoad &&
                RTLD_NODELETE == OpenNoDelete && RTLD_LOCAL == 0);
  check(reinterpret_cast<uintptr_t>(RTLD_DEFAULT) == LookupDefault &&
        reinterpret_cast<uintptr_t>(RTLD_NEXT) == LookupNext);
  check(!client::loader_open(nullptr, RTLD_NOW, caller_pc));
  check(std::strstr(client::loader_error(), "unavailable"));
  check(!client::loader_error());

  DynamicFixture main_file(ImageRole::MainPIE);
  main_file.put(main_file.at(DT_CHECKSUM), 8, DT_DEBUG);
  main_file.set(DT_DEBUG, 0);
  main_file.put(0x4900, 8, bias + 0x2008);
  main_file.put(0x4908, 8, bias + 0x200c);
  main_file.put(0x4910, 8, bias + 0x2010);
  // A valid absolute-zero symbol must not be confused with lookup failure.
  main_file.put(0x81e, 2, SHN_ABS);
  main_file.put(0x820, 8, 0);
  MappedRegion region{0, main_file.view()};
  ElfImage main;
  check(ElfImage::open_mapped({&region, 1}, 0, 64, ImageRole::MainPIE, bias,
                              page, main) == ElfError::None);
  ImageRegistry registry(page);
  ImageRegistry::Transaction initial(page);
  const ElfImage *inputs[] = {&main};
  ImageRegistry::Discovery discovery[] = {
      {false, {}, text("/test/main"), ~size_t(0), {}}};
  check(!registry.prepare(initial, inputs, discovery));
  check(initial.mark_relocated() && initial.mark_tls_ready() &&
        initial.mark_protected() && !registry.publish(initial));
  RuntimeScopes scopes(page);
  RuntimeScopes::Transaction startup_scopes(page);
  check(!scopes.prepare_startup(*registry.snapshot(), startup_scopes));
  check(!scopes.prepare_unwind(startup_scopes) &&
        !scopes.publish(startup_scopes));
  RuntimeInitializers initializers;
  RuntimeInitializers::Batch startup_init(page);
  check(!initializers.prepare(*registry.snapshot(), startup_init));
  check(!initializers.attach(startup_init, *registry.snapshot()));
  check(!initializers.adopt_startup(startup_init, registry.snapshot()->images));
  InitialStack stack;
  stack.valid = true;
  SearchEnvironment environment;
  check(!environment.parse(false, {}, {}));
  RuntimeAPI service(page, registry, scopes, initializers, stack, environment,
                     {&registry, resolve}, nullptr, peek);
  DynamicInfo debug_metadata;
  check(DynamicInfo::open(main, debug_metadata) == DynamicError::None);
  auto &queries = service.query_metadata();
  check(!queries.bind_debug(main, debug_metadata, 0x123000));

  Arena debug_storage(page);
  check(!DynamicInfo::open_stable(main, debug_storage, debug_metadata));
  check(debug_metadata.is_stable_for(main));
  const Address debug_tag = main_file.at(DT_DEBUG);
  const Address debug_value =
      read_elf_integer<Address>(main_file.bytes + debug_tag + 8, true);
  main_file.put(debug_tag, 8, DT_NULL);
  check(queries.bind_debug(main, debug_metadata, 0x456000) == -ENOEXEC);
  check(read_elf_integer<Address>(main_file.bytes + debug_tag + 8, true) ==
        debug_value);
  main_file.put(debug_tag, 8, DT_DEBUG);
  check(!queries.bind_debug(main, debug_metadata, 0x123000));
  check(!debug_storage.reset());
  RuntimeQueries failing_queries(page);
  fail_query_allocation = true;
  check(failing_queries.prepare(*registry.snapshot()) == -ENOMEM);
  check(!failing_queries.snapshot() && !failing_queries.debug_record()->r_map);
  check(!failing_queries.abort());
  check(!failing_queries.prepare(*registry.snapshot()));
  failing_queries.publish();
  check(failing_queries.snapshot()->records.size() == 1);
  DynamicInfo main_dynamic;
  check(DynamicInfo::open(main, main_dynamic) == DynamicError::None);
  check(main_dynamic.value(DynamicTag::Debug) ==
        reinterpret_cast<Address>(service.query_metadata().debug_record()));
  check(client::adopt_query_services(service.query_services()));
  check(!client::adopt_query_services(service.query_services()));
  check(!client::adopt_loader_process_services({}));
  check(client::adopt_loader_process_services(service.process_services()));
  check(!client::adopt_loader_process_services(service.process_services()));
  uint64_t saved_state;
  check(!enter(&saved_state));
  check(!client::prepare_loader_fork());
  client::finish_loader_fork(false);
  check(!leave(saved_state));
  production = service.services();
  check(
      !client::adopt_loading_services({production.context, nullptr, nullptr, nullptr}));
  check(!client::adopt_loading_services(
      {production.context, record_open, record_lookup, nullptr}));
  check(client::adopt_loading_services(
      {production.context, record_open, record_lookup, production.close}));
  check(!client::adopt_loading_services(production));

  // Restoration can unwind only after the service has released its locks.
  deliver_pending = true;
  bool delivered = false;
  try {
    client::loader_lookup(RTLD_DEFAULT, "absent", caller_pc);
  } catch (const PendingCancellation &) {
    delivered = true;
  }
  check(delivered && !disabled && !deliver_pending);
  check(!enter(&saved_state));
  check(!client::prepare_loader_fork());
  client::finish_loader_fork(false);
  check(!leave(saved_state));

  // A published handle still belongs to libc until cancellation restoration
  // returns. Losing the caller here must not leave a permanent handle root.
  auto handle_count = scopes.snapshot()->handles.size();
  deliver_pending = true;
  delivered = false;
  try {
    client::loader_open(nullptr, RTLD_NOW, caller_pc);
    check(false);
  } catch (const PendingCancellation &) {
    delivered = true;
  }
  check(delivered && !disabled &&
        scopes.snapshot()->handles.size() == handle_count);

  const int invalid_flags[] = {0, RTLD_NOW | RTLD_LAZY,
                               RTLD_NOW | RTLD_DEEPBIND, RTLD_NOW | 0x8000, -1};
  for (int flags : invalid_flags) {
    check(!client::loader_open(nullptr, flags, caller_pc));
    check(std::strstr(client::loader_error(), "invalid"));
  }
  check(!client::loader_open(nullptr, RTLD_NOW, 1));
  check(client::loader_error());
  inject_nested_error = true;
  void *global = client::loader_open(nullptr, RTLD_LAZY, caller_pc);
  // Successful outer work must retain an unread error from nested loading.
  check(global && std::strstr(client::loader_error(), "invalid"));
  check(!client::loader_error());
  check(!client::loader_lookup(global, "foo", caller_pc));
  check(!client::loader_error()); // Successful zero.
  check(
      !client::loader_lookup(reinterpret_cast<void *>(999), "foo", caller_pc));
  char *saved = client::loader_error();
  check(saved && std::strstr(saved, "invalid") && !client::loader_error());
  check(std::strstr(saved, "invalid")); // Consumption does not destroy storage.
  check(!client::loader_lookup(global, nullptr, caller_pc));
  check(client::loader_error());

  // These calls exercise the real public wrappers, not the explicit-PC helper.
  // Host return PCs are deliberately outside the synthetic MMIX image ranges.
  check(!LIBC_NAMESPACE::dlopen(nullptr, RTLD_NOW));
  check(observed_pc && observed_pc != caller_pc);
  check(LIBC_NAMESPACE::dlerror());
  check(!LIBC_NAMESPACE::dlsym(global, "foo") && LIBC_NAMESPACE::dlerror());

  const auto *before = scopes.snapshot();
  // Acquisition failure must restore cancellation without publishing a handle.
  fail_query_allocation = true;
  deliver_pending = true;
  try {
    client::loader_open(argv[1], RTLD_NOW, caller_pc);
    check(false);
  } catch (const PendingCancellation &) {
    check(!disabled && scopes.snapshot() == before);
  }
  check(!client::loader_open(argv[1], RTLD_NOW | RTLD_NOLOAD, caller_pc));
  check(client::loader_error() && scopes.snapshot() == before);
  for (int i = 2; i < 4; ++i) {
    check(!client::loader_open(argv[i], RTLD_NOW, caller_pc));
    check(client::loader_error() && scopes.snapshot() == before);
  }
  Enumeration first{0, argv[1], nullptr, false};
  // Reject a retiring callback after acquiring a distinct DSO owner. Keep
  // this rollback case independent of the NODELETE image used below.
  pid_t admission_child = fork();
  check(admission_child >= 0);
  if (!admission_child) {
    uint64_t handle = 0;
    auto hooks = client::loader_cancellation_hooks();
    check(!production.open(production.context, argv[1], RTLD_NOW, caller_pc,
                            hooks, &handle));
    uintptr_t callback = 0;
    check(!production.lookup(production.context, handle, "access_tls", caller_pc,
                              hooks, &callback));
    auto *image = registry.snapshot()->images[1];
    auto *main_image = registry.snapshot()->images[0];
    check(!image->ownership.retire());
    auto api = service.image_services();
    uint64_t pin = 0;
    check(api.retain(api.context, bias + 0x4000, callback, hooks, &pin) == EBUSY);
    check(!pin && !main_image->ownership.owners());
    LoaderCallbackLease callback_lease;
    check(api.retain_callback(api.context, bias + 0x4000, callback, hooks,
                              LoaderCallbackKind::Process,
                              &callback_lease) == EBUSY);
    check(!callback_lease.token && !callback_lease.borrowed_frozen_child &&
          !main_image->ownership.owners());
    auto process = service.process_services();
    uint64_t frozen_saved = 0;
    check(!enter(&frozen_saved));
    bool quiescent = false;
    check(!process.prepare_fork(process.context, &quiescent) && quiescent);
    process.finish_fork(process.context, true, false);
    check(api.retain_callback(api.context, 0, callback, hooks,
                              LoaderCallbackKind::AtFork,
                              &callback_lease) == EBUSY);
    check(!callback_lease.token && !callback_lease.borrowed_frozen_child);
    check(!leave(frozen_saved));
    _exit(0);
  }
  int admission_status;
  check(waitpid(admission_child, &admission_status, 0) == admission_child &&
        admission_status == 0);
  check(!LIBC_NAMESPACE::dl_iterate_phdr(
      [](dl_phdr_info *info, size_t, void *p) {
        auto &state = *static_cast<Enumeration *>(p);
        check(info->dlpi_adds == 1 && !state.count++);
        state.handle = client::loader_open(
            state.path, RTLD_LAZY | RTLD_NODELETE, caller_pc);
        return 0;
      },
      &first));
  void *local = first.handle;
  check(first.count ==
        1); // The newly published image is not in this enumeration.
  check(local && !client::loader_error());
  void *function = client::loader_lookup(local, "access_tls", caller_pc);
  check(function && !client::loader_error());
  check(!client::loader_lookup(RTLD_DEFAULT, "access_tls", caller_pc));
  check(client::loader_error());
  const auto *image = registry.snapshot()->images[1];
  auto image_api = service.image_services();
  auto hooks = client::loader_cancellation_hooks();
  uint64_t image_pin = 0;
  const auto *main_image = registry.snapshot()->images[0];
  const uintptr_t callback_address = reinterpret_cast<uintptr_t>(function);
  struct TimerContext {
    LoaderImageAPI api;
    LoaderCancellation hooks;
    const ImageRegistry::Image *image;
    uint64_t owners;
  } timer_context{image_api, hooks, image, image->ownership.owners()};
  check_timer_image_composition(
      {&timer_context,
       [](void *p, uintptr_t code, uint64_t *token) -> long {
         auto &c = *static_cast<TimerContext *>(p);
         return c.api.retain(c.api.context, 0, code, c.hooks, token);
       },
       [](void *p, uint64_t token) -> long {
         auto &c = *static_cast<TimerContext *>(p);
         return c.api.release(c.api.context, token, c.hooks);
       },
       [](void *p, unsigned extra) {
         auto &c = *static_cast<TimerContext *>(p);
         check(c.image->ownership.owners() == c.owners + extra);
       }},
      callback_address);
  std::puts("Timer/image composition: three failure/retry paths passed");

  // Notification callbacks retain only their code image (null DSO). Also
  // exercise two distinct images: rejected release admission must preserve
  // the entire ticket set and leave the same token usable by a later retry.
  auto rejected_image_release = [&](uintptr_t dso) {
    const auto before_image =
        image->ownership.owners(ModuleOwnership::Kind::Runtime);
    const auto before_main =
        main_image->ownership.owners(ModuleOwnership::Kind::Runtime);
    const auto before_disabled = disabled;
    uint64_t token = 0;
    check(!image_api.retain(image_api.context, dso, callback_address, hooks,
                            &token));
    check(token);
    auto retained = [&]() {
      check(image->ownership.owners(ModuleOwnership::Kind::Runtime) ==
            before_image + 1);
      check(main_image->ownership.owners(ModuleOwnership::Kind::Runtime) ==
            before_main + (dso != 0));
      check(disabled == before_disabled);
    };
    retained();
    LoaderCancellation rejected{
        [](uint64_t *) -> long { return -EAGAIN; },
        [](uint64_t) -> long {
          check(false);
          return 0;
        }};
    for (unsigned attempt = 0; attempt != 2; ++attempt) {
      check(image_api.release(image_api.context, token, rejected) == EAGAIN);
      retained();
    }
    check(image_api.release(image_api.context, token, {nullptr, leave}) ==
          EINVAL);
    retained();
    check(!image_api.release(image_api.context, token, hooks));
    check(image_api.release(image_api.context, token, hooks) == EINVAL);
    check(image->ownership.owners(ModuleOwnership::Kind::Runtime) ==
          before_image);
    check(main_image->ownership.owners(ModuleOwnership::Kind::Runtime) ==
          before_main);
    check(disabled == before_disabled);
  };
  rejected_image_release(0);
  rejected_image_release(bias + 0x4000);
  {
    RuntimeAPI interrupted(page, registry, scopes, initializers, stack,
                            environment, {nullptr, resolve});
    signal_api = interrupted.signal_services();
    signal_callback = callback_address;
    struct sigaction action{}, previous{};
    action.sa_handler = [](int) {
      in_signal = true;
      auto before = disabled;
      LoaderSignalLease first, nested;
      check(!signal_api.retain(signal_api.context, signal_callback,
                               signal_callback, &first));
      check(!signal_api.retain(signal_api.context, signal_callback, 0, &nested));
      signal_api.finish(signal_api.context, &nested, false);
      signal_api.finish(signal_api.context, &first, false);
      check(before == disabled);
      ++signal_calls;
      in_signal = false;
    };
    check(!::sigemptyset(&action.sa_mask));
    check(!::sigaction(SIGUSR1, &action, &previous));
    interrupt_allocation = true;
    auto pins = interrupted.image_services();
    check(!pins.retain(pins.context, callback_address, callback_address, hooks,
                       &image_pin));
    check(signal_calls == 1 && !interrupt_allocation);
    check(!pins.release(pins.context, image_pin, hooks));
    image_pin = 0;
    check(!::sigaction(SIGUSR1, &previous, nullptr));
    LoaderSignalLease invalid;
    check(signal_api.retain(signal_api.context, callback_address, 1, &invalid)
          == ENOENT && !invalid.snapshot && !image->ownership.owners());
    // The startup code image is already permanent; commit adds a signal pin
    // without perturbing the late-image retirement tests below.
    check(!signal_api.retain(signal_api.context, caller_pc, 0, &invalid));
    signal_api.finish(signal_api.context, &invalid, true);
    check(!invalid.snapshot && main_image->ownership.is_permanent());
  }
  // A module-owned exit record does not root its own finalization. Its
  // callback in a different image remains a runtime root until consumed.
  LoaderCallbackLease callback_lease;
  check(image_api.retain_callback(image_api.context, 0, callback_address, hooks,
                                  LoaderCallbackKind::Process,
                                  &callback_lease) == EINVAL &&
        !callback_lease.token && !callback_lease.borrowed_frozen_child);
  check(!image_api.retain_callback(image_api.context, callback_address,
                                   callback_address, hooks,
                                   LoaderCallbackKind::Process, &callback_lease));
  check(callback_lease.token && !callback_lease.borrowed_frozen_child);
  check(image->ownership.owners(ModuleOwnership::Kind::ProcessCallback) == 1 &&
        !image->ownership.owners(ModuleOwnership::Kind::Runtime));
  check(!image_api.release(image_api.context, callback_lease.token, hooks));
  callback_lease = {};
  check(!image_api.retain_callback(image_api.context, bias + 0x4000,
                                   callback_address, hooks,
                                   LoaderCallbackKind::Process, &callback_lease));
  check(main_image->ownership.owners(ModuleOwnership::Kind::ProcessCallback) == 1 &&
        image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1);
  check(!image_api.release(image_api.context, callback_lease.token, hooks));
  callback_lease = {};
  check(image_api.retain_callback(image_api.context, callback_address,
                                  callback_address, hooks,
                                  LoaderCallbackKind::AtFork,
                                  &callback_lease) == EINVAL);
  check(!image_api.retain_callback(image_api.context, 0, callback_address, hooks,
                                   LoaderCallbackKind::AtFork, &callback_lease));
  check(callback_lease.token && !callback_lease.borrowed_frozen_child &&
        image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1);
  check(!image_api.release(image_api.context, callback_lease.token, hooks));
  callback_lease = {};
  {
    RuntimeAPI failing(page, registry, scopes, initializers, stack, environment,
                       {nullptr, resolve});
    auto api = failing.image_services();
    fail_query_allocation = true;
    check(api.retain(api.context, callback_address, callback_address, hooks,
                     &image_pin) == ENOMEM);
    check(!image_pin &&
          !image->ownership.owners(ModuleOwnership::Kind::Runtime));
  }
  check(image_api.retain(image_api.context, 1, callback_address, hooks,
                         &image_pin) == ENOENT &&
        !image_pin);
  check(!image_api.retain(image_api.context, bias + 0x4000, callback_address,
                          hooks, &image_pin));
  check(image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1 &&
        main_image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1);
  check(!image_api.release(image_api.context, image_pin, hooks));
  check(image_api.release(image_api.context, image_pin, hooks) == EINVAL);
  uint64_t old_pin = image_pin;
  image_pin = 0;
  check(!image_api.retain(image_api.context, callback_address, callback_address,
                          hooks, &image_pin));
  check(image_pin != old_pin &&
        image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1 &&
        !main_image->ownership.owners(ModuleOwnership::Kind::Runtime));
  {
    // Fork copies a peer's reader and runtime tickets, not the peer itself.
    // The child must neither wait for their release nor pretend they are gone.
    struct Reader {
      RuntimeQueries *queries;
      pthread_barrier_t ready, finish;
    } reader{&service.query_metadata(), {}, {}};
    check(!pthread_barrier_init(&reader.ready, nullptr, 2));
    check(!pthread_barrier_init(&reader.finish, nullptr, 2));
    pthread_t peer;
    check(!pthread_create(&peer, nullptr, [](void *p) -> void * {
      auto &r = *static_cast<Reader *>(p);
      auto lease = r.queries->acquire();
      check(lease.get());
      pthread_barrier_wait(&r.ready);
      pthread_barrier_wait(&r.finish);
      return nullptr;
    }, &reader));
    pthread_barrier_wait(&reader.ready);
    auto *inherited = scopes.snapshot();
    check(!enter(&saved_state));
    check(!client::prepare_loader_fork());
    pid_t child = fork();
    check(child >= 0);
    client::finish_loader_fork(child == 0);
    if (!child) {
      uint64_t ignored = 0;
      check(production.open(production.context, nullptr, RTLD_NOW, caller_pc,
                            hooks, &ignored) == ENOTSUP && !ignored);
      check(production.close(production.context,
                             reinterpret_cast<uintptr_t>(local), hooks) == ENOTSUP);
      check(image_api.release(image_api.context, image_pin, hooks) == ENOTSUP);
      // Only typed atfork leases can borrow the child's frozen live code.
      const auto before_owners = image->ownership.owners();
      const auto before_main = main_image->ownership.owners();
      const auto before_disabled = disabled;
      LoaderCallbackLease borrowed;
      fail_query_allocation = true;
      check(!image_api.retain_callback(image_api.context, 0, callback_address,
                                       hooks, LoaderCallbackKind::AtFork,
                                       &borrowed));
      check(!borrowed.token && borrowed.borrowed_frozen_child &&
            fail_query_allocation && disabled == before_disabled);
      fail_query_allocation = false;
      check(image_api.release(image_api.context, borrowed.token, hooks) == EINVAL);
      check(image_api.retain_callback(image_api.context, 0, callback_address,
                                      hooks, LoaderCallbackKind::AtFork,
                                      &borrowed) == EINVAL);
      borrowed = {};
      check(!image_api.retain_callback(image_api.context, 0, caller_pc, hooks,
                                       LoaderCallbackKind::AtFork, &borrowed));
      check(!borrowed.token && borrowed.borrowed_frozen_child);
      borrowed = {};
      check(image_api.retain_callback(image_api.context, 0, bias + 0x4000,
                                      hooks, LoaderCallbackKind::AtFork,
                                      &borrowed) == ENOENT);
      check(image_api.retain_callback(image_api.context, 0, 1, hooks,
                                      LoaderCallbackKind::AtFork,
                                      &borrowed) == ENOENT);
      check(image_api.retain_callback(image_api.context, caller_pc, caller_pc,
                                      hooks, LoaderCallbackKind::AtFork,
                                      &borrowed) == EINVAL);
      check(image_api.retain_callback(image_api.context, 0, caller_pc, hooks,
                                      static_cast<LoaderCallbackKind>(99),
                                      &borrowed) == EINVAL);
      check(image_api.retain_callback(image_api.context, caller_pc, caller_pc,
                                      hooks, LoaderCallbackKind::Process,
                                      &borrowed) == ENOTSUP);
      check(!borrowed.token && !borrowed.borrowed_frozen_child &&
            image->ownership.owners() == before_owners &&
            main_image->ownership.owners() == before_main &&
            disabled == before_disabled);
      check(service.finalize(hooks) == -ENOTSUP);
      check(client::prepare_loader_fork() == ENOTSUP);
      check(scopes.snapshot() == inherited &&
            service.query_metadata().active_readers() == 1 &&
            image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1);
      _exit(0);
    }
    check(!leave(saved_state));
    int status;
    check(waitpid(child, &status, 0) == child && status == 0);
    pthread_barrier_wait(&reader.finish);
    check(!pthread_join(peer, nullptr));
    check(!pthread_barrier_destroy(&reader.ready));
    check(!pthread_barrier_destroy(&reader.finish));
    check(!service.query_metadata().active_readers() &&
          scopes.snapshot() == inherited);
    // The same release path handles a failed kernel clone without committing
    // child state. The parent remains able to query and mutate afterwards.
    check(!enter(&saved_state) && !client::prepare_loader_fork());
    client::finish_loader_fork(false);
    check(!leave(saved_state));
  }
  DynamicInfo dynamic;
  check(DynamicInfo::open(image->elf, dynamic) == DynamicError::None);
  Address index;
  Elf64_Sym symbol;
  check(dynamic.find_definition(text("tls_zero"), index) &&
        dynamic.symbol(index, symbol));
  tls_module = image->tls.module_id;
  tls_offset = symbol.st_value;
  static_assert(RTLD_DI_LINKMAP == InfoLinkMap &&
                RTLD_DI_TLS_MODID == InfoTLSModid &&
                RTLD_DI_TLS_DATA == InfoTLSData);
  Dl_info address_info{};
  check(LIBC_NAMESPACE::dladdr(function, &address_info) == 1);
  check(!std::strcmp(address_info.dli_sname, "access_tls") &&
        address_info.dli_saddr == function && address_info.dli_fname[0]);
  check(LIBC_NAMESPACE::dladdr(reinterpret_cast<const char *>(function) + 1,
                               &address_info) == 1 &&
        address_info.dli_saddr == function);
  check(LIBC_NAMESPACE::dladdr(reinterpret_cast<void *>(bias + 0x4000),
                               &address_info) == 1 &&
        address_info.dli_fbase == reinterpret_cast<void *>(bias) &&
        !std::strcmp(address_info.dli_fname, "/test/main"));
  check(!LIBC_NAMESPACE::dladdr(reinterpret_cast<void *>(1), &address_info));
  check(LIBC_NAMESPACE::dlerror());
  link_map *map = nullptr;
  size_t module = 0;
  void *unused_tls = reinterpret_cast<void *>(1);
  check(!LIBC_NAMESPACE::dlinfo(local, RTLD_DI_LINKMAP, &map) && map->l_prev &&
        map->l_ld);
  check(!LIBC_NAMESPACE::dlinfo(local, RTLD_DI_TLS_MODID, &module) &&
        module == tls_module);
  check(!LIBC_NAMESPACE::dlinfo(local, RTLD_DI_TLS_DATA, &unused_tls) &&
        !unused_tls && !tls_calls);
  check(LIBC_NAMESPACE::dlinfo(local, 12345, &module) == -1 &&
        LIBC_NAMESPACE::dlerror());
  check(LIBC_NAMESPACE::dlinfo(RTLD_DEFAULT, RTLD_DI_LINKMAP, &map) == -1 &&
        LIBC_NAMESPACE::dlerror());
  Enumeration enumeration{0, argv[1], local, true};
  check(!LIBC_NAMESPACE::dl_iterate_phdr(enumerate, &enumeration) &&
        enumeration.count == 2);
  unsigned stops = 0;
  check(LIBC_NAMESPACE::dl_iterate_phdr(
            [](dl_phdr_info *, size_t, void *p) {
              ++*static_cast<unsigned *>(p);
              return 27;
            },
            &stops) == 27 &&
        stops == 1);
  check(!service.query_metadata().active_readers());
  try {
    LIBC_NAMESPACE::dl_iterate_phdr(
        [](dl_phdr_info *, size_t, void *) -> int { throw 73; }, nullptr);
    check(false);
  } catch (int value) {
    check(value == 73);
  }
  check(!service.query_metadata().active_readers() && !disabled);
  deliver_pending = true;
  try {
    LIBC_NAMESPACE::dl_iterate_phdr(
        [](dl_phdr_info *, size_t, void *) { return 0; }, nullptr);
    check(false);
  } catch (const PendingCancellation &) {
    check(!service.query_metadata().active_readers() && !disabled);
  }
  pthread_t exiting;
  check(!pthread_create(
      &exiting, nullptr,
      [](void *) -> void * {
        LIBC_NAMESPACE::dl_iterate_phdr(
            [](dl_phdr_info *, size_t, void *) -> int {
              pthread_exit(reinterpret_cast<void *>(7));
            },
            nullptr);
        return nullptr;
      },
      nullptr));
  void *exit_value;
  check(!pthread_join(exiting, &exit_value) &&
        exit_value == reinterpret_cast<void *>(7));
  check(!service.query_metadata().active_readers());
  auto *debug = service.query_metadata().debug_record();
  check(debug->r_version == 1 && debug->r_state == 0 && debug->r_brk &&
        debug->r_ldbase == 0x123000);
  check(debug->r_map && debug->r_map->l_next && !debug->r_map->l_next->l_next);
  void *promoted = client::loader_open(
      argv[1], RTLD_NOW | RTLD_NOLOAD | RTLD_GLOBAL, caller_pc);
  check(promoted && promoted != local && !client::loader_error());
  check(client::loader_lookup(RTLD_DEFAULT, "access_tls", caller_pc) ==
        function);
  check(client::loader_lookup(RTLD_NEXT, "access_tls", caller_pc) == function);
  check(!client::loader_lookup(RTLD_NEXT, "access_tls",
                               reinterpret_cast<uintptr_t>(function)));
  check(client::loader_error());
  Worker results[2]{{local}, {promoted}};
  pthread_t threads[2];
  for (unsigned i = 0; i < 2; ++i)
    check(!pthread_create(threads + i, nullptr, worker, results + i));
  for (auto &thread : threads)
    check(!pthread_join(thread, nullptr));
  check(results[0].tls != results[1].tls &&
        results[0].message != results[1].message);
  check(!client::loader_error() && !tls_calls && !disabled);
  auto retained_lease = scopes.acquire();
  const auto *retained = retained_lease.get();
  const auto *retained_images = registry.snapshot();
  UnwindImageView unwind{};
  check(!find_runtime_unwind_image(&scopes,
          reinterpret_cast<uintptr_t>(function), &unwind));
  void *tls_address = client::loader_lookup(local, "tls_zero", caller_pc);
  check(tls_address == &tls_storage);
  check(!LIBC_NAMESPACE::dlinfo(local, RTLD_DI_TLS_DATA, &unused_tls) &&
        unused_tls == tls_address);
  tls_storage = 73;
  void *invalid_handles[] = {RTLD_DEFAULT, RTLD_NEXT, reinterpret_cast<void *>(999)};
  const auto *before_close_queries = service.query_metadata().snapshot();
  for (void *bad : invalid_handles) {
    check(LIBC_NAMESPACE::dlclose(bad) == -1);
    check(LIBC_NAMESPACE::dlerror() && scopes.snapshot() == retained);
  }
  // Cancellation restoration occurs after handle consumption and retirement
  // cleanup. It must not resurrect the handle or strand the writer lock.
  deliver_pending = true;
  try {
    LIBC_NAMESPACE::dlclose(local);
    check(false);
  } catch (const PendingCancellation &) {
    check(!disabled);
  }
  check(LIBC_NAMESPACE::dlclose(local) == -1 && LIBC_NAMESPACE::dlerror());
  check(!client::loader_lookup(local, "access_tls", caller_pc));
  check(client::loader_error());
  check(LIBC_NAMESPACE::dlinfo(local, RTLD_DI_LINKMAP, &map) == -1 &&
        LIBC_NAMESPACE::dlerror());
  check(client::loader_lookup(promoted, "access_tls", caller_pc) == function);
  check(!LIBC_NAMESPACE::dlclose(promoted));
  check(!LIBC_NAMESPACE::dlclose(global));
  // Consuming handles does not publish a graph change while NODELETE or a
  // runtime ticket still retains the image.
  check(service.query_metadata().snapshot() == before_close_queries);
  check(before_close_queries->adds == 2 && !before_close_queries->subs);
  check(scopes.snapshot()->handles.empty());
  check(image->ownership.owners(ModuleOwnership::Kind::Runtime) == 1);
  deliver_pending = true;
  try {
    image_api.release(image_api.context, image_pin, hooks);
    check(false);
  } catch (const PendingCancellation &) {
    check(!disabled);
  }
  check(image_api.release(image_api.context, image_pin, hooks) == EINVAL);
  check(!image->ownership.owners(ModuleOwnership::Kind::Runtime));
  check(registry.snapshot() == retained_images &&
        scopes.snapshot()->unwind->registry == retained->unwind->registry);
  RuntimeScopes::Value value;
  check(RuntimeScopes::lookup(*retained, reinterpret_cast<uintptr_t>(local),
                              text("access_tls"), value) == SymbolError::None);
  check(client::loader_lookup(RTLD_DEFAULT, "access_tls", caller_pc) == function);
  for (unsigned i = 0; i < 3; ++i) {
    void *reopened = client::loader_open(argv[1], RTLD_NOW | RTLD_NOLOAD, caller_pc);
    check(reopened && reopened != local && reopened != promoted);
    check(client::loader_lookup(reopened, "tls_zero", caller_pc) == tls_address);
    check(tls_storage == 73 && registry.snapshot()->images[1] == image);
    check(!LIBC_NAMESPACE::dlclose(reopened) && !LIBC_NAMESPACE::dlerror());
  }
  UnwindImageView after{};
  check(!find_runtime_unwind_image(&scopes,
          reinterpret_cast<uintptr_t>(function), &after));
  check(after.token && after.eh_frame_header == unwind.eh_frame_header);
  release_runtime_unwind_image(&scopes, unwind.token);
  release_runtime_unwind_image(&scopes, after.token);
  check(scopes.snapshot()->handles.empty() && !disabled);
  check(debug->r_map->l_next && debug->r_state == 0);
  // PHDR/debug views retire independently of raw-pointer query pins. An old
  // callback lease retains its list while new readers see the deletion.
  RuntimeQueries retiring_queries(page);
  check(!retiring_queries.prepare(*retained_images));
  retiring_queries.publish();
  {
    auto reader = retiring_queries.acquire();
    ImageRegistry::Snapshot reduced{retained_images->generation,
                                    {retained_images->images.data(), 1}};
    check(!retiring_queries.prepare(reduced));
    retiring_queries.publish();
    check(retiring_queries.snapshot()->records.size() == 1);
    check(retiring_queries.snapshot()->adds == retained_images->images.size() &&
          retiring_queries.snapshot()->subs == retained_images->images.size() - 1);
    check(retiring_queries.debug_record()->r_state == 0 &&
          !retiring_queries.debug_record()->r_map->l_next);
    check(RuntimeQueries::record(*reader.get(), image));
    check(!retiring_queries.readers_drained(image));
    check(retiring_queries.collect_snapshots() == -EBUSY);
  }
  check(retiring_queries.readers_drained(image));
  check(!retiring_queries.collect_snapshots());
  check(image->ownership.is_permanent() && image->ownership.retire() == -EBUSY);
  // Process exit during an initializer cannot wait for its outer mutation
  // guard to unwind: exit never returns. Only completed dependencies finalize.
  {
    ImageRegistry::Image dependency{}, pending{};
    ImageRegistry::Image *records[] = {&dependency, &pending};
    for (auto *record : records) {
      record->elf = main;
      record->dynamic = main_dynamic;
      record->startup = true;
      record->discovered = true;
    }
    const ImageRegistry::Image *first[] = {&dependency};
    const ImageRegistry::Image *both[] = {&pending, &dependency};
    pending.dependencies = first;
    ImageRegistry::Snapshot seed{1, first}, all{2, both};
    RuntimeInitializers partial;
    RuntimeInitializers::Batch completed(page), unfinished(page);
    check(!partial.prepare(seed, completed));
    check(!partial.attach(completed, seed));
    check(!partial.adopt_startup(completed, first));
    check(!partial.prepare(all, unfinished, true));
    check(!partial.attach(unfinished, all));
    RuntimeAPI exiting(page, registry, scopes, partial, stack, environment,
                       {&registry, resolve}, exit_initializer, nullptr, nullptr,
                       exit_finalizer);
    exit_service = &exiting;
    // The injected exit callback returns only in this host model. The
    // initializer scheduler reports its stopped plan instead of resuming it.
    const long exit_result = exiting.run_startup(unfinished, hooks);
    if (exit_result != -ECANCELED)
      std::fprintf(stderr, "stopped startup result=%ld initializers=%u fini=%u\n",
                   exit_result, exit_initializers, exit_count);
    check(exit_result == -ECANCELED);
    check(exit_initializers == 1 && exit_count == 2);
    check(exit_trace[0] == bias + 0x2010 && exit_trace[1] == bias + 0x2004);
    check(!exiting.finalize(hooks) && exit_count == 2 && !disabled);
    exit_service = nullptr;
  }
  std::puts("image query, reentrant enumeration, nonallocating TLS and "
            "debugger record checks passed");
  std::puts("logical close, stale handles, balanced reopen and resident TLS/unwind checks passed");
  std::puts("runtime API linked opens, flags, caller scopes, zero symbols, "
            "TLS bridge and per-thread error checks passed");
}
