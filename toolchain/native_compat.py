"""Shared build inputs and artifact names; no firmware offsets are invented here."""
from pathlib import Path

GAME_DATA_0103 = ('game_build_0103.h', 'game_patches_0103.h', 'game_tc_0103.h')


def loader_sdk(tools, explicit=None):
    candidates = [Path(explicit)] if explicit is not None else [
        Path(tools)/name for name in ('sdk-current', 'sdk-fw1360-1442', 'ps5-payload-sdk')]
    for path in candidates:
        if all((path/item).is_file() for item in
               ('bin/prospero-clang', 'target/lib/crt1.o', 'target/include/ps5/kernel.h')):
            return path.resolve()
    raise ValueError('No installed loader SDK found. Run toolchain/setup-loader-sdk.py or pass --loader-sdk.')


def game_data_0103(directory, required=False):
    directory = Path(directory)
    present = [(directory/name).is_file() and (directory/name).stat().st_size > 0 for name in GAME_DATA_0103]
    if (required or any(present)) and not all(present):
        missing = ', '.join(name for name, exists in zip(GAME_DATA_0103, present) if not exists)
        raise ValueError(f'Incomplete 01.003.001 backend data in {directory}: missing {missing}')
    return [directory/name for name in GAME_DATA_0103] if all(present) else []


def artifact_name(combined, revision):
    if combined:
        suffix = '-fw1360-1442' if revision in ('r1', 'r2') else ''
        return f'ps5-qssr-vicefx-combined-{revision}{suffix}.elf'
    return 'ps5-vicefx-native.elf'
