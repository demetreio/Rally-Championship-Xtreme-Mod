"""Build the Georgian profile's UI in memory. All filenames are relative to Data.

Single Stage has six fixed country buttons and four numbered stage buttons.
The renderer uses spare track records 16 and 17 for a seventh rally, leaving
the original six rallies and their 24 courses intact.
"""
from pathlib import Path
import math
import re
import struct


# Unused-slot marker, notes, season and road surface. The UI interprets
# a percent sign as a format directive.
_TEXT = {
    'English': (
        'Unused',
        'Georgian Rally follows the Sh30 towards Tianeti. Look through the trees '
        'for the next bend and stay off the leaves on the shoulder.',
        'Early autumn', 'Tarmac 100%%'),
    'French': (
        'Non utilisé',
        'Le rallye de Géorgie suit la Sh30 vers Tianeti. Anticipez les virages '
        "entre les arbres et évitez les feuilles sur l'accotement.",
        "Début d'automne", 'Asphalte 100%%'),
    'German': (
        'Unused',
        'Die Rallye Georgien folgt der Sh30 nach Tianeti. Achte zwischen den Bäumen '
        'auf die nächste Kurve und meide das Laub am Straßenrand.',
        'Frühherbst', 'Asphalt 100%%'),
    'Italian': (
        'Inutilizzato',
        'Il Rally di Georgia segue la Sh30 verso Tianeti. Anticipa le curve '
        'tra gli alberi ed evita le foglie ai bordi della strada.',
        'Inizio autunno', 'Asfalto 100%%'),
    'Spanish': (
        'Libre',
        'El Rally de Georgia sigue la Sh30 hacia Tianeti. Anticipa las curvas '
        'entre los árboles y evita las hojas en los bordes de la carretera.',
        'Principios de otoño', 'Asfalto 100%%'),
}


_SUMMER = {
    'English': 'Late summer, dry and clear',
    'French': "Fin de l'été, temps sec et clair",
    'German': 'Spätsommer, trocken und klar',
    'Italian': 'Fine estate, asciutto e sereno',
    'Spanish': 'Final del verano, seco y despejado',
}

_TURTLE = {
    'English': 'Climb from Tbilisi to Turtle Lake. Brake before the hairpins and '
               'keep your speed up on the steep exits.',
    'French': 'Montez de Tbilissi au lac des Tortues. Freinez avant les épingles '
              'et gardez votre vitesse dans les montées.',
    'German': 'Von Tiflis hinauf zum Schildkrötensee. Bremse vor den Kehren und '
              'nimm Schwung in die steilen Anstiege mit.',
    'Italian': 'Sali da Tbilisi al lago delle Tartarughe. Frena prima dei tornanti '
               'e mantieni lo slancio sui tratti ripidi.',
    'Spanish': 'Sube desde Tiflis al lago de las Tortugas. Frena antes de las '
               'horquillas y mantén la velocidad en las pendientes.',
}


def _fields(raw):
    # The five CP1252 language files wrap paragraphs on different lines.
    # Only a trailing comma terminates a logical string.
    fields = []
    start = None
    for part in re.finditer(rb'(?m)^[ \t]*"([^"\r\n]*)"[ \t]*(,?)', raw):
        if start is None:
            start = part.start(1)
        if part[2]:
            fields.append((start, part.end(1)))
            start = None
    return fields


def _localize(raw, language):
    fields = _fields(raw)
    if len(fields) < 620 or b'Kumho' not in raw[slice(*fields[466])]:
        raise ValueError(f'Unsupported rally menu in {language}.txt')
    unused, notes, season, surface = _TEXT[language]
    # The engine reserves six records per rally even though only four are
    # normally populated. Count logical strings, not source-file line numbers.
    changes = {}
    for track, title, tips in ((16,'Sabaduri Forest',notes),
                               (17,'Turtle Lake Uphill',_TURTLE[language])):
        ids = [base+track for base in (470, 512, 548, 584)]
        before = [raw[slice(*fields[i])].decode('cp1252') for i in ids]
        if before != [unused, unused, '', '']:
            raise ValueError(f'Track {track} already in use in {language}.txt')
        weather = season if track==16 else _SUMMER[language]
        changes.update(zip(ids, (title, tips, weather, surface)))
    result = bytearray(raw)
    for i in sorted(changes,reverse=True):
        result[slice(*fields[i])] = changes[i].encode('cp1252')
    if len(_fields(result)) != len(fields):
        raise ValueError('Language table size changed')
    return bytes(result)


