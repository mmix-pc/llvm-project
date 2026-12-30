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

## Host compiler selection

For a new build both drivers prefer native `clang` and `clang++`. They
search PATH for a matching pair in the same directory, skipping cross
compilers. If no native Clang pair qualifies, they try `gcc` and `g++`.
The drivers check the target architecture, Linux target, compiler family
and major/minor version. Use `--plan` to inspect `host_compilers`.

Set `CC` and `CXX` to executable names or paths to override the default.
For example, to select GCC for a fresh SDK build:

```sh
CC=gcc CXX=g++ python3 llvm/utils/mmix/build-linux-toolchain.py \
  --linux-source '<linux-source-dir>' --build-dir '<build-dir>' \
  --prefix '<install-prefix>'
```

With one override, the driver looks for its conventional sibling in
the same directory. Invalid overrides and build failures stop the build.
Incremental runs retain their recorded drivers, including existing GCC
builds. Use a fresh build directory to switch compilers. This policy
applies to SDK host tools and host generators. Target builds keep using
the MMIX cross compiler.

## Optional Linux runtime tests

An x86-64 Linux host can run the atomic fork and spawn-event fixtures
independently of the compiler used to build LLVM. Set the following
variables for llvm-lit. Use a native Clang C++ driver and a matching
MMIX Linux SDK. Run from the LLVM checkout root.

```sh
MMIX_HOST_CLANGXX='<native-clang++>' \
MMIX_SPAWN_SYSROOT='<install-prefix>/sysroots/mmix-unknown-linux' \
  '<build-dir>/bin/llvm-lit' -j4 -sv --show-unsupported \
  llvm/test/Other/MMIX/compiler-rt-linux-atomic-fork.test \
  llvm/test/Other/MMIX/libc-linux-atomic-fork-rollback.test \
  llvm/test/Other/MMIX/libc-linux-spawn-event-transport.test \
  llvm/test/Other/MMIX/libc-linux-spawn-event-parent.test
```

The host override applies only to the Clang-specific fixtures. Without
it the atomic tests retain the build compiler selection. A supplied
sysroot enables the parent test and uses its `usr/include` for the
transport test. An explicit `MMIX_SPAWN_UAPI` overrides that directory
and can also enable transport by itself. It must contain `asm/spawn.h`,
`asm/unistd.h` and `asm/unistd_64.h`. The parent test also needs
`usr/include/spawn.h` under the sysroot. With a sysroot and no explicit
host driver, lit tries the build's Clang or a native clang++ on PATH.
Invalid explicit inputs fail discovery. Transport without host Clang
checks target code only. Native injection and MMIX object checks do
not establish guest execution.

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

To avoid accumulating old SDK directories, add `--discard-previous` to the
replacement command. Once the validated SDK has been published, the driver
deletes this transaction's previous installation (the directory ending in
` relocated`). This applies to both full and incremental builds. Without this
option the previous installation remains available for rollback. The option
does not sweep backups from earlier transactions or unrelated directories.
`--plan` reports the selected retention policy without changing files.

After interruption, rerun `--mode incremental` to finish the private build.
If a publication journal remains, use the same paths with
`--recover-publication` first. Recovery reports whether exchange happened and
retains unpublished candidates for inspection. For a completed exchange,
recovery retains the previous tree by default, or resumes its deletion if the
original publication specified `--discard-previous`. It validates the new
installation and the old directory's recorded identity before cleanup, including
when a previous deletion only partially completed. Do not pass
`--discard-previous` to recovery: recovery follows the journal's saved policy.
A cleanup failure leaves the journal for retry; it does not roll back the new
installation. The published installation is never used as a mutable
build sysroot. `--mode full` with another empty build directory remains the way
to perform a completely independent rebuild.

Exact source identities and per-component reuse provenance are recorded in the
manifest, rather than embedding a Git revision into every host executable
(`LLVM_APPEND_VC_REV=OFF`). Committing an unrelated libc change therefore does
not change the compiler's bytes solely to update its version string.

## Hosted compiler runtime

The SDK's final runtime stage includes hosted compiler-rt builtins, built with
`COMPILER_RT_MMIX_BUILD_HOSTED_BUILTINS=ON` after libc/pthread are available.
This provides Clang interpreter's emulated-TLS runtime dependency. The native
entry point reuses this archive; it does not rebuild compiler-rt. An older SDK
without `__emutls_get_address` is rejected with instructions to update the SDK.
Bootstrap and Generic/bare-metal builtins remain freestanding. Unchanged SDK
updates keep the hosted resource archive instead of temporarily restoring the
bootstrap archive and causing unnecessary links.

The hosted Linux stage also installs `libclang_rt.profile.a` in the
target resource directory. Use `-fprofile-instr-generate` or
`-fprofile-generate` for both compilation and final linking. Clang includes
the runtime automatically with the default libraries. Run the resulting
program on MMIX Linux and transfer the raw profile files to the host.
Use the SDK's `llvm-profdata merge` and the corresponding
`-fprofile-instr-use=<file>` or `-fprofile-use=<file>` option for recompilation.
Keep front-end and IR profiles separate. The SDK checks both kinds of
instrumented links before publication and after relocation.

## ThinLTO

Pass `-flto=thin` to Clang when compiling and linking. The SDK uses
LLD's local ThinLTO backend. For example, build a Linux PIE from two
translation units and limit parallel code generation to four jobs.

```sh
'<install-prefix>/bin/clang' -O2 -flto=thin -flto-jobs=4 main.c helper.c -o app
```

