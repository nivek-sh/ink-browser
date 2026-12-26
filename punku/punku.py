#!/usr/bin/env python3
# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.
"""
Punku development commands. Run them through punku.ps1.

Punku is this repository: Helium's core with our patches on top. The Windows
build comes from an unmodified helium-windows checkout in build/win, pinned in
punku/upstream.json. It expects Helium in its own submodule, so the paths it uses
are pointed at this repository before its modules are imported.
"""

import json
import os
import re
import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'build'
WIN = BUILD / 'win'
PINS = ROOT / 'punku' / 'upstream.json'
SEVENZIP_KEY = r'SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\7zFM.exe'
RELEASES = 'https://api.github.com/repos/imputnet/helium-windows/releases?per_page=30'

# These commands of helium-windows would rebase onto Helium's main branch, or
# create worktrees of helium-windows rather than of this repository.
BLOCKED = {'pull': "use 'punku sync'", 'wt': 'worktrees are not supported yet'}


# Files that name an address of Helium without ever connecting to it
HELIUM_ADDRESSES = {
    # Adds usage data to extension updates, only if they come from this domain
    'chrome/browser/extensions/updater/chrome_extension_downloader_factory.cc',
    # Contact details of the Linux package, which Punku doesn't have yet
    'chrome/installer/linux/common/chromium-browser.info',
    # The hint in an empty text field, on a page that Punku doesn't show
    'chrome/browser/resources/settings/privacy_page/services_page.html',
}


class PunkuError(Exception):
    pass


def git(*args, repo=ROOT, check=True):
    """Runs git and returns its output"""
    result = subprocess.run(['git', '-C', str(repo), *args], text=True, encoding='utf-8',
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if check and result.returncode != 0:
        raise PunkuError(f'git {" ".join(args)} failed:\n{result.stderr.strip()}')
    return result.stdout.strip() if check else result.returncode


def find_visual_studio():
    """
    Tells Chromium where Visual Studio 2026 is. It only looks in Program Files,
    but the Build Tools are installed in Program Files (x86).
    """
    if 'vs2026_install' in os.environ:
        return
    vswhere = Path(os.environ['ProgramFiles(x86)'],
                   'Microsoft Visual Studio/Installer/vswhere.exe')
    if vswhere.exists():
        path = subprocess.run([str(vswhere), '-products', '*', '-latest', '-version',
                               '[18.0,19.0)', '-property', 'installationPath'],
                              check=True, text=True, stdout=subprocess.PIPE).stdout.strip()
        if path:
            os.environ['vs2026_install'] = path


def load_dev():
    """Imports dev.py of helium-windows, set up to build this repository"""
    # pylint: disable=import-outside-toplevel,import-error
    # Only here, so that 'sync' also works on Linux, see check_release.py.
    import _winapi
    import winreg

    sys.path[:0] = [str(WIN), str(ROOT / 'utils')]
    import scripts

    scripts.HELIUM_REPO = ROOT
    scripts.BUILD_DIR = BUILD
    scripts.SOURCE_TREE = BUILD / 'src'
    scripts.DOWNLOAD_CACHE = BUILD / 'download_cache'
    scripts.OUT_DIR = scripts.SOURCE_TREE / 'out' / 'Default'

    import branding
    import dev

    # Its icons are generated from Helium's, by their path in the submodule.
    # Only this folder is linked, since linking all of this repository would
    # put build/win inside of itself.
    resources = WIN / 'helium-chromium/resources'
    if not resources.exists():
        _winapi.CreateJunction(str(ROOT / 'resources'), str(resources))

    try:
        winreg.CloseKey(winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, SEVENZIP_KEY))
    except OSError:
        # 7-Zip isn't installed, but NanaZip provides the same command.
        dev.USE_REGISTRY = '7z'

    upstream_resources = dev.source.copy_resources

    def copy_resources():
        upstream_resources()
        branding.install(scripts.SOURCE_TREE, [WIN / 'resources/platform_resources.txt',
                                               ROOT / 'resources/helium_resources.txt'])

    dev.source.copy_resources = copy_resources

    upstream_autoninja = dev.gn.autoninja

    def autoninja(*args):
        check_servers(scripts.SOURCE_TREE)
        drop_stale_welcome_page(scripts.SOURCE_TREE, scripts.OUT_DIR)
        return upstream_autoninja(*args)

    dev.gn.autoninja = autoninja

    upstream_args = dev.gn.args
    flags = (ROOT / 'punku' / 'flags.gn').read_text(encoding='utf-8')
    dev.gn.args = lambda arm, is_dev: upstream_args(arm, is_dev) + flags
    return dev


