# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.
"""
Draws Punku's icons from the SVGs in punku/branding, and puts them in the source tree
in the place of Helium's.

Helium's own resource lists say where its logo goes, so new places are followed on
their own, and a new kind of logo stops the build instead of being shipped.
"""

import io
import re
import xml.etree.ElementTree as xml
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

SVGS = Path(__file__).resolve().parent / 'branding'
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256)
FAVICON_COLOR = '#3C4043'

# How far the control points of a circle's quarter are from its ends
_KAPPA = 0.5523

_ICON_HEADER = '''\
// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.
'''


class Drawing:
    """
    The filled shapes of a simple SVG, in units of its view box. Each is a colour and
    a list of commands: (M, x, y), (L, x, y), (C, x1, y1, x2, y2, x, y) or (Z,)
    """

    def __init__(self, shapes, width, height):
        self.shapes = shapes
        self.width = width
        self.height = height

    @classmethod
    def load(cls, name):
        root = xml.parse(SVGS / f'{name}.svg').getroot()
        left, top, width, height = map(float, root.get('viewBox').split())
        assert (left, top) == (0, 0), name

        shapes = []
        for node in root:
            tag = node.tag.rpartition('}')[2]
            if tag == 'rect':
                commands = _rounded_rect(*(float(node.get(key))
                                           for key in ('x', 'y', 'width', 'height', 'rx')))
            elif tag == 'path':
                commands = _parse_path(node.get('d'))
            else:
                raise ValueError(f'{name}.svg: <{tag}> is not supported')
            shapes.append((node.get('fill'), _transform(commands, node.get('transform', ''))))
        return cls(shapes, width, height)

    def moved(self, scale, dx, dy, width, height):
        """Returns a copy scaled and then moved, on a canvas of another size"""
        shapes = [(fill, _apply(commands, scale, dx, dy)) for fill, commands in self.shapes]
        return Drawing(shapes, width, height)

    def fitted(self, share, size=256):
        """Returns a copy centred on a square canvas, filling the given share of it"""
        points = [point for _, commands in self.shapes for point in _points(commands)]
        left, right = min(x for x, _ in points), max(x for x, _ in points)
        top, bottom = min(y for _, y in points), max(y for _, y in points)
        scale = size * share / max(right - left, bottom - top)
        return self.moved(scale, size / 2 - scale * (left + right) / 2,
                          size / 2 - scale * (top + bottom) / 2, size, size)

    def render(self, width, height=None, color=None):
        """Returns an antialiased image, in one colour if given"""
        height = height or width
        samples = max(4, min(16, 4096 // max(width, height)))
        scale = min(width / self.width, height / self.height) * samples

        image = Image.new('RGBA', (width, height), (0, 0, 0, 0))
        for fill, commands in self.shapes:
            mask = _fill(_outlines(commands), scale, (width * samples, height * samples))
            layer = Image.new('RGBA', (width, height), color or fill)
            layer.putalpha(mask.reduce(samples))
            image = Image.alpha_composite(image, layer)
        return image

    def svg(self):
        """Returns the source of an SVG with these shapes"""
        paths = ''.join(f'<path fill="{fill}" d="{_path_data(commands)}"/>'
                        for fill, commands in self.shapes)
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.width:g}" '
                f'height="{self.height:g}" viewBox="0 0 {self.width:g} {self.height:g}">'
                f'{paths}</svg>\n')

    def vector_icon(self, colored):
        """Returns the source of a Chromium vector icon with these shapes"""
        lines = [f'CANVAS_DIMENSIONS, {self.width:g}']
        for fill, commands in self.shapes:
            if colored:
                rgb = ', '.join(f'0x{fill[i:i + 2]}' for i in (1, 3, 5))
                lines += ['NEW_PATH', f'PATH_COLOR_ARGB, 0xFF, {rgb}']
            lines += [', '.join([_ICON_COMMANDS[name], *map(_icon_number, values)])
                      for name, *values in commands]
        if not colored:
            lines.insert(1, 'FILL_RULE_NONZERO')
        return _ICON_HEADER + '\n' + ',\n'.join(lines) + '\n'


