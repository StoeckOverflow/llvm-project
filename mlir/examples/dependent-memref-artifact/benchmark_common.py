"""Small shared reporting helpers for the dependent-type artifact runners."""
import csv
import hashlib
import subprocess
from pathlib import Path


def run(command, **kwargs):
    return subprocess.run(list(map(str, command)), check=True, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, **kwargs)


def tool_provenance(tools):
    root = Path(__file__).resolve().parents[3]
    return {
        'revision': run(['git', '-C', root, 'rev-parse', 'HEAD']).stdout.strip(),
        'worktree_status': run(['git', '-C', root, 'status', '--short']).stdout,
        'tools': {name: {'path': str(Path(path).resolve()),
                         'sha256': hashlib.sha256(Path(path).read_bytes()).hexdigest(),
                         'version': run([path, '--version']).stdout}
                  for name, path in tools.items()},
    }


def write_csv(path, rows):
    with path.open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)


def quantile(values, fraction):
    if not values:
        return 0.0
    ordered = sorted(values)
    index = (len(ordered) - 1) * fraction
    lower = int(index)
    upper = min(lower + 1, len(ordered) - 1)
    weight = index - lower
    return ordered[lower] * (1.0 - weight) + ordered[upper] * weight
