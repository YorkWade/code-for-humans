"""Verify the published records, optionally replay the original C++17 tests."""
import argparse
import csv
import hashlib
import json
import re
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent
GROUPS = ('不使用 Skill', '使用 Skill')
PROJECTS = ('order', 'locker', 'rose')


def read_csv(name):
    with (ROOT / name).open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def verify(rows, readings):
    funcs = read_csv('functions.csv')
    by_key = {(r['project'], r['group'], int(r['stage'])): r for r in rows}
    require(len(by_key) == len(rows) == len({r['id'] for r in rows}) == 36, 'snapshot count')
    require(len(funcs) == 201 and len(readings) == 12, 'record count')
    for project in PROJECTS:
        for group in GROUPS:
            parent = digest = ''
            for stage in range(6):
                r = by_key[project, group, stage]
                key = r['id']
                require((r['parent'], r['inputSHA256']) == (parent, digest), key + ' parent')
                digest = hashlib.sha256((ROOT / r['source']).read_bytes()).hexdigest().upper()
                require(digest == r['outputSHA256'], key + ' checksum')
                parent = key
                require(int(r['attempts']) == int(stage > 0), key + ' attempts')
                require(int(r['wrongStable']) == int(r['wrongChanged']) == 0, key + ' test')
                fs = [f for f in funcs if f['id'] == key]
                require(len(fs) == int(r['functions']), key + ' functions')
                for metric in ('cog', 'ccn', 'depth'):
                    require(max(int(f[metric]) for f in fs) == int(r[metric]), key + ' ' + metric)
                require(sum(int(f['ccn']) - 1 for f in fs) == int(r['ccnMinusBase']), key)
            readers = [a for a in readings if a['id'] == parent]
            require(len({a['reader'] for a in readers}) == len(readers) == 2, parent + ' readers')
            for a in readers:
                require(a['group'] == group and a['project'] == project, parent + ' reader group')
                require(len(json.loads(a['answers'])) == int(a['rows']) == 10, parent + ' answers')
                require(not json.loads(a['missed']), parent + ' missed')
            print(project, group, [int(by_key[project, group, i]['cog']) for i in range(6)])
    for group in GROUPS:
        work = [r for r in rows if r['group'] == group and int(r['stage'])]
        read = [a for a in readings if a['group'] == group]
        print(group, 'changes', len(work), 'lines', sum(churn(r) for r in work),
              'seconds', round(sum(float(r['seconds']) for r in work), 2),
              'reading', sum(int(a['rows']) for a in read),
              'seconds', round(sum(float(a['seconds']) for a in read), 2))
    pairs = [[by_key[p, g, i] for g in GROUPS] for p in PROJECTS for i in range(1, 6)]
    print('Lower cognitive peak with skill:', sum(int(b['cog']) < int(a['cog']) for a, b in pairs), '/ 15')
    largest = max(pairs, key=lambda pair: abs(churn(pair[0]) - churn(pair[1])))
    print('Excluding largest churn gap:', [sum(churn(p[i]) for p in pairs if p != largest) for i in (0, 1)])


def churn(r):
    return int(r['add']) + int(r['remove'])


def prepare(row, tmp):
    project, stage = row['project'], int(row['stage'])
    directory = ROOT / project
    source = ROOT / row['source']
    shutil.copyfile(source, tmp / source.name)
    for f in directory.glob('*.h*'):
        if f.name == 'reading.hpp':
            continue
        text = f.read_text(encoding='utf-8')
        if stage >= 2:
            text = text.replace('Fail, Success }', 'Fail, Success, Reduce }')
        if stage >= 3:
            text = text.replace('Opened, Rejected }', 'Opened, Rejected, Pending }')
        if stage >= 5:
            text = text.replace('Success, Reduce }', 'Success, Reduce, Resume }')
            text = text.replace('Rejected, Pending }', 'Rejected, Pending, Jammed }')
        (tmp / f.name).write_text(text, encoding='utf-8')
    shutil.copyfile(directory / 'check.cpp', tmp / 'check.cpp')
    if stage:
        shutil.copyfile(directory / f'public{stage}.cpp', tmp / 'public.cpp')
    return source.name


