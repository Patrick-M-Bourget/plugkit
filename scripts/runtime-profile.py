#!/usr/bin/env python3
"""Sample existing Release Ninja builds on macOS. No installation or device I/O.

First build each product's <name>_plugin_tests target against matching sources.
From PlugKit run e.g. python3 scripts/runtime-profile.py ../eq1/build-shared
or add --idle-only to check timer rates without measuring CPU or painting.

Defaults are temporary per-user settings, 48 kHz stereo noise, 128 samples.
CPU figures use calling-thread time only. Audio p95 covers 25-block windows.
Paint forces full native 2x renders, unlike normal dirty-region updates.
Stopped rates are requests after callbacks stop, not measured redraw counts.
"""
import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


def prepare(build, folder):
    cache = dict(re.findall(r'^(\w+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(), re.M))
    if cache['CMAKE_GENERATOR'] != 'Ninja' or cache['CMAKE_BUILD_TYPE'] != 'Release':
        raise ValueError(f'{build} must be a Release, single-config Ninja build')
    product = cache['CMAKE_PROJECT_NAME']
    commands = json.loads((build / 'compile_commands.json').read_text())
    source = next(row for row in commands if row['file'].endswith('/plugin/PluginProcessor.cpp'))
    cc = shlex.split(source['command'])
    compiler = [arg for arg in cc[:cc.index('-o')] if arg != '-g']

    # Reuse the test target's frameworks and archives, excluding Catch's entry point.
    target = f'{product}_plugin_tests'
    graph = subprocess.check_output(['ninja', '-t', 'commands', target], cwd=build, text=True)
    link = next(line for line in reversed(graph.splitlines()) if f'lib{product}_SharedCode.a' in line
                and f'-o tests/{target} ' in line)
    args = shlex.split(link.split(f'-o tests/{target} ', 1)[1].split(' && ', 1)[0])
    flags = [arg for arg in args if 'libCatch2' not in arg]
    for file in flags:
        if file.endswith('.a') and not (build / file).is_file():
            raise ValueError(f'Build {target} first. Missing {file}')

    binary = folder / 'profile'
    subprocess.run([*compiler, '-I' + str(Path(source['file']).parent), '-DPRODUCT=' + product,
                    Path(__file__).resolve().with_name('RuntimeProfile.cpp'), *flags, '-o', binary],
                   cwd=build, check=True, stdout=sys.stderr)
    return product, binary


def measure(build, idle_only):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp).resolve()
        product, binary = prepare(build.resolve(), folder)
        print(f'Profiling {product}', file=sys.stderr)
        args = [binary, str(folder)] + (['--idle-only'] if idle_only else [])
        output = subprocess.check_output(args, cwd=folder, text=True, timeout=120)
    row = {'product': product}
    for line in output.splitlines():
        key, *values = line.split()
        if key == 'size':
            row[key] = list(map(int, values))
        elif key.endswith('_hz'):
            row[key] = int(values[0])
        else:
            row[key] = dict(zip(('mean', 'p95'), map(float, values)))
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('build', type=Path, nargs='+')
    parser.add_argument('--idle-only', action='store_true', help='sample editor rates only')
    args = parser.parse_args()
    if sys.platform != 'darwin':
        parser.error('This probe currently supports macOS only.')
    try:
        rows = [measure(build, args.idle_only) for build in args.build]
    except StopIteration:
        parser.error('Expected a product Ninja build with a compiled plugin test target.')
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.error(str(error))
    print(json.dumps(rows, indent=2))


if __name__ == '__main__':
    main()