_ICON_COMMANDS = {'M': 'MOVE_TO', 'L': 'LINE_TO', 'C': 'CUBIC_TO', 'Z': 'CLOSE'}


def _icon_number(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return f'{text}f' if '.' in text else text


def _parse_path(data):
    """Parses absolute M, L, C, Q and Z commands, turning quadratic curves into cubic ones"""
    commands, position = [], (0, 0)
    for name, values in re.findall(r'([A-Za-z])([^A-Za-z]*)', data):
        values = [float(value) for value in re.findall(r'-?[\d.]+', values)]
        count = {'M': 2, 'L': 2, 'C': 6, 'Q': 4, 'Z': 0}.get(name)
        if count is None or len(values) != count:
            raise ValueError(f'unsupported path command: {name} {values}')
        if name == 'Q':
            (x0, y0), (x1, y1, x2, y2) = position, values
            values = [(x0 + 2 * x1) / 3, (y0 + 2 * y1) / 3, (x2 + 2 * x1) / 3, (y2 + 2 * y1) / 3,
                      x2, y2]
            name = 'C'
        if values:
            position = values[-2:]
        commands.append((name, *values))
    return commands


def _rounded_rect(x, y, width, height, radius):
    right, bottom, near = x + width, y + height, radius * (1 - _KAPPA)
    return [
        ('M', x + radius, y), ('L', right - radius, y),
        ('C', right - near, y, right, y + near, right, y + radius),
        ('L', right, bottom - radius),
        ('C', right, bottom - near, right - near, bottom, right - radius, bottom),
        ('L', x + radius, bottom),
        ('C', x + near, bottom, x, bottom - near, x, bottom - radius),
        ('L', x, y + radius),
        ('C', x, y + near, x + near, y, x + radius, y), ('Z', ),
    ]


def _apply(commands, scale, dx, dy):
    return [(name, *(value * scale + (dy if i % 2 else dx) for i, value in enumerate(values)))
            for name, *values in commands]


def _transform(commands, transform):
    """Applies an SVG transform made of translations and scales"""
    for name, values in reversed(re.findall(r'(\w+)\(([^)]*)\)', transform)):
        values = [float(value) for value in values.split()]
        if name == 'translate' and len(values) == 2:
            commands = _apply(commands, 1, *values)
        elif name == 'scale' and len(values) == 1:
            commands = _apply(commands, values[0], 0, 0)
        else:
            raise ValueError(f'unsupported transform: {transform}')
    return commands


def _outlines(commands):
    """Yields each closed outline as a list of points"""
    outline = []
    for name, *values in commands:
        if name == 'Z':
            yield outline
            outline = []
        elif name == 'C':
            points = [outline[-1], *zip(values[::2], values[1::2])]
            for step in range(1, 33):
                t = step / 32
                weights = ((1 - t)**3, 3 * t * (1 - t)**2, 3 * t * t * (1 - t), t**3)
                outline.append(tuple(sum(w * p[axis] for w, p in zip(weights, points))
                                     for axis in (0, 1)))
        else:
            outline.append(tuple(values))
    assert not outline, 'every outline has to be closed'


def _fill(outlines, scale, size):
    """
    Returns a mask of the outlines with the nonzero rule: one inside another is a hole
    if it turns the other way. No outline may cross itself.
    """
    turns = [Image.new('L', size, 0), Image.new('L', size, 0)]
    for outline in outlines:
        area = sum(x0 * y1 - x1 * y0
                   for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]))
        layer = Image.new('L', size, 0)
        ImageDraw.Draw(layer).polygon([(x * scale, y * scale) for x, y in outline], 1)
        turns[area > 0] = ImageChops.add(turns[area > 0], layer)
    return ImageChops.difference(*turns).point(lambda turn: 255 if turn else 0)


