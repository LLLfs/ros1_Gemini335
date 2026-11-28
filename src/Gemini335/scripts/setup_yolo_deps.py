#!/usr/bin/env python3
"""Prepare pinned YOLOs-CPP headers and CPU ONNX Runtime inside the workspace."""
import argparse
import hashlib
import platform
import shutil
import tarfile
import urllib.request
import zipfile
from pathlib import Path

YOLOS_REV = '2e50d31f0837e96160b72a3311d8a5d4e30b0e47'
ORT_VERSION = '1.20.1'


def verified(url, dest, expected):
    if not dest.exists():
        temp = dest.with_suffix(dest.suffix + '.part')
        with urllib.request.urlopen(url, timeout=90) as response, temp.open('wb') as stream:
            shutil.copyfileobj(response, stream)
        if digest(temp) != expected:
            temp.unlink()
            raise RuntimeError('Checksum mismatch: {}'.format(url))
        temp.replace(dest)
    elif digest(dest) != expected:
        raise RuntimeError('Checksum mismatch for {}'.format(dest))
    return dest


def digest(path):
    sha = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            sha.update(chunk)
    return sha.hexdigest()


def copy(stream, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    with stream, target.open('wb') as dst:
        shutil.copyfileobj(stream, dst)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix', required=True, type=Path)
    parser.add_argument('--archives', type=Path, help='Optional directory containing yolos-cpp.tgz and onnxruntime.nupkg')
    args = parser.parse_args()
    arch = {'x86_64': 'x64', 'aarch64': 'arm64'}.get(platform.machine())
    if platform.system() != 'Linux' or not arch:
        parser.error('Run in the target Linux x86_64 or aarch64 build environment')
    root = args.prefix.resolve()
    archives = args.archives or root
    archives.mkdir(parents=True, exist_ok=True)
    yolo = verified('https://codeload.github.com/Geekgineer/YOLOs-CPP/tar.gz/' + YOLOS_REV,
                    archives / 'yolos-cpp.tgz',
                    '25c2b5029dcc7c5de47edd2c2ae1bac4d3aae23c84d6112b9bee5d808ff49d64')
    package = 'microsoft.ml.onnxruntime'
    ort = verified('https://api.nuget.org/v3-flatcontainer/{0}/{1}/{0}.{1}.nupkg'.format(package, ORT_VERSION),
                   archives / 'onnxruntime.nupkg',
                   '9c32108e9a1c78b090a95c2a219f244dd5f067d4caf68fb0f967103f3f20839c')
    with tarfile.open(yolo) as tar:
        for member in tar:
            parts = Path(member.name).parts
            if member.isfile() and len(parts) >= 2 and '..' not in parts and (
                    parts[1] == 'include' or parts[1:] == ('LICENSE',)):
                copy(tar.extractfile(member), root.joinpath('YOLOs-CPP', *parts[1:]))
    with zipfile.ZipFile(ort) as archive:
        for entry in archive.namelist():
            name = Path(entry).name
            if entry.startswith('build/native/include/') and entry.endswith('.h'):
                copy(archive.open(entry), root / 'onnxruntime' / 'include' / name)
            if entry.startswith('runtimes/linux-{}/native/'.format(arch)) and entry.endswith('.so'):
                copy(archive.open(entry), root / 'onnxruntime' / 'lib' / name)
            if entry in ('LICENSE', 'ThirdPartyNotices.txt'):
                copy(archive.open(entry), root / 'onnxruntime' / name)
    library = root / 'onnxruntime' / 'lib' / 'libonnxruntime.so'
    if not library.is_file():
        raise RuntimeError('Native ONNX Runtime library missing from NuGet package')
    for soname in ('libonnxruntime.so.1', 'libonnxruntime.so.' + ORT_VERSION):
        link = library.with_name(soname)
        if not link.exists() and not link.is_symlink():
            link.symlink_to(library.name)
    print('YOLOS_CPP_ROOT={}'.format(root / 'YOLOs-CPP'))
    print('ONNXRUNTIME_ROOT={}'.format(root / 'onnxruntime'))


if __name__ == '__main__':
    main()
