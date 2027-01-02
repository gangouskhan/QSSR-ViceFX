# Building QSSR + ViceFX

The published v0.2.0 ELF is the unchanged combined-r5 payload confirmed working
by the console tester. Its filename is `QSSR-ViceFX-v0.2.0.elf`; the internal
build identifier remains `combined-r5`. Current source produces combined-r5;
upstream notices and source are preserved. The full source build supports QSSR
and the custom ViceFX integration on 01.002.001 and 01.003.001.

## Offline checks

Use Linux x86-64 with Clang/LLVM, Python 3 and Unicorn 2.1.4:

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-test.txt
python -B toolchain/test-combined.py
```

These checks need no console or QSSR PRX. They exercise the actual native Trainer
adapter across pause/resume, menu registration and rollback, memory accounting,
ASLR initialization, SDK-call synchronization and the QSSR renderer/menu code
under emulation on both game versions. They also cover three regional IDs,
firmware initialization failures, locked/unreadable code, the QSSR-only memory
budget and a QSSR-only launch followed by a combined launch. They do not prove
every hardware configuration works.

## Legacy build using the existing release

This legacy path retains the exact tested v0.1.0 ViceFX module and rebuilds its
host. It does not provide ViceFX on 01.003.001; use the full source build below
for the two-version v0.2.0 payload.
It needs an installed loader SDK and your unchanged `QSSR-ViceFX-v0.1.0.elf`;
PS5SX2 and the module SDK are not required. The input SHA-256 must match the
published release (`43191c79a7f2e489e054cb67b5f74a023fa0ae29167d7f22ae86f7e7605932c3`).

Prepare the SDK once, using an installed SDK v0.50 as the base and a checkout of
[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk):

```sh
python3 toolchain/setup-loader-sdk.py \
  --source /path/to/sdk-source \
  --base-sdk /path/to/ps5-payload-sdk \
  --output toolchain/sdk-current
python3 toolchain/build-compat.py \
  --original /path/to/QSSR-ViceFX-v0.1.0.elf \
  --loader-sdk toolchain/sdk-current
```

The installer reads the pinned revision below from the Git checkout, rebuilds
CRT and libc together, and installs matching headers and wrappers into a new
directory. It does not alter the source checkout or base SDK. It refuses to
overwrite an existing output directory.

Output: `dist/ps5-qssr-vicefx-combined-r3.elf` and
`dist/combined-r3-build.json`. The build verifies that the embedded ViceFX module
is byte-identical to v0.1.0, both QSSR cores are linked, the three regional IDs
are present, and the old firmware-range refusal is absent.

This artifact has **QSSR + ViceFX on 01.002.001** and **QSSR only on 01.003.001**.
It is not a universal game-version or firmware guarantee.

## Payload toolchains

The payload SDKs, PS5SX2 checkout and local lighting input are build dependencies;
they are not included in this repository. The build expects:

```text
TOOLS/
  sdk285/              module SDK v0.42 plus the AGC link stubs
  sdk-current/         payload SDK with the pinned CRT, libc and matching headers
  bin/ps5-native-tool  native/tool/ SCE linker tool
PS5SX2/                native tooling, headers and Vulkan headers
```

The updated CRT revision used in the tested build is
`dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0` from
[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk).
The earlier [upstream build notes](docs/upstream/VICEFX-BUILD.md) describe the
module toolchain, Vulkan driver and `toolchain/setup.sh`. The combined build
uses the updated loader SDK directory above rather than the original loader CRT.
`--loader-sdk /path/to/installed-sdk` overrides automatic SDK selection.
For existing setups, `sdk-fw1360-1442/` and then `ps5-payload-sdk/` remain fallback
directory names. A directory name is not proof of firmware support.

Supply your own official ViceFX 1.1.2 ELF as the local WINDY NATURAL table input.
The extractor checks the pinned input SHA-256:
`cf5eff9bae0304ed0cdcc5754f220e74360007a3027e7c26048a41e4bbafe461`.
It writes the unchanged table only into isolated temporary staging.
No QSSR PRX, Lossless.dll or FSR4 model input is used to build this payload.

```sh
python3 toolchain/build-native.py --combined --revision r5 \
  --tools /path/to/TOOLS \
  --ps5sx2 /path/to/PS5SX2 \
  --vicefx-release /path/to/ps5-vicefx-1.1.2.elf
python3 toolchain/audit-native.py --combined --revision r5 --full-0103
```

Output: `dist/ps5-qssr-vicefx-combined-r5.elf`. Do not reuse the earlier r1 module:
that would omit the Trainer correction and diagnostic bridge.

The build stages its own temporary source/SDK copies and does not deploy to a
console. Regenerating the native Settings schema and tests requires a host C++20
compiler. Binary checksums may differ between rebuilds because of build metadata.

## Included ViceFX game-version data

The source includes all three verified 01.003.001 headers under `native/one/`:

- `game_build_0103.h`: addresses, operands, fingerprints and combined scratch locations.
- `game_patches_0103.h`: original and replacement bytes for all 32 game patches.
- `game_tc_0103.h`: lighting layout and variable mapping.

`game_0103_provenance.json` records the source release and executable hashes,
validation counts and combined layout aliases. No game executable is included.
The original 01.002.001 mappings remain unchanged. In 01.003.001 the published
input data and loader data use free gaps around the existing Settings objects.
Hook initialization writes only its active allocation-log prefix, preserving
neighbouring data on both versions.

The standard source build requires the complete set, stages it into both host
and backend, and runs the address/patch/lighting tests. A replacement set can
be supplied with `--game-data-0103 /path/to/headers`. A retained module cannot
be mixed with new game tables. Set `GB_ELF_0103=/path/to/your/eboot.elf` to also
validate original bytes against your own plaintext executable during the build.

The full build writes `dist/combined-r5-build.json` alongside the ELF with
payload, module, SDK runtime and game-table hashes. Other game versions require
matching QSSR renderer/menu data as well as ViceFX data.

## Provenance

- ViceFX baseline: `2e7394dc9fe2834bf8cfbae1bb8f3dfef949ed46`.
- VI.QSSR snapshot: `1ac5d6a8145204eecaa59280733b77db186ebcc2` plus the tested
  b12-sdkmatch1 local changes, included under `native/viqssr/`.
- Native-menu framework: Leonida EE
  `385476fa1b106335c94c5f231cd32f56bde9db0c`; retained helper hashes are in
  `native/leonida/framework-provenance.json`.

`native/viqssr/SOURCE-SNAPSHOT.json` records the original copied source hashes
before integration edits. Generated adapter headers are included, and the device
source/build scripts are retained beside them.
