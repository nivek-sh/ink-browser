# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.
"""
Writes Punku's name in the browser's texts, in the place of Chromium's and Helium's.

It runs when the texts are packed into the build, after their translations have been
found, so the source files and the translations are never changed.
"""

import re

NAME = 'Punku'

# Neither side can be a Latin letter, so that ChromeOS and the inflected names of some
# languages are left alone. Other scripts are fine: there are no spaces in Japanese.
_LATIN = r'A-Za-z0-9_\u00C0-\u024F'
_PRODUCT = rf'(?<![{_LATIN}])(?:(?:Google )?Chrome|Chromium|Helium)(?![{_LATIN}])'

# What isn't about this browser: the servers that Helium runs and what it earns from
# its partners, services of Google, and the credit due to the projects Punku is made from
_HELIUM_ITSELF = (r"Helium(?:'s)? (?:services|servers|push server|Partner)\b"
                  r'|development of Helium\b')
_OTHERS = (r'(?:Google )?Chrom(?:e|ium) (?:Root Program|Web [Ss]tore|Remote Desktop|OS)\b'
           r'|Chromium(?=</a>)|Chromium open source project'
           r'|(?:Chromium|Helium) Authors')

_NAMES = re.compile(f'(?:{_HELIUM_ITSELF}|{_OTHERS})|(?P<product>{_PRODUCT})')
_KEPT = re.compile(f'{_HELIUM_ITSELF}|{_OTHERS}')
_KEPT_HELIUM = re.compile(_HELIUM_ITSELF)

# Addresses are shown with Punku's scheme, but links only work with Chromium's.
_LINK = re.compile(r'(?<=["\'=])helium://')
_ADDRESS = re.compile(r'(?<!["\'=])\b(?:chrome|helium)://')


def _replace_names(text):
  return _NAMES.sub(lambda m: NAME if m['product'] else m[0], text)


def replace(text, lang, get_source):
  """Returns a text of the browser with Punku's name.

  Args:
    text: The text, in any language.
    lang: The code of its language.
    get_source: Returns the original text, in English. It is only called if needed.
  """
  if '://' in text:
    text = _ADDRESS.sub('punku://', _LINK.sub('chrome://', text))
  if 'Chrom' not in text and 'Helium' not in text:
    return text

  if not lang.lower().startswith('en'):
    # The words around a name can't be recognized in every language, but the original
    # text tells what it is about. If only a part of it is about Helium itself, a
    # translation keeps the name everywhere rather than putting Punku's on its servers.
    source = get_source()
    if _KEPT_HELIUM.search(source) or (
      _KEPT.search(source) and _replace_names(source) == source
    ):
      return text

  return _replace_names(text)