def _texture(width, height, rgba):
    """RCX A8R8G8B8, including all mip levels down to one texel."""
    levels = max(width, height).bit_length()
    output = bytearray(struct.pack('<6I', 0x0DA7ADDE, 1, width, height, 21, levels))
    for level in range(levels):
        output.extend(bytes(v for r, g, b, a in rgba for v in (b, g, r, a)))
        if level == levels - 1:
            break
        next_level = []
        for y in range(0, height, 2):
            for x in range(0, width, 2):
                i = y * width + x
                j = i + (width if height > 1 else 0)
                offset = 1 if width > 1 else 0
                quartet = rgba[i], rgba[i + offset], rgba[j], rgba[j + offset]
                next_level.append(tuple((sum(c) + 2) // 4 for c in zip(*quartet)))
        rgba = next_level
        width, height = max(1, width // 2), max(1, height // 2)
    return bytes(output)


_INK = (12, 35, 38, 255)
_IVORY = (255, 249, 226, 255)
_AMBER = (255, 180, 77, 255)
_RED = (222, 21, 43, 255)
_WHITE = (255, 255, 255, 255)

# Seven horizontal rows per glyph. Keeping the type inside the generator
# makes the cards identical on Windows systems with different installed fonts.
_FONT = {
    ' ': (0,)*7, '.': (0,0,0,0,0,6,6),
    '0': (14,17,19,21,25,17,14), '1': (4,12,4,4,4,4,14),
    '2': (14,17,1,2,4,8,31), '3': (30,1,1,14,1,1,30),
    '4': (2,6,10,18,31,2,2), '5': (31,16,16,30,1,1,30),
    '6': (6,8,16,30,17,17,14), '7': (31,1,2,4,8,8,8),
    '8': (14,17,17,14,17,17,14), '9': (14,17,17,15,1,2,12),
    'A': (14,17,17,31,17,17,17), 'B': (30,17,17,30,17,17,30),
    'C': (14,17,16,16,16,17,14), 'P': (30,17,17,30,16,16,16),
    'D': (30,17,17,17,17,17,30), 'E': (31,16,16,30,16,16,31),
    'F': (31,16,16,30,16,16,16), 'G': (14,17,16,23,17,17,14),
    'H': (17,17,17,31,17,17,17), 'I': (14,4,4,4,4,4,14),
    'K': (17,18,20,24,20,18,17), 'L': (16,16,16,16,16,16,31),
    'M': (17,27,21,21,17,17,17), 'N': (17,25,25,21,19,19,17),
    'O': (14,17,17,17,17,17,14), 'R': (30,17,17,30,20,18,17),
    'S': (15,16,16,14,1,1,30), 'T': (31,4,4,4,4,4,4),
    'U': (17,17,17,17,17,17,14), 'Y': (17,17,10,4,4,4,4),
    'a': (0,0,14,1,15,17,15), 'b': (16,16,30,17,17,17,30),
    'c': (0,0,14,16,16,16,14), 'e': (0,0,14,17,31,16,14),
    'i': (4,0,12,4,4,4,14), 'n': (0,0,30,17,17,17,17),
    'o': (0,0,14,17,17,17,14), 'p': (0,30,17,17,30,16,16),
    'r': (0,0,22,25,16,16,16), 's': (0,0,15,16,14,1,30),
    't': (8,8,30,8,8,8,6), 'u': (0,0,17,17,17,17,15),
}


def _text(pixels, width, x, y, label, colour, scale=1):
    for char in label:
        rows, size = (_FONT[char], 5) if char != '©' else (
            (124,130,313,289,289,313,130,124), 9)
        for dy, row in enumerate(rows):
            for dx in range(size):
                if row & (1 << (size-1-dx)):
                    for step in range(scale):
                        i = (y + dy*scale + step) * width + x + dx*scale
                        pixels[i:i+scale] = [colour] * scale
        x += (size+1) * scale


def _flag(width, height, span):
    """Five-cross Georgian flag with a transparent surround."""
    pixels = [_WHITE[:3]+(0,)] * (width*height)
    left, top = (width-span)//2, (height-span*2//3)//2
    for y in range(span*2//3):
        v = abs((y + .5)/span * 6 - 2)
        for x in range(span):
            u = abs((x + .5)/span * 6 - 3)
            # Four flared crosses in the white quadrants.
            a, b = sorted((abs(u - 1.7), abs(v - 1.2)))
            small = a < .104 + .27*b*b and b < .54 + .23*a*a
            colour = _RED if min(u, v) < .4 or small else _WHITE
            pixels[(top+y)*width + left+x] = colour
    return pixels


def _line(pixels, start, end, radius, colour):
    x, y = start
    u, v = end
    dx, dy = u-x, v-y
    length2 = dx*dx + dy*dy
    margin = radius + 1
    for j in range(max(0, int(min(y,v)-margin)), min(256, int(max(y,v)+margin)+1)):
        for i in range(max(0, int(min(x,u)-margin)), min(256, int(max(x,u)+margin)+1)):
            t = ((i-x)*dx + (j-y)*dy) / length2 if length2 else 0
            t = max(0, min(1, t))
            opacity = radius + .5 - math.hypot(i-x-t*dx, j-y-t*dy)
            if opacity >= 1:
                pixels[j*256+i] = colour
            elif opacity > 0:
                old = pixels[j*256+i]
                pixels[j*256+i] = tuple(round(a+(b-a)*opacity) for a,b in zip(old,colour))


def _route(points, turtle=False):
    # Fit the timed section, excluding the lead-in and run-out geometry.
    x, z = zip(*[(x, z) for x, _, z in points])
    span = max(max(x)-min(x), max(z)-min(z))
    if not math.isfinite(span) or span <= 0:
        raise ValueError('Empty route on stage map')
    cx, cz = (min(x)+max(x))/2, (min(z)+max(z))/2
    line = [(128+(u-cx)*184/span, 118+(v-cz)*184/span) for u, v in zip(x,z)]
    pixels = []
    for y in range(256):
        for x in range(256):
            # Decorative contours. Only the route itself represents map data.
            slope = math.sin(x*.022+y*.029) + math.sin(y*.049-x*.015)
            value = slope*6 + math.cos(y*.11+x*.053)*1.5
            v = round(value) + (8 if value % 3 < .23 else 0)
            a = min(255, min(x,y,255-x,255-y)*16)
            pixels.append((18+v, 63+v, 85+v, a) if turtle else (29+v, 66+v, 60+v, a))
    for radius, colour in ((3.45, _INK), (1.85, _IVORY)):
        for start, end in zip(line, line[1:]):
            _line(pixels,start,end,radius,colour)
    for point, colour in ((line[0], (42,201,129,255)), (line[-1], _WHITE)):
        for r, ink in ((11, _INK), (9, colour)):
            _line(pixels,point,point,r,ink)
    _text(pixels,256,round(line[0][0])-2,round(line[0][1])-3,'S',_INK)
    fx, fy = (round(v) for v in line[-1])
    for y in range(-6,6):
        for x in range(-6,6):
            if (x//3+y//3)%2:
                pixels[(fy+y)*256+fx+x] = _INK
    # Turtle Lake starts in the upper left. Keep the compass off its pin.
    north = 231 if turtle else 24
    _text(pixels,256,north-2,22,'N',_IVORY)
    _line(pixels,(north,33),(north,49),1,_IVORY)
    for dx in (-4,4):
        _line(pixels,(north,33),(north+dx,39),1,_IVORY)
    credit = '© OpenStreetMap contributors'
    _text(pixels,256,(252-len(credit)*6)//2,228,credit,_IVORY)
    return pixels


def _timed(points):
    if len(points) < 42:
        raise ValueError('Expected a timed road with 20 extra knots at each end')
    road = points[20:-20]
    distance = sum(math.dist(a,b) for a,b in zip(road,road[1:]))
    if not math.isfinite(distance) or distance <= 0:
        raise ValueError('Invalid route length')
    return road, distance


def build(data: Path, points, art: Path, turtle_points) -> dict[str,bytes]:
    """Generate profile-local UI replacements without changing the source game."""
    outputs = {}
    for language in _TEXT:
        name = f'{language}.txt'
        if language == 'English' or (data/name).is_file():
            outputs[name] = _localize((data/name).read_bytes(), language)
    for suffix,track,knots in (('', 'sabaduri1', points), ('2', 'turtlelk2', turtle_points)):
        road,_ = _timed(knots)
        route = _route(road, turtle=bool(suffix))
        outputs[f'FrontEnd/Tracks/{track}.tex'] = _texture(256,256,route)
        for name in (f'Tracks/RallyGeorgia{suffix}.tex',
                     f'stagegeo{suffix} 1.tex', f'stagegeo{suffix} 2.tex'):
            tex = (art/Path(name).name).read_bytes()
            width,height = (512,512) if name.startswith('Tracks/') else (1024,2048)
            levels = height.bit_length()
            size = 24+sum(4*max(1,width>>i)*max(1,height>>i) for i in range(levels))
            if len(tex)!=size or struct.unpack_from('<6I',tex)!=(0xda7adde,1,width,height,21,levels):
                raise ValueError(f'Invalid pre-race texture: {name}')
            outputs['FrontEnd/'+name] = tex
    return outputs
