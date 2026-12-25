# What an analyzer reports on a file alone, or in a project of several units.
import json, os, subprocess, tempfile

def diagnostics(binary, files, project=False, timeout=900, extra=()):
    """The diagnostics as sorted 'rule@function:line' strings, or ['ERR …']."""
    files = [os.path.abspath(f) for f in ([files] if isinstance(files, str) else files)]
    with tempfile.TemporaryDirectory(dir=os.environ.get('SCRATCH')) as d:
        if project:
            with open(d + '/compile_commands.json', 'w') as f:
                json.dump([{'file': u, 'directory': d, 'arguments':
                            (['clang++', '-std=c++20'] if u.endswith('pp') else ['clang']) + [*extra, '-c', u]} for u in files], f)
            args = [f'--compile-commands={d}/compile_commands.json', '--no-cache']
        else:
            args = [files[0], '--analyze'] + (['--compile-arg=-std=c++20'] if files[0].endswith('pp') else []) + ['--compile-arg=' + x for x in extra]
        r = subprocess.run(['nice', '-n', '10', binary, *args, '--format=json', '--fail-on=none'],
                           capture_output=True, text=True, timeout=timeout)
    try:
        found = json.loads(r.stdout)['diagnostics']
    except Exception:
        return ['ERR ' + (r.stderr or r.stdout)[-200:]]
    return sorted(f"{x['ruleId']}@{x['location'].get('function')}:{x['location'].get('startLine')}" for x in found)

def counts(found):
    """races/missing joins, and the other rules when there are any."""
    if found and found[0].startswith('ERR'): return found[0]
    races = sum(x.startswith('DataRace') for x in found); joins = sum(x.startswith('MissingJoin') for x in found)
    return f'{races}/{joins}' + (f'+{len(found) - races - joins}' if len(found) > races + joins else '')
