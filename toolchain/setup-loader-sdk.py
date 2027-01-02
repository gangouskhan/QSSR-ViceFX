#!/usr/bin/env python3
"""Install the pinned payload runtime in a new SDK directory, without root."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

SDK_REV = 'dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path,required=True,help='ps5-payload-dev/sdk Git checkout containing the pinned revision')
    p.add_argument('--base-sdk',type=Path,required=True,help='installed v0.50 SDK (supplies the library stubs)')
    p.add_argument('--output',type=Path,default=Path(__file__).resolve().parent/'sdk-current')
    args=p.parse_args()
    output=args.output.resolve()
    if output.exists():p.error('Output already exists; choose a new directory to preserve the installed SDK.')
    if not (args.base_sdk/'target/lib/crt1.o').is_file():p.error('--base-sdk is not an installed SDK')
    for tool in ('git','make','clang','ld.lld','llvm-ar','llvm-config'):
        if not shutil.which(tool):p.error('Missing build tool: '+tool)
    # Read committed sources only, independent of local edits or old objects.
    with tempfile.TemporaryDirectory(prefix='vicefx-loader-sdk-') as td:
        temp=Path(td);source=temp/'source';source.mkdir()
        archive=temp/'source.tar'
        with archive.open('wb') as stream:
            subprocess.run(['git','-C',str(args.source),'archive',SDK_REV],stdout=stream,check=True)
        with tarfile.open(archive) as tar:tar.extractall(source,filter='data')
        sdk=temp/'sdk'
        shutil.copytree(args.base_sdk,sdk,symlinks=True)
        # Rebuild CRT, libc and headers together. A newer CRT alone can leave
        # stale libc wrappers or firmware declarations in the build.
        for component in ('crt','libc','include','host'):
            subprocess.run(['make','-C',str(source/component),f'DESTDIR={sdk}','install'],check=True)
        manifest={'source':'https://github.com/ps5-payload-dev/sdk','revision':SDK_REV,
                  'firmware_policy':'SDK initialization plus runtime process-access check',
                  'crt_sha256':hashlib.sha256((sdk/'target/lib/crt1.o').read_bytes()).hexdigest(),
                  'libc_sha256':hashlib.sha256((sdk/'target/lib/libc.a').read_bytes()).hexdigest()}
        (sdk/'qssr-sdk.json').write_text(json.dumps(manifest,indent=2)+'\n')
        output.parent.mkdir(parents=True,exist_ok=True)
        shutil.copytree(sdk,output,symlinks=True)
    print(output)


if __name__=='__main__':main()