def drop_stale_welcome_page(tree, out):
    """
    Removes the bundled welcome page if its sources are newer. Its build only
    depends on the folders they are in, so changes inside a file go unnoticed.
    """
    bundle = out / 'gen/components/helium_onboarding/dist/index.html'
    page = tree / 'components/helium_onboarding'
    if bundle.exists():
        built = bundle.stat().st_mtime
        if any(path.stat().st_mtime > built for folder in ('src', 'public')
               for path in (page / folder).rglob('*')):
            shutil.rmtree(bundle.parent)


def check_servers(tree):
    """
    Stops the build if the source tree refers to a server of Helium that we don't
    know. Punku must not contact them, and a new release could add one.
    """
    helium = re.compile(rb'helium\.computer|imput\.net|heliumconnectivitycheck')
    paths = {tree / path.relative_to(ROOT / 'chromium')
             for path in (ROOT / 'chromium').rglob('*')}
    applied = (tree / '.pc/applied-patches').read_text(encoding='utf-8').split()
    for patch in applied:
        folder = tree / '.pc' / patch
        paths.update(tree / path.relative_to(folder) for path in folder.rglob('*'))
    for folder in ('components/helium_onboarding/src', 'third_party/ublock'):
        paths.update((tree / folder).rglob('*'))

    known = {tree / path for path in HELIUM_ADDRESSES}
    found = []
    for path in sorted(paths - known):
        if path.is_file():
            content = path.read_bytes()
            found += [f'{path}:{content.count(b'\n', 0, match.start()) + 1}'
                      for match in helium.finditer(content)]
    if found:
        raise PunkuError("these files refer to Helium's servers, see check_servers in punku.py:\n"
                       + '\n'.join(found))


def restore_line_endings():
    """
    Undoes the CRLF line endings that merging and unmerging patches writes to
    the series files on Windows, which would show up as changes to every line
    """
    for series in (ROOT / 'patches/series', WIN / 'patches/series'):
        # Merging moves the series of helium-windows away.
        content = series.read_bytes() if series.exists() else b''
        if b'\r\n' in content:
            series.write_bytes(content.replace(b'\r\n', b'\n'))


def run(*args):
    """[args] - runs the development build with its own profile"""
    profile = Path(os.environ['LOCALAPPDATA']) / 'Punku' / 'dev-profile'
    subprocess.run([str(BUILD / 'src/out/Default/chrome.exe'), f'--user-data-dir={profile}',
                    '--enable-ui-devtools', *args], check=True)


def check():
    """- checks that all patches apply, on an unpatched build/src"""
    if (BUILD / 'src/.pc/applied-patches').exists():
        raise PunkuError("build/src has patches applied; run 'punku pop' first")
    subprocess.run([sys.executable, str(ROOT / 'devutils/validate_patches.py'), '-l',
                    str(BUILD / 'src'), '-s', str(ROOT / 'patches/series'), '-p',
                    str(ROOT / 'patches'), '-v'], check=True)


def latest_release():
    """Returns the newest stable helium-windows release"""
    with urllib.request.urlopen(RELEASES, timeout=30) as response:
        releases = json.load(response)
    stable = [item['tag_name'] for item in releases
              if not item['prerelease'] and not item['draft']]
    return max(stable, key=lambda tag: tuple(map(int, tag.split('.'))))


