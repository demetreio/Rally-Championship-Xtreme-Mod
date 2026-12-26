"""Pass timed road data to the same GDI+ tool that builds the race posters."""
import struct
import subprocess
from .menu import _timed


def build(artist, points, turtle_points):
    source = bytearray()
    for knots, origin in ((points, 1360), (turtle_points, 610)):
        route, metres = _timed(knots)
        source.extend(struct.pack('<If', len(route), metres))
        for x, y, z in route:
            source.extend(struct.pack('<3f', x, origin-y, z))

    subprocess.run([artist, '--menu', artist.parent], input=source, check=True)
    assets = {}
    for stem in ('georgia0', 'georgia1', 'georgia-card', 'georgia-card2'):
        name = stem + '.bgra'
        data = (artist.parent/name).read_bytes()
        width, height = (1024, 1024) if '-card' in stem else (512, 128)
        if len(data) != 4*width*height:
            raise ValueError(f'Unexpected menu texture size for {name}')
        assets['RCX-Grass/'+name] = data
    return assets
