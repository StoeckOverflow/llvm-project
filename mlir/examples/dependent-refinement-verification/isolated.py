#!/usr/bin/env python3
"""Measure verification and dependency maintenance, independently of lowering."""
import csv
import io
import itertools
import json
import platform
import random
import statistics
import sys
from pathlib import Path


sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "dependent-memref-artifact"))
from benchmark_common import quantile, run, tool_provenance, write_csv
from generate import generate_refinement_inputs


def run_isolated(args):
    """Controlled annotation ablation within the compile-time experiment."""
    ranks = args.refinement_ranks
    output = args.out / args.mode
    output.mkdir(parents=True, exist_ok=False)
    tool = args.measurement_tool.resolve()
    root = Path(__file__).resolve().parents[3]
    cache = tool.parent.parent / 'CMakeCache.txt'
    source = root / 'mlir/tools/mlir-refinement-benchmark/mlir-refinement-benchmark.cpp'
    (output / 'benchmark-source.cpp').write_bytes(source.read_bytes())
    (output / 'isolated-source.py').write_bytes(Path(__file__).read_bytes())
    (output / 'runner-source.py').write_bytes(Path(__file__).with_name('run-benchmarks.py').read_bytes())
    provenance = tool_provenance({'measurement': tool})
    inputs = generate_refinement_inputs(output / 'generated', ranks, args.values)
    for name, source_path in {
        'generator-source.py': Path(__file__).with_name('generate.py'),
        'common-source.py': Path(__file__).parent.parent / 'dependent-memref-artifact/benchmark_common.py',
    }.items():
        (output / name).write_bytes(source_path.read_bytes())
    config = {
        **provenance,
        'inputs': inputs,
        'tool': str(tool), 'tool_sha256': provenance['tools']['measurement']['sha256'],
        'platform': platform.platform(), 'machine': platform.machine(),
        'cpu': Path('/proc/cpuinfo').read_text() if Path('/proc/cpuinfo').exists() else platform.processor(),
        'samples': args.repetitions, 'warmups': args.warmups, 'seed': args.seed,
        'measurement': args.mode,
        'workload': 'matched optional function-boundary annotations',
        'timing': 'steady_clock nanoseconds; in-process; threading disabled',
        'build_settings': [line for line in cache.read_text().splitlines()
                           if line.startswith(('CMAKE_BUILD_TYPE:', 'LLVM_ENABLE_ASSERTIONS:',
                                               'CMAKE_CXX_COMPILER:', 'LLVM_ENABLE_PROJECTS:'))] if cache.exists() else [],
        'commands': [],
    }
    jobs = list(itertools.product(ranks, args.values))
    random.Random(args.seed).shuffle(jobs)
    rows = []
    for rank, values in jobs:
        command = [str(tool), f'--rank={rank}', f'--values={values}',
                   f'--measurement={args.mode}', f'--samples={args.repetitions}', f'--warmups={args.warmups}', f'--seed={args.seed}']
        command += [f"--benchmark-input={row['path']}" for row in inputs
                    if (row['rank'], row['values']) == (rank, values)]
        config['commands'].append(command)
        rows.extend(csv.DictReader(io.StringIO(run(command).stdout)))
    (output / 'run_config.json').write_text(json.dumps(config, indent=2) + '\n')
    write_csv(output / 'samples.csv', rows)
    groups = {}
    for row in rows:
        key = tuple(row[k] for k in ('rank', 'values', 'annotated_values', 'property_references', 'action'))
        groups.setdefault(key, []).append(int(row['ns']))
    summary = []
    for key, times in sorted(groups.items()):
        median = statistics.median(times)
        baseline = groups[(key[0], key[1], '0', '0', key[4])]
        summary.append(dict(zip(('rank', 'values', 'annotated_values', 'property_references', 'action'), key),
                            median_ns=median, p25_ns=quantile(times, 0.25), p75_ns=quantile(times, 0.75),
                            delta_median_ns=median-statistics.median(baseline), samples=len(times)))
    write_csv(output / 'summary.csv', summary)
    print(output / 'summary.csv')

