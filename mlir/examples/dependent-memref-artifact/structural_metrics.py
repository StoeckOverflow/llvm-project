"""Shared structural metrics for the existing matmul and Conv2D experiments."""
import hashlib
import json

from benchmark_common import run


def collect_stages(directory, stem, mlir_opt, metrics_tool, llvm_opt,
                   trace_unswitch=False):
    """Reuse saved lowering/LLVM outputs; only cleanup and diagnostics run here."""
    commands = []

    def execute(command):
        commands.append(list(map(str, command)))
        return run(command)

    raw = directory / f'{stem}.llvm.mlir'
    cleaned = directory / f'{stem}.cleaned.llvm.mlir'
    command = [mlir_opt, raw, '-canonicalize', '-cse', '-mlir-print-op-generic']
    cleaned.write_text(execute(command).stdout)
    stages = {}
    for name, path, fmt in [
        ('raw_mlir', raw, 'mlir'),
        ('cleaned_mlir', cleaned, 'mlir'),
        ('raw_llvm', directory / f'{stem}.ll', 'llvm'),
        ('optimized_llvm', directory / f'{stem}.opt.ll', 'llvm'),
    ]:
        counts = json.loads(execute([metrics_tool, f'--input={path}', f'--input-format={fmt}']).stdout)
        counts.update(lines=len(path.read_text().splitlines()), path=str(path),
                      sha256=hashlib.sha256(path.read_bytes()).hexdigest())
        stages[name] = counts
    if trace_unswitch:
        result = execute([llvm_opt, directory / f'{stem}.ll', '-passes=default<O3>',
                          '-print-before=simple-loop-unswitch',
                          '-print-after=simple-loop-unswitch', '-disable-output'])
        (directory / f'{stem}.loop-unswitch.log').write_text(result.stderr)
    return {'stages': stages, 'stage_commands': commands}


def write_table(path, groups):
    """Render already recorded results, without rerunning compilation."""
    rows = [
        ('Raw LLVM dialect: lines', 'raw_mlir', 'lines'),
        ('Raw LLVM dialect: operations', 'raw_mlir', 'operations'),
        ('Raw LLVM dialect: insertvalue', 'raw_mlir', 'llvm.insertvalue'),
        ('Raw LLVM dialect: extractvalue', 'raw_mlir', 'llvm.extractvalue'),
        ('After canonicalize/CSE: operations', 'cleaned_mlir', 'operations'),
        ('After canonicalize/CSE: insertvalue', 'cleaned_mlir', 'llvm.insertvalue'),
        ('After canonicalize/CSE: extractvalue', 'cleaned_mlir', 'llvm.extractvalue'),
        ('Raw LLVM IR: lines', 'raw_llvm', 'lines'),
        ('Raw LLVM IR: instructions', 'raw_llvm', 'instructions'),
        ('LLVM O3: lines', 'optimized_llvm', 'lines'),
        ('LLVM O3: instructions', 'optimized_llvm', 'instructions'),
        ('LLVM O3: insertvalue', 'optimized_llvm', 'insertvalue'),
        ('LLVM O3: extractvalue', 'optimized_llvm', 'extractvalue'),
    ]
    text = ['# Structural measurements', '',
            'Lines include whitespace and metadata. Parsed MLIR counts exclude module/function containers; LLVM counts include phi and terminator instructions.', '',
            'Cleanup and LLVM O3 are separate branches from the raw lowering. These are structural metrics, not runtime measurements.', '']
    for title, routes in groups:
        text += [f'## {title}', '', '| Metric | ' + ' | '.join(routes) + ' |',
                 '|---|' + '---:|' * len(routes)]
        for label, stage, metric in rows:
            counts = [route['stages'][stage].get(metric, route['stages'][stage]['opcodes'].get(metric, 0))
                      for route in routes.values()]
            text.append('| ' + label + ' | ' + ' | '.join(map(str, counts)) + ' |')
        text.append('')
    path.write_text('\n'.join(text))