def _points(commands):
    return [point for outline in _outlines(commands) for point in outline]


def _path_data(commands):
    return ' '.join(' '.join([name, *(f'{value:.2f}'.rstrip('0').rstrip('.') for value in values)])
                    for name, *values in commands)


def _png(image):
    output = io.BytesIO()
    image.save(output, 'PNG', optimize=True)
    return output.getvalue()


def _ico(images):
    output = io.BytesIO()
    images[-1].save(output, 'ICO', sizes=[image.size for image in images],
                    append_images=images[:-1])
    return output.getvalue()


def draw():
    """Returns the contents of each of Helium's logo files, drawn with Punku's logo"""
    app, small, page = map(Drawing.load, ('app', 'small', 'document'))
    # The logo in the interface has no margin of its own.
    mark = Drawing.load('mark').fitted(0.96)
    # The background of the app icon, without its margin
    tile = app.moved(256 / 980, -22 * 256 / 980, -22 * 256 / 980, 256, 256)
    wordmark = Drawing.load('wordmark')

    def icon(size):
        return (small if size <= 32 else app).render(size)

    def document(size):
        image = page.render(size)
        badge = icon(max(8, round(size * 0.5)))
        image.alpha_composite(badge, ((size - badge.width) // 2, round(size * 0.42)))
        return image

    def logo(scale, color):
        image = Image.new('RGBA', (140 * scale, 32 * scale), (0, 0, 0, 0))
        image.alpha_composite(mark.render(30 * scale, color=color), (scale, scale))
        image.alpha_composite(wordmark.render(77 * scale, 22 * scale, color=color),
                              (38 * scale, 5 * scale))
        return image

    files = {
        'branding/product_logo.svg': tile.svg().encode(),
        'branding/product_logo.icon': mark.vector_icon(colored=False).encode(),
        'branding/product_logo_color.icon': tile.vector_icon(colored=True).encode(),
        'branding/product_logo.png': _png(logo(1, '#000000')),
        'branding/product_logo_200.png': _png(logo(2, '#000000')),
        'branding/product_logo_white.png': _png(logo(1, '#FFFFFF')),
        'branding/product_logo_white_200.png': _png(logo(2, '#FFFFFF')),
        'branding/product_logo_22_mono.png': _png(mark.render(22, color='#000000')),
        'favicons/favicon_ntp_16.png': _png(mark.render(16, color=FAVICON_COLOR)),
        'favicons/favicon_ntp_32.png': _png(mark.render(32, color=FAVICON_COLOR)),
        'generated/app.ico': _ico([icon(size) for size in ICON_SIZES]),
        'generated/document.ico': _ico([document(size) for size in ICON_SIZES]),
    }
    for size in ICON_SIZES:
        files[f'generated/product_icon/{size}x{size}.png'] = _png(icon(size))
    return files


def destinations(lists):
    """Yields each logo in Helium's resource lists, and where it is copied to"""
    for path in lists:
        for line in path.read_text(encoding='utf-8').splitlines():
            asset, _, target = line.strip().partition(' ')
            if asset.startswith(('branding/', 'generated/')) or 'favicon_ntp' in asset:
                yield asset, target


def install(tree, lists):
    """Writes Punku's logo over Helium's in the source tree"""
    files = draw()
    targets = [(target, asset) for asset, target in destinations(lists)]
    unknown = sorted({asset for _, asset in targets} - set(files))
    if unknown:
        raise ValueError(f"Helium has logos that punku/branding.py doesn't draw: {unknown}")

    # The welcome page is downloaded with its own copy.
    targets.append(('components/helium_onboarding/public/favicon.png',
                    'generated/product_icon/256x256.png'))

    for target, asset in targets:
        path = tree / target
        if not path.parent.is_dir():
            raise ValueError(f"{path.parent} doesn't exist; did Chromium move {path.name}?")
        path.write_bytes(files[asset])
    print(f"Installed Punku's logo in {len(targets)} places")
