Controlled Linux thread operations
=================================

``<llvm-libc/thread_sync.h>`` is a Linux extension. Its initial provider is
MMIX's PLATFORM runtime with threaded libc, cancellation windows and unwind
roots. The versioned query reports the ABI size, participation scope,
operation bits and mandatory failure policy. Header availability alone does
not establish that a provider was selected.

The supported domain is closed: all participants must be created through
LLVM libc's managed thread lifecycle. Public ``clone``, raw clone syscalls,
Go/CGo and other unmanaged runtimes are outside this contract. An observed
unregistered task causes rejection before mutation; procfs enumeration does
not protect against concurrent unmanaged creation. A departing task can remain
visible briefly after withdrawal, also causing an ``ENOTSUP`` rejection. This
is not successful synchronization of a subset. Procfs must be mounted.

The six-argument entry accepts capset V3 with pid zero, PR_SET_KEEPCAPS,
PR_SET_SECUREBITS, PR_CAPBSET_DROP, PR_CAP_AMBIENT RAISE/LOWER/CLEAR_ALL,
and getpid as a uniform-result control. Unused arguments must be zero.
Unsupported numbers, subcommands, versions and argument shapes return
``ENOTSUP`` before mutation. Per-thread queries and arbitrary callbacks are
not supported. Capability indices are bounded by the provider's Linux UAPI.

capset inputs are copied with process_vm_readv before parking participants.
Faults and staging transport failures return their errors without mutation;
unsupported capset versions do not perform kernel version write-back.
Seccomp policy must admit the rendezvous, staging and read-back syscalls.

A shared lifecycle gate serializes requests with credential operations,
creation, withdrawal and fork. Participants park before the caller executes.
A caller failure releases them without executing the operation. After caller
success they execute and compare both results and affected security state.
No allocation, public callback or loader operation occurs while peers park.
Existing credential setters retain their peer-first policy.

Private signals are wakeup hints, not requests supplied by the application.
Release/acquire pending words publish the owned request. The gate pins every
control until all departures; request storage is never reused while a handler
can access it. Duplicate or late wakeups cannot execute a completed request.
This quiescence protocol avoids TID reuse without a public transaction token.

Partial changes cannot generally be undone. A disagreement, lost participant
or irrecoverable transport/read-back failure terminates through exit_group(127)
without exit handlers. PSX_IGNORE and PSX_WARNING cannot weaken this policy.
Waits do not impose an arbitrary scheduling deadline or return with outstanding
participants; external watchdog expiration is not successful completion.

Calls require an ordinary, recovered runtime context. Signal handlers,
forced-cleanup contexts, vfork children and exec-only fork children are rejected.
A fully recovered fork or _Fork child can use its fresh membership. The entry
adds no deferred cancellation point, suppresses cancellation while owning the
transaction, restores its previous state after draining, and preserves errno
on success and on interrupted peers.

This is coordinated execution, not simultaneous kernel-atomic mutation. It
does not prevent old-state execution before all participants have parked or
hide intermediate states from external observers.
