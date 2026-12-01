Password database locking
=========================

``lckpwdf`` and ``ulckpwdf`` use a process-owned ``fcntl`` write lock over
``/etc/.pwd.lock``. They interoperate with other users of that record-lock
protocol, not with ``flock`` or open-file-description locks. The lock file is
created with mode 0600 and is never unlinked by these interfaces. The owned
descriptor has ``FD_CLOEXEC``.

An uncontended acquisition does not read the clock. After detecting contention,
the implementation retries at intervals of at most 20 milliseconds against a
120-second monotonic deadline. Interrupted sleeps do not restart this budget.
This budget leaves headroom for slow durable database updates under contention.
Scheduling delays can postpone the return beyond the deadline. No application
signal handler, signal mask or alarm is changed, and no new deferred cancellation
point is introduced. These functions are not async-signal-safe or safe against
arbitrary asynchronous cancellation.

Both interfaces return zero on success and -1 with errno on failure. Expiration
sets ``ETIMEDOUT``; an already-held or in-progress operation sets ``EBUSY``;
unlocking without a descriptor sets ``EINVAL``. Underlying errors are preserved.
Failed acquisition closes its descriptor without replacing the primary error.
Close is never retried, including on EINTR.

Ownership is process-global, not recursive or tied to a thread. Applications
must coordinate users of the password lock, other opens/closes of the same inode,
and fork. Closing any descriptor for that inode releases the process's POSIX
record locks. Fork copies the descriptor and library state but does not inherit
the parent's record lock. A child can discard the inherited descriptor with
``ulckpwdf`` before attempting its own acquisition; this does not release the
parent's lock. Concurrent fork during an in-progress call is outside this
interface's supported usage. Normal process exit releases record locks, and
exec closes the internal descriptor.