def status():
    """- shows the Helium release Punku is based on, and the newest one"""
    pins = json.loads(PINS.read_text(encoding='utf-8'))
    ours = git('rev-list', '--count', f'{pins["helium_commit"]}..HEAD')
    print(f'base:     helium-windows {pins["helium_windows"]} (core {pins["helium_commit"][:8]})')
    print(f'chromium: {(ROOT / "chromium_version.txt").read_text().strip()}')
    print(f'punku:    {ours} commits on top')
    print(f'newest:   helium-windows {latest_release()}')


def sync(*args):
    """[release] - rebases Punku onto a helium-windows release, by default the newest"""
    if len(args) > 1:
        raise PunkuError('usage: punku sync [release]')
    if git('status', '--porcelain'):
        raise PunkuError('commit or stash your changes first')
    if (WIN / 'patches/series.merged').exists():
        raise PunkuError("run 'punku pop' and 'punku unmerge' first, "
                         'so that no patch edits are lost')

    pins = json.loads(PINS.read_text(encoding='utf-8'))
    release = args[0] if args else latest_release()

    # A Windows release pins the exact core commit that it was built from.
    git('fetch', '--quiet', '--tags', 'origin', repo=WIN)
    git('fetch', '--quiet', '--tags', 'upstream')
    commit = git('rev-parse', f'{release}:helium-chromium', repo=WIN)

    if release == pins['helium_windows']:
        print(f'already on {release}')
        return

    # When it is already on a newer one, a rebase with conflicts was finished by hand.
    if (git('merge-base', '--is-ancestor', commit, 'HEAD', check=False) != 0 or
            git('merge-base', '--is-ancestor', commit, pins['helium_commit'], check=False) == 0):
        backup = f'punku-before-{release}'
        git('tag', '--force', backup, 'HEAD')
        print(f'rebasing onto {release} ({commit[:8]}); the previous state is tagged {backup}')
        if subprocess.run(['git', '-C', str(ROOT), 'rebase', '--onto', commit,
                           pins['helium_commit']]).returncode != 0:
            raise PunkuError("resolve the conflicts, run 'git rebase --continue', "
                           f"and then 'punku sync {release}' again\n"
                           "or go back with 'git rebase --abort'")

    git('checkout', '--quiet', release, repo=WIN)
    pins.update(helium_windows=release, helium_commit=commit)
    PINS.write_text(json.dumps(pins, indent=2) + '\n', encoding='utf-8', newline='\n')
    git('commit', '--quiet', '-m', f'punku: base on helium-windows {release}', '--', str(PINS))
    print(f"now on {release}; run 'punku reset' and 'punku setup' to rebuild the source tree")


OWN = {function.__name__: function for function in (run, check, status, sync)}


def usage(dev):
    commands = {**dev.COMMANDS, **OWN}
    lines = ['usage: punku <command>', '\tq <args> runs the patch tool in build/src']
    lines += [f'\t{name} {function.__doc__}' for name, function in commands.items()
              if name not in BLOCKED]
    return '\n'.join(lines)


def main(argv):
    """CLI entrypoint"""
    # The build looks up python3 on PATH; Windows' own is only a store link.
    os.environ['PATH'] = os.pathsep.join(
        [str(BUILD / 'tools/python'), str(BUILD / 'tools'), os.environ['PATH']])

    name = argv[0] if argv else None
    try:
        if name in BLOCKED:
            raise PunkuError(f"'{name}' is not available: {BLOCKED[name]}")
        if name in OWN:
            OWN[name](*argv[1:])
            return 0
        find_visual_studio()
        dev = load_dev()
        if name == 'q':
            return dev.q(*argv[1:], check=False).returncode
        if name not in dev.COMMANDS:
            print(usage(dev), file=sys.stderr)
            return 1
        try:
            return dev.main(argv)
        finally:
            restore_line_endings()
    except PunkuError as error:
        print(f'punku: {error}', file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as error:
        print(f'punku {name}: {error}', file=sys.stderr)
        return error.returncode or 1


if __name__ == '__main__':
    if shutil.which('git') is None:
        sys.exit('punku: git is not on PATH')
    sys.exit(main(sys.argv[1:]))
