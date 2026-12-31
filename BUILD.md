# Building QSSR + ViceFX

The release ELF is the tested combined-r2 build. The complete integration source
is included in this repository; upstream notices and source are preserved.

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
under emulation. They do not prove every hardware configuration works.

## Payload toolchains

The payload SDKs, PS5SX2 checkout and local lighting input are build dependencies;
they are not included in this repository. The build expects:

```text
TOOLS/
  sdk285/              module SDK v0.42 plus the AGC link stubs
  sdk-fw1360-1442/      payload SDK with the pinned updated CRT
  bin/ps5-native-tool  native/tool/ SCE linker tool
PS5SX2/                native tooling, headers and Vulkan headers
```

The updated CRT revision used in the tested build is
`dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0` from
[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk).
The earlier [upstream build notes](docs/upstream/VICEFX-BUILD.md) describe the
module toolchain, Vulkan driver and `toolchain/setup.sh`. The combined build
uses the updated loader SDK directory above rather than the original loader CRT.

Supply your own official ViceFX 1.1.2 ELF as the local WINDY NATURAL table input.
The extractor checks the pinned input SHA-256:
`cf5eff9bae0304ed0cdcc5754f220e74360007a3027e7c26048a41e4bbafe461`.
It writes the unchanged table only into isolated temporary staging.
No QSSR PRX, Lossless.dll or FSR4 model input is used to build this payload.

```sh
python3 toolchain/build-native.py --combined --revision r2 \
  --tools /path/to/TOOLS \
  --ps5sx2 /path/to/PS5SX2 \
  --vicefx-release /path/to/ps5-vicefx-1.1.2.elf
python3 toolchain/audit-native.py --combined --revision r2
```

Output: `dist/ps5-qssr-vicefx-combined-r2-fw1360-1442.elf`. The distributable
release name is `QSSR-ViceFX-v0.1.0.elf`. Do not reuse the earlier r1 module:
that would omit the Trainer correction and diagnostic bridge.

The build stages its own temporary source/SDK copies and does not deploy to a
console. Regenerating the native Settings schema and tests requires a host C++20
compiler. Binary checksums may differ between rebuilds because of build metadata.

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
