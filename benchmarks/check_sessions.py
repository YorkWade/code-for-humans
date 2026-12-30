"""Check the continuous sessions and the DeepSeek handoff and optionally replay the published C++17 implementations."""
import argparse
import hashlib
import json
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import verify as bench


def check(row, args, attempts, readings, functions):
    key = row['id']
    source = args.directory / row['source']
    digest = hashlib.sha256(source.read_bytes()).hexdigest().upper()
    trials = [t for t in attempts if t['id'] == key]
    bench.require(digest == row['sha256'], key + ' source')
    if args.handoff and row['stage'] == '0':
        bench.require(not trials and not row['attempts'], key + ' inherited initial version')
        bench.require(source.read_bytes() == (bench.ROOT / 'deepseek' / row['source']).read_bytes(), key + ' shared R0')
    else:
        bench.require(len(trials) == int(row['attempts']) > 0, key + ' attempts')
        bench.require([int(t['attempt']) for t in trials] == list(range(1, len(trials) + 1))
                      and all(t['accepted'] == '0' for t in trials[:-1]), key + ' retry history')
        bench.require(digest == trials[-1]['sha256'] and trials[-1]['accepted'] == '1', key + ' accepted')
    if row['parent']:
        prev = source.with_name(f"R{int(row['stage']) - 1}{source.suffix}")
        diff = subprocess.run(['git', 'diff', '--no-index', '--ignore-cr-at-eol', '--numstat',
                               '--', prev, source], capture_output=True)
        bench.require(diff.returncode in (0, 1), key + ' diff')
        counts = list(map(int, diff.stdout.split()[:2])) or [0, 0]
        bench.require(counts == [int(row['added']), int(row['deleted'])] and
                      sum(counts) == int(row['churn']), key + ' churn')
    funcs = [f for f in functions if f['id'] == key]
    bench.require(len(funcs) == int(row['functions']), key + ' functions')
    for field in ('cog', 'ccn', 'depth'):
        bench.require(max(int(f[field]) for f in funcs) == int(row[field]), key + ' ' + field)
    if not (args.replay or args.tidy):
        return
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        name = bench.prepare(dict(row, source=source), tmp)
        if args.tidy:
            bench.measure(tmp, name, row, args.tidy)
        if not args.replay:
            return
        bench.run(tmp, 'cl.exe', '/nologo', '/std:c++17', '/permissive-', '/EHsc', '/utf-8',
                  '/W4', '/O2', '/TP', name, 'check.cpp', '/Fe:check.exe')
        data = json.loads(bench.run(tmp, tmp / 'check.exe', row['stage']))
        for field in ('stable', 'changed'):
            bench.require(data[field] == int(row[field]), key + ' ' + field)
        bench.require(data['wrongStable'] == data['wrongChanged'] == 0, key + ' replay')
        if row['stage'] != '5':
            expected = row['nextWrong'] if args.handoff else trials[-1]['controlWrongChanged']
            following = json.loads(bench.run(tmp, tmp / 'check.exe', str(int(row['stage']) + 1)))
            bench.require(following['wrongChanged'] == int(expected) > 0, key + ' next round')
        else:
            queries = bench.ROOT / row['project'] / 'reading.hpp'
            (tmp / 'queries.hpp').write_bytes(queries.read_bytes())
            (tmp / 'answers.cpp').write_bytes((bench.ROOT / 'answers.cpp').read_bytes())
            bench.run(tmp, 'cl.exe', '/nologo', '/std:c++17', '/EHsc', '/utf-8', '/TP',
                      name, 'answers.cpp', '/Fe:answers.exe')
            actual = bench.run(tmp, tmp / 'answers.exe').splitlines()
            answers = [a for a in readings if a['group'] == row['group'] and a['project'] == row['project']]
            bench.require(len(answers) == 20 and len(actual) == 10, key + ' answer count')
            for a in answers:
                bench.require(a['actual'] == actual[int(a['question']) - 1].strip(), key + ' answer')


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument('experiment', choices=('gpt-continuous', 'deepseek', 'deepseek-handoff'))
    parser.add_argument('--replay', action='store_true')
    parser.add_argument('--tidy', help='path to clang-tidy, requires lizard')
    args = parser.parse_args(argv)
    args.directory = bench.ROOT / args.experiment
    args.handoff = args.experiment == 'deepseek-handoff'
    rows, attempts, readings, functions = [bench.read_csv(args.directory / (n + '.csv'))
                                           for n in ('snapshots', 'attempts', 'readings', 'functions')]
    if not args.handoff:
        for t in attempts:
            t['id'] = f"{t['arm']}-{t['project']}-{t['stage']}"
        for a in readings:
            a['group'] = {'no-skill': '不使用 Skill', 'with-skill': '使用 Skill'}[a['arm']]
    bench.require(len({x['id'] for x in rows}) == len(rows) == 36, 'records')
    bench.require(len(readings) == 120, 'reading count')
    bench.require(len(attempts) == sum(int(r['attempts'] or 0) for r in rows), 'attempt count')
    bench.require(len(functions) == sum(int(r['functions']) for r in rows), 'function count')
    index = {(x['project'], x['group'], int(x['stage'])): x for x in rows}
    for project in bench.PROJECTS:
        for group in bench.GROUPS:
            questions = [(a['reader'], int(a['question'])) for a in readings
                         if a['project'] == project and a['group'] == group]
            readers = {reader for reader, _ in questions}
            bench.require(len(readers) == 2 and set(questions) ==
                          {(reader, q) for reader in readers for q in range(1, 11)}, 'reading coverage')
            parent = ''
            for stage in range(6):
                row = index[project, group, stage]
                bench.require(row['parent'] == parent, row['id'] + ' parent')
                parent = row['id']
    for x in readings:
        fields = sum(a == b for a, b in zip(x['predicted'].split(), x['actual'].split(), strict=True))
        bench.require(fields == int(x['fields']) and (fields == 3) == bool(int(x['correct'])), 'grading')
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(lambda row: check(row, args, attempts, readings, functions), rows))
    print(f'OK: {args.directory.name}, {len(rows)} snapshots, {len(attempts)} attempts, '
          f'{len(functions)} functions, {len(readings)} predictions')


if __name__ == '__main__':
    main()
