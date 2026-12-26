#!/usr/bin/env python3
# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.
"""
Tries Punku on a release of helium-windows, and writes what happened to a file.

usage: check_release.py <release> <report>
.github/workflows/punku-upstream.yml runs it on Linux, in a clone that it can leave in
any state. It needs what 'punku sync' does: the remote 'upstream' and build/win.

Helium's validate_patches.py isn't used for the patches because it wants them to be on
their exact line, and a release moves the lines of files that Punku patches as well.
"""

import configparser
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CACHE = ROOT / 'build/download_cache'
TREE = ROOT / 'build/src'
RELEASE_PAGE = 'https://github.com/imputnet/helium-windows/releases/tag/'
GUIDE = 'https://github.com/nivek-sh/punku-browser/blob/punku/punku/README.md'

# What Helium's own workflows check without its source code
CHECKS = ('lint.py', 'validate_config.py', 'i18n_lint.py')


def run(*args, check=True, **kwargs):
    """Runs a command and returns its result, with everything it printed in stdout"""
    result = subprocess.run([str(arg) for arg in args], cwd=ROOT, text=True, encoding='utf-8',
                            errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            check=False, **kwargs)
    print(f'$ {" ".join(map(str, args))}\n{result.stdout[-4000:]}', flush=True)
    if check:
        result.check_returncode()
    return result


def chromium_version():
    return (ROOT / 'chromium_version.txt').read_text(encoding='utf-8').strip()


def rebase(release):
    """Moves Punku onto the release. Returns the lines of a report if there are conflicts"""
    if run(sys.executable, 'punku/punku.py', 'sync', release, check=False).returncode == 0:
        return []
    if not (ROOT / '.git/rebase-merge').exists():
        raise RuntimeError("'punku sync' failed before rebasing")
    commit = run('git', 'log', '-1', '--format=%s', 'REBASE_HEAD').stdout.strip()
    files = run('git', 'diff', '--name-only', '--diff-filter=U').stdout.split()
    return [f'El rebase choca en el commit «{commit}»:', '', *(f'- `{file}`' for file in files), '',
            'Puede haber más conflictos en los commits siguientes, y los parches no se han probado.']


def check_repository():
    """Returns the lines of a report about the checks that don't need the source code"""
    report = []
    for name in CHECKS:
        result = run(sys.executable, f'devutils/{name}', check=False)
        if result.returncode != 0:
            report += [f'Falla `devutils/{name}`:', '', '```', result.stdout[-1500:].strip(), '```', '']
    run(sys.executable, 'devutils/i18n.py', 'generate')
    if run('git', 'status', '--porcelain', 'i18n').stdout.strip():
        report += ['`i18n/source.gen.json` no está al día: `python devutils/i18n.py generate`.', '']
    return report


def get_sources(patches):
    """Unpacks the files that the patches change, rather than all of Chromium"""
    CACHE.mkdir(parents=True, exist_ok=True)
    for ini in ('downloads.ini', 'deps.ini'):
        run(sys.executable, 'utils/downloads.py', 'retrieve', '-i', ini, '-c', CACHE,
            '--hide-progress-bar')

    name = f'chromium-{chromium_version()}'
    files = {match for patch in patches
             for match in re.findall(r'^--- a/(\S+)', patch.read_text(encoding='utf-8'), re.M)}
    # Files of other downloads aren't in the archive, which makes tar fail at the end. If any
    # other is missing, the patch that changes it won't apply.
    TREE.mkdir(parents=True)
    run('tar', '-I', 'zstd -T0', '-xf', CACHE / f'{name}-base.tar.zst', '-C', TREE,
        '--strip-components=1', '-T', '-', check=False,
        input='\n'.join(f'{name}/{file}' for file in sorted(files)))

    deps = configparser.ConfigParser(interpolation=None)
    deps.read(ROOT / 'deps.ini', encoding='utf-8')
    for section in deps.sections():
        (TREE / deps[section]['output_path']).parent.mkdir(parents=True, exist_ok=True)
    run(sys.executable, 'utils/downloads.py', 'unpack', '-i', 'deps.ini', '-c', CACHE, TREE)


def check_patches():
    """Returns the lines of a report about the patches that don't apply"""
    series = (ROOT / 'patches/series').read_text(encoding='utf-8').splitlines()
    names = [line.split(' #')[0].strip() for line in series if line.strip()[:1] not in ('', '#')]
    patches = [ROOT / 'patches' / name for name in names]
    get_sources(patches)

    report = []
    for name, patch in zip(names, patches):
        result = subprocess.run(['patch', '-p1', '--forward', '--batch', '--no-backup-if-mismatch',
                                 '-d', str(TREE), '-i', str(patch)], text=True, encoding='utf-8',
                                errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                check=False)
        if result.returncode != 0:
            print(f'{name} does not apply:\n{result.stdout}', flush=True)
            files = re.findall(r'saving rejects to file (\S+)\.rej', result.stdout)
            report += [f'- `{name}`', *(f'  - `{file}`' for file in files)]
    print(f'{len(names)} patches tried', flush=True)
    return ['No aplican estos parches:', '', *report] if report else []


def main(release, output):
    """CLI entrypoint"""
    before = chromium_version()
    problems = rebase(release)
    if not problems:
        problems = check_repository() + check_patches()
    after = chromium_version()

    title = f'Helium {release}: ' + ('hay que adaptar Punku' if problems else 'listo para actualizar')
    chromium = f'Chromium {before} → {after}' if before != after else f'el mismo Chromium, {after}'
    body = [f'Ha salido [Helium {release}]({RELEASE_PAGE}{release}) para Windows, con {chromium}.', '']
    if problems:
        body += problems
    else:
        body += ['El rebase no tiene conflictos y todos los parches aplican. Falta compilar y probar.']
    body += ['', 'Los pasos para actualizar están en [punku/README.md]('
             f'{GUIDE}#actualizar-a-la-última-versión-de-helium).']
    Path(output).write_text(json.dumps({'title': title, 'body': '\n'.join(body)}), encoding='utf-8')
    print(f'\n{title}\n\n' + '\n'.join(body))


if __name__ == '__main__':
    main(*sys.argv[1:])
