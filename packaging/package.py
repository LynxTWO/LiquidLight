"""Assemble a self-contained offline guide and the Windows x64 release ZIP."""
from argparse import ArgumentParser
from base64 import b64encode
import hashlib
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from catalog import ASSETS, ROOT, SAVER, catalog

VERSION = '1.0.1'
PREFIX = f'LiquidLight-{VERSION}'
SOURCE = ROOT / 'packaging'

NOTES = {
    'Paint bloom': 'Look for small ripples in the pigment along the boundary between two colors. Lower Speed to follow a single fold.',
    'Radial burst': 'Follow a ray away from the center. The Scale control changes the distance from the core to the tips.',
    'Oil rings': 'Look along the edge of the dark pool for thin bands of reflected light.',
    'Petri dish': 'Inspect the curved edge of the pool and the fine texture in its interior.',
    'Mineral dust': 'Watch the points of light on the surface. The flakes drift with the current and catch light as they turn.',
    'Marbling': 'Follow a narrow vein around a larger fold. Lower turbulence for a gentler pull on the neighboring bands.',
    'Strata': 'Watch the layers of pigment slip past each other along their long edges.',
    'Combed paint': 'Look for fine ridges running along the direction of the comb. Try rotating the scene to study their spacing.',
    'Feather': 'Trace the thin barbs away from the spine. The fine ridges of color are easiest to see at full resolution.',
    'Oil drops': 'Look for the bright rim, shaded side and shadow under each dome. In some presets the film opens and color spreads into the paint. Try 35 Lagoon coral.',
    'Vapor': 'Follow the curving edge of the cloud and watch its shadow move through the thicker part of the plume.',
    'Filaments': 'Look for fine, translucent strands folding into the current. Try 60 fps Deep to sample more points through each strand.',
    'Embers': 'Follow the bright, suspended particles as the smoke moves around them.',
    'Immersion': 'Watch the broad head of a plume roll back on itself and leave a thin trail of dye behind.',
    'Ink jet': 'Trace the narrow stream into the wider plume. The curl changes as material moves through the volume.',
    'Two dyes': 'Follow the boundary where the two colors meet. Try 59 Collision in 60 fps Deep to inspect the shadows between folds.'
}


def image(name):
    data = (ASSETS / f'{name}.jpg').read_bytes()
    if not data.startswith(b'\xff\xd8') or not data.endswith(b'\xff\xd9'):
        raise ValueError(f'Expected a JPEG for {name}')
    return 'data:image/jpeg;base64,' + b64encode(data).decode('ascii')


def offline_guide():
    rows = catalog()
    if {r[2] for r in rows} != set(NOTES):
        raise ValueError('Guide descriptions do not match preset families')
    looks = [[n, title, group, image(n)] for n, title, group in rows]
    template = (SOURCE / 'guide.html').read_text('utf-8')
    for key, value in [('__COVER__', image('collision')),
                       ('__LOOKS__', json.dumps(looks)),
                       ('__NOTES__', json.dumps(NOTES))]:
        if template.count(key) != 1:
            raise ValueError(f'Unexpected template marker count for {key}')
        template = template.replace(key, value.replace('</', r'<\/'))
    return template.encode('utf-8')


def digest(stream):
    h = hashlib.sha256()
    for chunk in iter(lambda: stream.read(1024 * 1024), b''):
        h.update(chunk)
    return h.hexdigest()


def checksum(file):
    with file.open('rb') as stream:
        return digest(stream)


def package(directory, saver, tour=None):
    directory.mkdir(parents=True, exist_ok=True)
    archive = directory / f'{PREFIX}-windows-x64.zip'
    checks = directory / 'SHA256SUMS.txt'
    if archive.exists() or checks.exists():
        raise FileExistsError('Choose a fresh output directory.')
    if tour and (not tour.is_file() or tour.name != f'{PREFIX}-preset-tour.mp4'):
        raise ValueError(f'Expected an existing {PREFIX}-preset-tour.mp4')
    quick = (SOURCE / 'Quick start.txt').read_text('utf-8').replace('\n', '\r\n')
    guide = offline_guide()
    binaries = [('LiquidLight.scr', saver), ('Quick start.txt', quick.encode('utf-8')),
                ('Preset guide.html', guide)]
    expected = {name: checksum(value) if isinstance(value, Path)
                else hashlib.sha256(value).hexdigest() for name, value in binaries}
    with TemporaryDirectory(dir=directory) as tmp:
        path = Path(tmp) / archive.name
        with ZipFile(path, 'x') as z:
            for name, value in binaries:
                # Stable member metadata. The ZIP also depends on the zlib version.
                info = ZipInfo(name, (2026, 12, 27, 0, 0, 0))
                info.create_system = 0
                info.external_attr = 0x20
                info.compress_type = ZIP_DEFLATED
                if isinstance(value, Path):
                    with value.open('rb') as src, z.open(info, 'w') as dst:
                        shutil.copyfileobj(src, dst, length=1024 * 1024)
                else:
                    z.writestr(info, value)
        with ZipFile(path) as z:
            if z.namelist() != list(expected):
                raise ValueError('Unexpected release contents')
            for name, original in expected.items():
                with z.open(name) as member:
                    if digest(member) != original:
                        raise ValueError(f'Corrupt archive member {name}')
        files = [path] + ([tour] if tour else [])
        lines = [f'{checksum(file)}  {file.name}' for file in files]
        temp_checks = Path(tmp) / checks.name
        temp_checks.write_text('\n'.join(lines) + '\n', encoding='ascii', newline='\n')
        path.rename(archive)
        temp_checks.rename(checks)
    print(*lines, sep='\n')
    print(expected['LiquidLight.scr'], ' LiquidLight.scr (extracted)')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--saver', type=Path, default=SAVER)
    parser.add_argument('--tour', type=Path, help='also hash a separately rendered tour')
    args = parser.parse_args()
    package(args.directory, args.saver, args.tour)
