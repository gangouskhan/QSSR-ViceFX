"""Offline checks after building. No console connection."""
import argparse
import re
from pathlib import Path
import os
import subprocess
import sys

ROOT=Path(__file__).resolve().parent
OBJ=ROOT/"src/obj"
VERSIONS=("01.003.001","01.002.001")


def run(*cmd):
    subprocess.run(cmd,check=True,cwd=ROOT)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--leonida",action="append",default=[],type=Path,
                        help="optional Leonida Enhanced checkout for shared menu tests, repeat for more releases")
    parser.add_argument("--reference",type=Path,help="optional tested PSML PRX for the disk metadata test")
    parser.add_argument("--version",choices=VERSIONS,help="test a single game version (default: all)")
    args=parser.parse_args()
    targets=(args.version,) if args.version else VERSIONS
    for BUILD in targets:
        generated=OBJ/BUILD
        if not (generated/"qssr_code.h").exists():
            parser.error(f"Run build.py first (missing {generated/'qssr_code.h'})")
        live="QS_BUILT_LIVE_INPUT 1" in (generated/"qssr_code.h").read_text()

        def check(name,*extra,arguments=()):
            out=OBJ/(f"{name}_{BUILD}"+(".exe" if os.name=="nt" else ""))
            run(os.environ.get("QSSR_HOST_CLANG","clang"),"-m64","-std=c11","-D_CRT_SECURE_NO_WARNINGS",
                "-Isrc","-I",ROOT/"src/game"/BUILD,"-I",generated,"-Wall","-Wextra","-Werror",
                "-Wno-unused-function",*extra,ROOT/"tests"/(name+".c"),"-o",out)
            run(out,*arguments)

        macros=["-DVI_QSSR_LIVE_INPUT"] if live else []
        ssl=ROOT/"third_party/bearssl"
        check("test_module",*macros,"-I",ssl/"inc","-I",ssl/"src",ssl/"src/hash/sha2small.c",
              ssl/"src/codec/dec32be.c",ssl/"src/codec/enc32be.c",
              arguments=[args.reference.resolve()] if args.reference else [])
        check("test_sdk_match",*macros,"-I",ssl/"inc","-I",ssl/"src",ssl/"src/hash/sha2small.c",
              ssl/"src/codec/dec32be.c",ssl/"src/codec/enc32be.c",
              arguments=[args.reference.resolve()] if args.reference else [])
        check("test_host",*macros)
        # The mock combines two separately compiled translation units.
        check("test_renderer","-Wno-ignored-attributes",*macros)
        check("test_menu")
        run(sys.executable,"-B","tests/test_pages.py","--version",BUILD)
        for item in args.leonida:
            src=item.resolve()/"src"
            release=re.search(r'#define\s+VERSION\s+"([0-9.]+)"',(src/"leonida.h").read_text(encoding="utf-8"))[1]
            check("test_menu",f'-DLE_FIXTURE="{release}"',"-I",src/"game"/BUILD,"-I",src)
            run(sys.executable,"-B","tests/test_pages.py","--version",BUILD,"--shared",release)
        run(sys.executable,"-B","tests/test_abi.py","--version",BUILD)


if __name__=="__main__":
    main()
