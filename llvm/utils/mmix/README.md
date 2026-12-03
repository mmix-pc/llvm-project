# MMIX Linux cross-toolchain

Run from the top of this LLVM checkout. Replace each placeholder with a local
path. Use an empty build directory and a separate, new installation prefix.

```sh
python3 llvm/utils/mmix/build-linux-toolchain.py \
  --linux-source '<linux-source-dir>' \
  --build-dir '<build-dir>' \
  --prefix '<install-prefix>'
```

Use a Linux host with native C and C++ compilers, Python 3, CMake, Ninja, Git,
GNU make, rsync and the normal LLVM, LLDB and kernel header build prerequisites.
The Linux checkout must contain `arch/mmix`. Use `--jobs N` to set compilation
parallelism (default 4). A complete host LLVM and LLDB build needs substantial
disk space. Build and installation paths may be outside either checkout.

The script builds the host tools with MMIX as Clang's default target, exports
Linux UAPI directly into the staged sysroot and builds the static and shared
LLVM runtimes using those tools. The Linux sysroot is
`sysroots/mmix-unknown-linux`; the default driver configuration locates it
relative to `bin`. Generic builtins are installed in a separate Clang resource
directory for explicit `--target=mmix-unknown-unknown` builds.
The staged installation is published after link and relocation checks.
Linux provides the kernel headers. LLVM supplies the toolchain, libc, dynamic
loader, compiler-rt and C++ runtime libraries. The build uses local sources.

NDBM is excluded from the default SDK: neither `ndbm.h` nor the `dbm_*`
providers are installed. Custom libc CMake builds can explicitly enable
`LIBC_MMIX_BUILD_NDBM=ON` together with `LIBC_MMIX_BUILD_CORE=ON` to select
both the header and implementation.

## Incremental builds and updates

The default `--mode full` still requires an empty build directory. It now keeps
its compiler and development sysroot at fixed paths under `<build-dir>/sdk`.
The final installation is a separate copy and remains relocatable. Reuse that
build directory for development updates:

```sh
python3 llvm/utils/mmix/build-linux-toolchain.py \
  --mode incremental --linux-source '<linux-source-dir>' \
  --build-dir '<same-build-dir>' --prefix '<new-candidate-prefix>'
```

Add `--plan` to inspect the update policy without writing files. Every component
is visited; unchanged Ninja builds do no compilation. Configuration is reused
when its inputs match. Same-path compiler replacement recreates affected target
builds; linker/provider changes invalidate final ELF links. Unchanged installed
files retain their timestamps. Header removals are reconciled by ownership.
Old build directories without the new state cannot be reused: start one full
build with this driver first. Do not move the reusable build directory.

An existing installation produced by this driver can be replaced explicitly:

```sh
python3 llvm/utils/mmix/build-linux-toolchain.py \
  --mode incremental --linux-source '<linux-source-dir>' \
  --build-dir '<same-build-dir>' --prefix '<existing-install-prefix>' \
  --replace-managed
```

The destination must be a real directory with the complete ownership manifest.
Modified owned files and third-party collisions are rejected. Unrelated files
are preserved. Replacement requires host `renameat2(RENAME_EXCHANGE)` and keeps
the previous installation at the path recorded in `state/build.json`; unsupported
hosts can publish a new prefix instead. Build and publication locks exclude
other driver writers. Concurrent manual edits to either tree are unsupported.

After interruption, rerun `--mode incremental` to finish the private build.
If a publication journal remains, use the same paths with
`--recover-publication` first. Recovery reports whether exchange happened and
retains the candidate/previous tree for inspection; it does not blindly replay
an ambiguous transaction. The published installation is never used as a mutable
build sysroot. `--mode full` with another empty build directory remains the way
to perform a completely independent rebuild.

Exact source identities and per-component reuse provenance are recorded in the
manifest, rather than embedding a Git revision into every host executable
(`LLVM_APPEND_VC_REV=OFF`). Committing an unrelated libc change therefore does
not change the compiler's bytes solely to update its version string.