def run(tmp, *cmd):
    proc = subprocess.run(cmd, cwd=tmp, capture_output=True, encoding='utf-8', errors='replace')
    if proc.returncode:
        raise RuntimeError(f'{cmd} failed\n{proc.stdout[:1200]}\n{proc.stderr[:1200]}')
    return proc.stdout


def replay(tmp, name, row, readings):
    stage, key = int(row['stage']), row['id']
    flags = ['/nologo', '/std:c++17', '/permissive-', '/EHsc', '/utf-8', '/W4', '/O2', '/TP']
    tests = ['check'] + (['public'] if stage else [])
    run(tmp, 'cl.exe', *flags, '/c', name, *(t + '.cpp' for t in tests))
    for test in tests:
        run(tmp, 'link.exe', '/nologo', Path(name).stem + '.obj', test + '.obj', '/out:' + test + '.exe')
    if stage:
        run(tmp, tmp / 'public.exe')
    result = json.loads(run(tmp, tmp / 'check.exe', str(stage)))
    for field in ('stable', 'changed', 'wrongStable', 'wrongChanged'):
        require(result[field] == int(row[field]), f'{key} {field} {result}')
    if stage < 5:
        next_result = json.loads(run(tmp, tmp / 'check.exe', str(stage + 1)))
        following = next(r for r in read_csv('snapshots.csv') if r['parent'] == key)
        require(next_result['wrongChanged'] == int(following['priorWrongChanged']) > 0,
                key + ' expected failures under next requirements')
    if stage == 5:
        shutil.copyfile(ROOT / row['project'] / 'reading.hpp', tmp / 'queries.hpp')
        shutil.copyfile(ROOT / 'answers.cpp', tmp / 'answers.cpp')
        run(tmp, 'cl.exe', *flags, '/c', 'answers.cpp')
        run(tmp, 'link.exe', '/nologo', Path(name).stem + '.obj', 'answers.obj', '/out:answers.exe')
        output = run(tmp, tmp / 'answers.exe')
        expected = [list(map(int, line.split())) for line in output.splitlines()]
        for a in readings:
            if a['id'] == key:
                require(json.loads(a['answers']) == expected, key + ' ' + a['reader'])


def measure(tmp, name, row, tidy):
    import lizard
    output = run(tmp, tidy, name, '-checks=-*,readability-function-cognitive-complexity',
                 '-config={CheckOptions: {readability-function-cognitive-complexity.Threshold: 0}}',
                 '--', '-std=c++17', '-fms-compatibility-version=19.51')
    scores = re.findall(r'has cognitive complexity of (\d+)', output)
    peak = max(map(int, scores))
    functions = lizard.analyze_file(str(tmp / name)).function_list
    ccn = max(f.cyclomatic_complexity for f in functions)
    require((peak, ccn) == (int(row['cog']), int(row['ccn'])), (row['id'], peak, ccn))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--replay', action='store_true', help='compile and run in an MSVC developer shell')
    parser.add_argument('--tidy', help='path to clang-tidy, also requires lizard')
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    rows, readings = read_csv('snapshots.csv'), read_csv('readings.csv')
    verify(rows, readings)
    if args.replay or args.tidy:
        def check(row):
            with tempfile.TemporaryDirectory() as directory:
                tmp = Path(directory)
                name = prepare(row, tmp)
                if args.replay:
                    replay(tmp, name, row, readings)
                if args.tidy:
                    measure(tmp, name, row, args.tidy)
            return row['id']

        with ThreadPoolExecutor(args.jobs) as pool:
            for key in pool.map(check, rows):
                print('OK', key, flush=True)
    print('All requested checks passed.')


if __name__ == '__main__':
    main()