For separate builds, compile each participating source with
`-O2 -flto=thin -c`, use `llvm-ar` for bitcode archives and pass
`-O2 -flto=thin` again at the final link. Native objects can participate
in the same link. The usual `-static`, `-no-pie` and `-shared -fPIC`
options still select the output role. Relocatable links with LTO
(`-r`) remain unsupported.

## Profile-guided optimization on MMIX Linux

Use the same SDK for training, host-side merging and recompilation. For
example, build a PIE from your own `app.c` on the host. Set `SDK` to the
absolute path of the installation, including after moving it.

```sh
"$SDK/bin/clang" -O2 -pthread -fPIE -pie -fprofile-instr-generate \
  app.c -Wl,--threads=1,--gc-sections -o train
```

Copy `train` to MMIX Linux with the matching loader and shared libraries.
Run it to normal exit in a new writable directory with representative
inputs. Check the application result and the file. A failed write can
leave the application exit status unchanged.

```sh
LLVM_PROFILE_FILE=app.profraw ./train
test -s app.profraw
```

Transfer the raw file unchanged to the host. Check the instrumentation
level, function names and counts before using the index. Keep the source
names, contents and code generation options unchanged.

```sh
"$SDK/bin/llvm-profdata" merge --failure-mode=any app.profraw -o app.profdata
"$SDK/bin/llvm-profdata" show --all-functions --counts app.profdata
"$SDK/bin/clang" -O2 -pthread -fPIE -pie -fprofile-instr-use=app.profdata \
  app.c -Wl,--threads=1,--gc-sections -o optimized
```

Run `optimized` on MMIX Linux with both training and independent inputs.
For IR instrumentation, replace the two flags with `-fprofile-generate`
and `-fprofile-use=app.profdata` and start with fresh files. Keep each
mode and build separate even if the merge tool accepts mixed inputs.

For a static program use `-fno-pic -static` in place of `-fPIE -pie`.
For a shared library use `-fPIC -shared`. Use `-fprofile-update=atomic`
when training threaded code. Give separate processes distinct files with
`%p`. Include `%m` for multiple instrumented images in one process, for
example `LLVM_PROFILE_FILE='run-%p-%m.profraw'`. Merge only compatible
inputs and count each raw file once.

## Tools running on MMIX Linux

Use the same checkout to cross-build LLVM tools, Clang and LLD for a target
root filesystem. This entry point builds host generators from that checkout
and uses an existing SDK's compiler and MMIX Linux sysroot:

```sh
python3 llvm/utils/mmix/build-linux-native-tools.py \
  --sdk '<sdk-prefix>' \
  --build-dir '<native-tools-build-dir>' \
  --prefix '<native-tools-package-dir>'
```

The output is an independent rootfs-relative package (`usr/bin`, `usr/lib`,
headers and support resources), with MMIX executables and a separate ownership
manifest at `usr/share/mmix/linux-native-tools.json`. Do not use a live rootfs
as the package prefix. The rootfs assembler supplies matching Linux UAPI and
libc/C++ development/runtime files from the SDK; this command supplies the
compiler tools, Clang resource headers and compiler-rt resources. Target Clang
uses the guest `/` sysroot, not an embedded host SDK path. SDK and target Clang
resource versions must match. LLDB/Python in the SDK are host tools and are not
included in this target compiler-tool package.

Reuse the native build directory for incremental updates:

```sh
python3 llvm/utils/mmix/build-linux-native-tools.py \
  --sdk '<sdk-prefix>' \
  --build-dir '<same-native-tools-build-dir>' \
  --prefix '<native-tools-package-dir>' \
  --mode incremental --replace-managed --discard-previous
```

`--mode full` requires an empty build directory; `--plan` writes nothing.
The build directory must remain at its original location. Unchanged builds
reuse Ninja results. Changed SDK compiler bytes recreate the target build;
linker/runtime changes invalidate links. Private sysroot/resource mirrors keep
unchanged timestamps and refresh changed contents, so header dependency tracking
also works after an SDK update with older timestamps. Host generators are built
incrementally before target tools. Source/SDK identities are recorded and checked
before publication; the SDK lock prevents concurrent replacement by these drivers.
Update the SDK separately when its compiler or runtime inputs need rebuilding.

The target configuration uses Release, assertions, threads, exceptions and RTTI,
with the MMIX backend and explicit LLVM runtime providers. Optional external
library dependencies are disabled. No target programs run during configuration.
Publication checks MMIX ELF identity and required tool presence; it does not
claim guest execution or self-hosting. Run application-level validation in the
intended MMIX Linux rootfs after integration.

Managed replacement, `--discard-previous` and `--recover-publication` have the
same transaction semantics as SDK publication, but native packages and SDKs
cannot replace each other. Only the selected independent package directory is
published; unrelated rootfs files are outside this driver's ownership.

`llvm-exegesis` is explicitly excluded because it has no MMIX measurement
backend. `--plan` reports this exclusion. The remaining configured LLVM, Clang
and LLD tools are built normally.

## Clang driver configuration

The SDK installs its target configuration in `etc/clang` under the SDK prefix.
Clang searches `../etc/clang` relative to its executable directory. The sysroot
uses `<CFGDIR>/../../sysroots/mmix-unknown-linux`, so moving the complete SDK
preserves automatic discovery. The target tool package installs configuration
in `etc/clang` at its root, for `/etc/clang` in the MMIX system. Native Clang
uses that absolute system directory and the guest `/` sysroot.

Incremental managed publication removes the previous owned `bin/*.cfg` (SDK)
or `usr/bin/*.cfg` (native package) files. Unrelated files remain untouched;
modified owned files retain the usual conflict protection. Both target triple
spellings keep their configurations, and `--no-default-config` still disables
automatic configuration loading.
