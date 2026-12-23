# Builds programs around a build of the repository: the analyzer, its unit tests or a driver of
# ours, with one library source replaced by another text (a mutant, an earlier version).
import os, pathlib, re, subprocess

class Builder:
    def __init__(self, build, tree):
        self.build = os.path.abspath(build)
        self.analyzer = self.commands('coretrace_concurrency_analyzer')
        self.tests = self.commands('coretrace_concurrency_analysis_tests')
        # The tree the build compiles, a copy of `tree` when the build made one: its headers are the ones to find.
        compiled = next(c for c in self.tests if 'ir_utils.cpp.o -c' in c).split(' -c ')[-1].strip()
        self.tree = compiled.split('/src/internal/')[0]
        assert open(compiled).read() == open(f'{tree}/src/internal/analysis/ir_utils.cpp').read(), (compiled, tree)
    def commands(self, target):
        return subprocess.run(['ninja', '-C', self.build, '-t', 'commands', target],
                              capture_output=True, text=True, check=True).stdout.splitlines()
    def shell(self, command):
        done = subprocess.run(['nice', '-n', '10', 'sh', '-c', command], cwd=self.build, capture_output=True, text=True)
        if done.returncode != 0:
            raise RuntimeError((done.stdout + done.stderr)[-3000:])
    def compiled(self, like, source, obj, beside, headers=None):
        """`source` compiled as the command compiling `like` does, into `obj`."""
        command = next(c for c in self.tests if like + '.o -c' in c)
        command = command.replace(command.split(' -c ')[-1].strip(), os.path.abspath(source))
        command = re.sub(r' -MD -MT \S+ -MF \S+', '', command)
        command = re.sub(r' -o \S+\.o ', lambda _: f' -o {os.path.abspath(obj)} ', command)
        if headers:
            compiler, rest = command.split(' ', 1)
            command = f'{compiler} -I{headers} -iquote {headers}/internal/analysis {rest}'
        self.shell(command + f' -iquote {self.tree}/{beside}')
        return os.path.abspath(obj)
    def library(self, rel, source, obj, headers=None):
        return self.compiled(os.path.basename(rel), source, obj, os.path.dirname(rel), headers)
    def driver(self, source, obj, headers=None):
        source = os.path.abspath(source)
        return self.compiled('test_concurrency_analysis.cpp', source, obj,
                             f'src/internal/analysis -iquote {self.tree}/tests/unit -iquote {os.path.dirname(source)}', headers)
    def link(self, out, objects, driver=None):
        """The analyzer, or the unit tests with `driver` in place of their file ('' keeps it)."""
        name = 'coretrace_concurrency_analyzer' if driver is None else 'coretrace_concurrency_analysis_tests'
        command = next(c for c in (self.analyzer if driver is None else self.tests) if f'-o {name} ' in c)
        command = command.replace(': && ', '').replace(' && :', '').replace(f'-o {name} ', f'-o {os.path.abspath(out)} ')
        first = next(t for t in command.split() if t.endswith('.o'))
        self.shell(command.replace(first, ' '.join([driver or first, *objects]), 1))
        return os.path.abspath(out)
