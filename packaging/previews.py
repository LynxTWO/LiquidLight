"""Render the preview images and a GitHub-compatible gallery from the saver."""
from argparse import ArgumentParser
from pathlib import Path
from PIL import Image
from catalog import ASSETS, ROOT, SAVER, catalog, frames


def render(exe, w, h, first, last):
    size = 4 * w * h
    with frames(exe, w, h, first, last, 1) as child:
        for _ in range(first, last + 1):
            pixels = child.stdout.read(size)
            if len(pixels) != size:
                raise RuntimeError('Incomplete GPU readback')
            yield Image.frombytes('RGB', (w, h), pixels, 'raw', 'BGRX')
        if child.stdout.read(1) or child.wait():
            raise RuntimeError('Unexpected renderer output')


def create(exe):
    ASSETS.mkdir(parents=True, exist_ok=True)
    rows = catalog()
    for (n, name, family), im in zip(rows, render(exe, 860, 360, 1, len(rows)), strict=True):
        im.save(ASSETS / f'{n}.jpg', quality=90, subsampling=0, optimize=True)
    hero, = render(exe, 2064, 864, 59, 59)
    hero.save(ASSETS / 'collision.jpg', quality=94, subsampling=0, optimize=True)

    lines = ['# The 90 presets · 1.0.1', '',
             '[Liquid Light](../README.md) · [Download the latest release](https://github.com/LynxTWO/LiquidLight/releases/latest)',
             '', 'Each preview is a fresh SDR render in the **Display refresh** profile. '
             'Use the number beside a name to find it in **Configure**. Select a picture for a closer look.', '']
    for first in range(0, len(rows), 15):
        group = rows[first:first + 15]
        lines.extend([f'## {group[0][0]} – {group[-1][0]}', '', '| | | |', '|:--|:--|:--|'])
        for start in range(0, len(group), 3):
            items = []
            for n, name, family in group[start:start + 3]:
                pic = f'images/{n}.jpg'
                items.append(f'[![{name}]({pic})]({pic})<br>**{n} · {name}**<br>{family}')
            lines.append('| ' + ' | '.join(items) + ' |')
        lines.append('')
    (ROOT / 'docs/presets.md').write_text('\n'.join(lines), encoding='utf-8', newline='\n')
    print('Rendered 90 preset images, cover and gallery.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--saver', type=Path, default=SAVER)
    create(parser.parse_args().saver)
