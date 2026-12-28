#!/usr/bin/env python3
"""Report Ninja build graph, historical work and header impact for configured plugin builds.

Run with Python 3.9+ and Ninja on PATH. Pass configured build directories, e.g.
python3 scripts/build-metrics.py ../eq1/build-shared build-gallery > before.json

Reads the existing product SharedCode or Gallery target, including its dependencies.
Does not configure, touch sources, clean or build. Object timings sum latest logged
compile durations across jobs and builds. They are neither wall nor CPU time.
Header counts use only valid dependency records from previously compiled objects.
Use equivalent compiler settings and fresh completed builds for comparisons.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

HEADERS = ('EditorShell.h', 'HeaderBar.h', 'PresetBrowser.h', 'PluginFooter.h',
           'staple/controls/Knob.h', 'staple/Tokens.h')


def timings(log):
    times = {}
    if log.is_file():
        for line in log.read_text().splitlines():
            fields = line.split('\t')
            if len(fields) >= 5:
                start, end, _, obj = fields[:4]
                times[obj] = int(end) - int(start)
    return times


def impact(build, objects):
    counts = dict.fromkeys(HEADERS, 0)
    valid = set()
    # Stream the dependency log, which may contain millions of include paths.
    with subprocess.Popen(['ninja', '-t', 'deps'], cwd=build, stdout=subprocess.PIPE, text=True) as deps:
        active = False
        for line in deps.stdout:
            if not line.startswith('    '):
                obj, _, info = line.partition(': #deps ')
                active = obj in objects and '(VALID)' in info
                if active:
                    valid.add(obj)
            elif active and line.endswith('.h\n') and 'plugkit' in line:
                key = line.rstrip().replace('\\', '/').rpartition('/plugkit/ui/')[2]
                if key in counts:
                    counts[key] += 1
        if deps.wait():
            raise ValueError(f'Ninja dependencies unavailable in {build}')
    return len(valid), counts


def measure(build):
    cache = dict(re.findall(r'^(\w+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(), re.M))
    if cache['CMAKE_GENERATOR'] != 'Ninja':
        raise ValueError(f'{build} requires a single-config Ninja build')
    name = cache['CMAKE_PROJECT_NAME']
    target = 'plugkit_gallery' if name == 'plugkit' else name
    graph = subprocess.check_output(['ninja', '-t', 'graph', target], cwd=build, text=True)
    objects = set(re.findall(r'\[label="([^"]+\.(?:o|obj))"', graph))
    if not objects:
        raise ValueError(f'No objects found for {target}')
    ui = {obj: obj.rsplit('/plugkit/ui/', 1)[1].rsplit('.', 1)[0] for obj in objects if '/plugkit/ui/' in obj}
    if not ui:
        raise ValueError(f'No PlugKit UI sources found for {target}')
    times = timings(build / '.ninja_log')
    existing = {obj: (build / obj).stat().st_size for obj in objects if (build / obj).is_file()}
    valid, counts = impact(build, objects)
    return dict(target=target, config=cache.get('CMAKE_BUILD_TYPE'), compiler=cache.get('CMAKE_CXX_COMPILER'),
                objects=len(objects), present=len(existing), object_bytes=sum(existing.values()),
                valid_deps=valid, dependent_objects=counts, ui_objects=len(ui),
                ui_present=sum(o in existing for o in ui), ui_bytes=sum(existing.get(o, 0) for o in ui),
                ui_timed=sum(o in times for o in ui), ui_ms=sum(times.get(o, 0) for o in ui),
                ui_sources=sorted(ui.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--before', type=Path, help='earlier JSON report for the same targets')
    parser.add_argument('build', type=Path, nargs='+')
    args = parser.parse_args()
    try:
        rows = [measure(build) for build in args.build]
        if len({r['target'] for r in rows}) != len(rows):
            parser.error('provide one build per product')
        if args.before:
            baseline = json.loads(args.before.read_text())
            previous = {r['target']: r for r in baseline}
            if len(previous) != len(baseline):
                parser.error('duplicate targets in baseline')
            for row in rows:
                target = row['target']
                if target not in previous:
                    parser.error(f'no baseline for {target}')
                row['change'] = compare(previous[target], row)
    except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
    print(json.dumps(rows, indent=2))
    print('Target | Objects | Valid deps | UI objects | UI timed | Sum UI seconds | UI MiB | Change in UI count',
          file=sys.stderr)
    for r in rows:
        print(r['target'], r['objects'], r['valid_deps'], r['ui_objects'], r['ui_timed'], round(r['ui_ms']/1000, 1),
              round(r['ui_bytes']/1048576, 1), r.get('change', {}).get('ui_objects', '-'), sep=' | ', file=sys.stderr)


def compare(before, after):
    change = {key: after[key] - before[key] for key in ('objects', 'ui_objects')}
    change['removed'] = sorted(set(before['ui_sources']) - set(after['ui_sources']))
    change['added'] = sorted(set(after['ui_sources']) - set(before['ui_sources']))
    # Without a complete set of objects and dependency records, report only graph changes.
    for row in (before, after):
        if row['valid_deps'] != row['objects'] or row['present'] != row['objects']:
            return change
    change['dependent_objects'] = {key: after['dependent_objects'][key] - before['dependent_objects'][key]
                                   for key in HEADERS}
    if before['config'] == after['config'] and before['compiler'] == after['compiler']:
        for key in ('object_bytes', 'ui_bytes'):
            change[key] = after[key] - before[key]
    return change


if __name__ == '__main__':
    main()
