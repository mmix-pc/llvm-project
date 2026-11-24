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
