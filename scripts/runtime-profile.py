#!/usr/bin/env python3
"""Sample existing Release Ninja builds on macOS. No installation or device I/O.

First build each product's <name>_plugin_tests target against matching sources.
From PlugKit run e.g. python3 scripts/runtime-profile.py ../eq1/build-shared
or add --idle-only to check timer rates without measuring CPU or painting.
Use --dashboard suite.html for repeated CPU, rendering and peak memory probes.

Defaults are temporary per-user settings, 48 kHz stereo noise, 128 samples.
CPU figures use calling-thread time only. Audio p95 covers 25-block windows.
Paint forces full native 2x renders, unlike normal dirty-region updates.
Stopped rates are requests after callbacks stop, not measured redraw counts.
"""
import argparse
from datetime import datetime, timezone
import json
import platform
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


def build_cache(build):
    return dict(re.findall(r'^(\w+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(), re.M))


def prepare(build, folder):
    cache = build_cache(build)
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
    return parse(product, output)


def parse(product, output):
    row = {'product': product}
    for line in output.splitlines():
        key, *values = line.split()
        if key == 'size':
            row[key] = list(map(int, values))
        elif key.endswith('_hz') or key == 'peak_bytes':
            row[key] = int(values[0])
        else:
            row[key] = dict(zip(('mean', 'p95'), map(float, values)))
    return row


def revision(source):
    def git(*args):
        return subprocess.check_output(['git', *args], cwd=source, text=True).strip()

    if not (Path(source) / '.git').exists():
        return 'unversioned'
    return git('rev-parse', '--short=12', 'HEAD') + ('+' if git('status', '--porcelain') else '')


def dashboard(builds, runs, destination):
    template = Path(__file__).with_name('runtime-dashboard.html')
    if template.resolve() == destination.resolve():
        raise ValueError('Choose a destination outside the dashboard template')
    snapshot = dict(version=1, captured=datetime.now(timezone.utc).isoformat(timespec='seconds'),
                    machine=subprocess.check_output(['sysctl', '-n', 'machdep.cpu.brand_string'], text=True).strip(),
                    os=platform.mac_ver()[0], products=[])
    with tempfile.TemporaryDirectory() as tmp:
        probes = []
        for index, build in enumerate(builds):
            folder = Path(tmp).resolve() / str(index)
            folder.mkdir()
            build = build.resolve()
            product, binary = prepare(build, folder)
            if any(row['product'] == product for row in snapshot['products']):
                raise ValueError(f'Duplicate product {product}')
            cache = build_cache(build)
            row = dict(product=product, revision=revision(cache['CMAKE_HOME_DIRECTORY']),
                       kit=revision(cache['plugkit_SOURCE_DIR']), samples=[])
            probes.append((binary, row))
            snapshot['products'].append(row)
        for i in range(runs):
            for binary, row in (reversed(probes) if i % 2 else probes):
                product = row['product']
                print(f'{product} {i + 1}/{runs}', file=sys.stderr, flush=True)
                with tempfile.TemporaryDirectory(dir=tmp) as folder:
                    output = subprocess.check_output([binary, folder, '--snapshot'], cwd=folder,
                                                     text=True, timeout=120)
                row['samples'].append(parse(product, output))
    data = json.dumps(snapshot).replace('<', r'\u003c')
    destination.write_text(template.read_text(encoding='utf-8').replace('__SNAPSHOT__', data), encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('build', type=Path, nargs='+')
    parser.add_argument('--idle-only', action='store_true', help='sample editor rates only')
    parser.add_argument('--dashboard', type=Path, help='Write a self-contained HTML performance snapshot')
    parser.add_argument('--runs', type=int, help='Fresh processes per product for --dashboard (default 3)')
    args = parser.parse_args()
    if args.dashboard and (args.idle_only or (args.runs is not None and args.runs < 1)
                           or args.dashboard.suffix.lower() != '.html'):
        parser.error('--dashboard requires an HTML destination, full profiling and a positive run count')
    if args.runs is not None and not args.dashboard:
        parser.error('--runs requires --dashboard')
    if sys.platform != 'darwin':
        parser.error('This probe currently supports macOS only.')
    try:
        if args.dashboard:
            dashboard(args.build, args.runs or 3, args.dashboard)
            return
        rows = [measure(build, args.idle_only) for build in args.build]
    except StopIteration:
        parser.error('Expected a product Ninja build with a compiled plugin test target.')
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.error(str(error))
    print(json.dumps(rows, indent=2))


if __name__ == '__main__':
    main()
