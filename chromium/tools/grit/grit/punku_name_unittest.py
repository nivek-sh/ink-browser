#!/usr/bin/env python3
# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.

import os
import sys
import unittest

if __name__ == '__main__':
  sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

from grit import punku_name


class PunkuNameUnittest(unittest.TestCase):
  def check(self, text, expected, lang='en', source=None):
    self.assertEqual(punku_name.replace(text, lang, lambda: source or text), expected)

  def testProduct(self):
    self.check('Chromium', 'Punku')
    self.check('About Google Chrome', 'About Punku')
    self.check("Helium's settings, and Helium", "Punku's settings, and Punku")
    self.check('Unrelated', 'Unrelated')

  def testOthersKeepTheirName(self):
    for text in (
      'Chrome Web Store', 'Chrome Root Program', 'ChromeOS', 'Chrome OS', 'Chromebook',
      'Helium services', 'Copyright 2026 The Chromium Authors.', 'Helium Partner',
      'Paying for this service will support the development of Helium.',
    ):
      self.check(text, text)
    self.check(
      'Chromium is made possible by the <a href="$1">Chromium</a> open source project',
      'Punku is made possible by the <a href="$1">Chromium</a> open source project',
    )
    self.check(
      'Helium services are optional, and Helium works without them.',
      'Helium services are optional, and Punku works without them.',
    )

  def testTranslations(self):
    self.check('Acerca de Chromium', 'Acerca de Punku', 'es', 'About Chromium')
    self.check('Chromiumについて', 'Punkuについて', 'ja', 'About Chromium')
    self.check('Tietoja Chromiumista', 'Tietoja Chromiumista', 'fi', 'About Chromium')
    self.check('Servicios de Helium', 'Servicios de Helium', 'es', 'Helium services')
    self.check('Tienda web de Chrome', 'Tienda web de Chrome', 'es', 'Chrome Web Store')
    self.check(
      'Añade a Chromium algo de Chrome Web Store',
      'Añade a Punku algo de Chrome Web Store',
      'es',
      'Add something to Chromium from the Chrome Web Store',
    )

  def testAddresses(self):
    self.check('Go to chrome://flags', 'Go to punku://flags')
    self.check('Go to helium://flags', 'Go to punku://flags')
    self.check('<a href="chrome://flags">', '<a href="chrome://flags">')
    self.check('<a href="helium://flags">', '<a href="chrome://flags">')


if __name__ == '__main__':
  unittest.main()
