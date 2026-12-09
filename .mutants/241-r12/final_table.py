# usage: final_table.py <main binary> <candidate binary> < <other fixtures>: run from the checkout;
# the V1/V2 rows of the 17 shapes on the fixtures as committed, each diagnostic named by what races, then one line per other
# new or changed fixture with its diagnostics on main and on the candidate.
import json, subprocess, sys
MAIN, CANDIDATE = sys.argv[1], sys.argv[2]
DIR = 'tests/fixtures/concurrency/data-race/'
SHAPES = ['external_function_joining_on_aliasing_parameters', 'external_restart_hands_aliasing_parameter',
          'function_address_in_unread_local_aliasing_parameters', 'function_starting_and_joining_on_aliasing_parameters',
          'global_handle_helper_hands_parameter_aliasing_it', 'handle_through_global_pointer_handed_to_thread',
          'handle_through_global_pointer_read_again_after_a_call', 'heap_handle_through_global_pointer_handed_to_thread',
          'helper_handed_handle_and_its_object_thread_rewrites_handle', 'helper_hands_thread_global_caller_passes_as_handle_object',
          'helper_two_frames_down_handed_handle_and_its_object', 'restart_after_join_reads_pointer_joined_thread_rewrote',
          'restart_hands_thread_parameter_aliasing_handle_object', 'restart_hands_thread_pointer_read_from_handle_object',
          'restart_one_call_down_hands_aliasing_parameter', 'restart_reads_pointer_an_unjoined_thread_rewrites',
          'restart_hands_interior_pointer_to_handle']


def diagnostics(binary, path):
    out = subprocess.run([binary, path, '--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True).stdout
    return json.loads(out)['diagnostics']


def kinds(binary, path):
    lines = open(path).read().split('\n')
    def what(line):
        text = lines[line - 1].strip() if 0 < line <= len(lines) else ''
        if '->thread = ' in text or text.startswith('handle[0] = '): return 'handle'
        if 'shared += 1' in text: return 'shared'
        if 'self = task' in text: return 'meddler'
        return f'?{line}'
    names = []
    for d in diagnostics(binary, path):
        rule = d['ruleId']
        if rule == 'DataRaceGlobal':
            places = [d['location']] + [r['location'] for r in d.get('relatedLocations', [])]
            found = sorted({what(p.get('startLine', 0)) for p in places if p.get('function') in ('rewriting', 'meddler', 'replacing')})
            names.append('+'.join(found) or 'race?')
        elif rule == 'MissingJoin': names.append('MJ')
        elif rule.startswith('ThreadArgument'): names.append('TAEF')
        else: names.append(rule)
    return ', '.join(sorted(names)) or '0'


def short(binary, path):
    names = []
    for d in diagnostics(binary, path):
        rule = {'DataRaceGlobal': 'DR', 'MissingJoin': 'MJ', 'ThreadArgumentEscapesFrame': 'TAEF'}.get(d['ruleId'], d['ruleId'])
        at = f"{d['location'].get('function')}:{d['location'].get('startLine')}"
        rel = ','.join(f"{r['location'].get('function')}:{r['location'].get('startLine')}" for r in d.get('relatedLocations', []))
        names.append(f'{rule} {at}' + (f'~{rel}' if rel else ''))
    return '; '.join(sorted(names)) or '0'


print('| # | forme | V1 attendu | V1 main | V1 candidat | V2 attendu | V2 main | V2 candidat |')
print('|---|---|---|---|---|---|---|---|')
for i, s in enumerate(SHAPES, 1):
    meddler = s == 'restart_reads_pointer_an_unjoined_thread_rewrites'
    e1 = 'handle, meddler' if meddler else 'handle'
    e2 = 'meddler, shared' if meddler else 'shared'
    v1, v2 = f'{DIR}data_race_{s}_saved_id_race.c', f'{DIR}data_race_locked_{s}_race.c'
    r = [kinds(b, v) for v in (v1, v2) for b in (MAIN, CANDIDATE)]
    mark = lambda got, exp: got if got == exp else f'**{got}**'
    print(f'| {i} | {s} | {e1} | {mark(r[0], e1)} | {mark(r[1], e1)} | {e2} | {mark(r[2], e2)} | {mark(r[3], e2)} |')

others = [p for p in sys.stdin.read().split() if p]
if others:
    print('\n| fixture | main | candidat |\n|---|---|---|')
    for p in others:
        a, b = short(MAIN, p), short(CANDIDATE, p)
        print(f'| {p.split("/")[-1]} | {a} | {b}{"" if a != b else " (=)"} |')
