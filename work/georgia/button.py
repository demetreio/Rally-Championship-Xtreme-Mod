"""Produce straight-alpha BGRA8 buttons and the Georgia stage card for the D3D8 renderer."""
import math

if __package__:
    from .menu import _flag, _route, _text
    from .road import centreline
else:
    from menu import _flag, _route, _text
    from road import centreline


_WIDTH = 512
_HEIGHT = 128


def _mix(a, b, t):
    if t <= 0:
        return a
    if t >= 1:
        return b
    return tuple(round(u+(v-u)*t) for u, v in zip(a, b))


def _rounded(x, y, w, h, radius):
    # Signed distance from the edge of a centred, rounded rectangle.
    a = abs(x) - w/2 + radius
    b = abs(y) - h/2 + radius
    return math.hypot(max(a, 0), max(b, 0)) + min(max(a, b), 0) - radius


def _stroke(image, p, q, weight, ink):
    x, y = p
    u, v = q
    dx, dy = u-x, v-y
    length2 = dx*dx + dy*dy
    r = weight/2 + .5
    for j in range(int(min(y,v)-r), int(max(y,v)+r)+1):
        for i in range(int(min(x,u)-r), int(max(x,u)+r)+1):
            t = max(0, min(1, ((i-x)*dx + (j-y)*dy) / length2))
            coverage = r - math.hypot(i-x-t*dx, j-y-t*dy)
            if coverage > 0:
                k = j*_WIDTH + i
                image[k] = _mix(image[k], ink, coverage)


def _letter(image, x, y, size, char, ink):
    """Round-stroke lettering in a 28 by 40 unit cap box."""
    def draw(*vertices):
        for (u,v), (s,t) in zip(vertices,vertices[1:]):
            _stroke(image, (x+u*size, y+v*size), (x+s*size, y+t*size), 6*size, ink)

    def arc(cx, cy, rx, ry, start, end):
        angles = [math.radians(start+(end-start)*i/28) for i in range(29)]
        draw(*[(cx+rx*math.cos(a), cy+ry*math.sin(a)) for a in angles])

    if char == 'G':
        arc(14,20,14,20,-42,-327)
        draw((26,31),(26,21),(16,21))
    elif char == 'E':
        draw((25,0),(0,0),(0,40),(25,40))
        draw((0,19),(21,19))
    elif char == 'O':
        arc(14,20,14,20,0,360)
    elif char == 'R':
        draw((0,40),(0,0),(14,0))
        arc(14,10.5,12,10.5,-90,90)
        draw((0,21),(14,21),(27,40))
    elif char == 'I':
        draw((0,0),(0,40))
    elif char == 'A':
        draw((0,40),(14,0),(28,40))
        draw((5,27),(23,27))


def _button(active):
    # The original front end uses a silver bezel and glossy teal selection.
    top, bottom = ((9,153,167), (0,81,106)) if active else ((252,252,250), (185,193,194))
    ink = (255,255,255,255) if active else (21,52,70,255)
    pixels = []
    for y in range(_HEIGHT):
        for x in range(_WIDTH):
            d = _rounded(x-255.5, y-60.5, 499, 109, 52)
            if d >= .5:
                pixels.append((6,16,24,round(max(0, 115-10*d) * min(1,y/80))))
                continue
            edge = _mix((238,243,243), (57,68,76), y/104)
            body = _mix(top, bottom, (y-10)/101)
            gloss = max(0, 1-y/60) * (.28 if active else .42)
            body = _mix(body, (255,255,255), gloss)
            colour = _mix((20,41,51), edge, -d-.5)
            colour = _mix(colour, (33,60,67), -d-4)
            colour = _mix(colour, body, -d-6)
            # Keyboard shortcut engraved into the right side.
            key = _rounded(x-433, y-61, 58, 57, 12)
            colour = _mix(colour, ink[:3], min(.63, .5-key))
            colour = _mix(colour, body, -key-2.5)
            pixels.append(colour + (round(255*min(1,.5-d)),))
    for k, colour in enumerate(_flag(90,60,90)):
        pixels[(31+k//90)*_WIDTH+46+k%90] = colour
    for char, x in zip('GEORGIA', (161,199,235,274,312,351,365)):
        _letter(pixels,x,41,1,char,ink)
    _letter(pixels,424,48,.65,'G',ink)
    return bytes(c for r,g,b,a in pixels for c in (b,g,r,a))


def _card():
    """Opaque stage selector, authored in 360 x 440 units for a square D3D texture."""
    size = 1024
    ink = (11,30,38,255)
    white = (250,250,242,255)
    mint = (123,213,200,255)
    amber = (255,187,86,255)
    line = (49,78,84,255)
    pixels = [ink] * (size*size)
    sx, sy = size/360, size/440

    def box(x, y, w, h, top, bottom=None, radius=0):
        for j in range(round(y*sy), round((y+h)*sy)):
            v = (j+.5)/sy-y
            d = max(0, radius-v, v-h+radius)
            inset = radius-math.sqrt(max(0, radius*radius-d*d))
            a, b = round((x+inset)*sx), round((x+w-inset)*sx)
            colour = _mix(top,bottom,v/h) if bottom else top
            pixels[j*size+a:j*size+b] = [colour]*(b-a)

    def label(x, y, text, colour, scale, middle=False):
        width = (len(text)*6-1)*scale
        px = round(x*sx-width/2) if middle else round(x*sx)
        _text(pixels,size,px,round(y*sy),text,colour,scale)

    # Keep the stage number and rally separate from the untouched host menu.
    box(0,0,360,440,(144,172,174,255),(39,75,78,255))
    box(1,1,358,438,(17,48,57,255),ink)
    box(1,1,358,62,(13,111,125,255),(13,74,89,255))
    box(1,63,358,1,mint)
    flag = _flag(144,96,144)
    for j in range(84):
        offset = (32+j)*size+60
        row = (j*96//84)*144
        pixels[offset:offset+144] = flag[row:row+144]
    label(88,22,'GEORGIAN RALLY',white,7)
    box(19,77,39,26,amber,radius=4)
    label(38,81,'01',ink,6,True)
    label(70,78,'SABADURI FOREST',white,8)

    # Preserve the route's physical aspect ratio after the non-square blit.
    # Credit is moved out of the map and set at a readable size in the footer.
    points = centreline()[20:-20]
    route = _route(points)
    box(19,116,194,167,line,radius=5)
    for j in range(round(119*sy), round(280*sy)):
        v = 7+(j/sy-119)*256/188
        row = int(v)*256
        for i in range(round(22*sx), round(210*sx)):
            k = row+int((i/sx-22)*256/188)
            pixels[j*size+i] = route[k][:3]+(255,)
    distance = sum(math.dist(a,b) for a,b in zip(points,points[1:]))
    for y, title, value in ((119,'LENGTH',f'{distance/1000:.2f} KM'),(172,'SURFACE','ASPHALT')):
        label(229,y,title,mint,4)
        label(229,y+17,value,white,6)
        box(229,y+43,109,.6,line)
    label(229,225,'SEASON',mint,4)
    label(229,242,'EARLY',white,6)
    label(229,264,'AUTUMN',white,6)

    # The elevation profile follows the same knots as the race spline.
    heights = [1360-p[1] for p in points]
    low, high = min(heights), max(heights)
    box(19,294,322,37,(18,52,61,255),radius=4)
    label(29,305,f'{round(heights[0])} M',white,5)
    label(270,305,f'{round(heights[-1])} M',white,5)
    for i in range(round(98*sx),round(260*sx)):
        h = heights[round((i/sx-98)/162*(len(heights)-1))]
        y = round((323-21*(h-low)/max(1,high-low))*sy)
        for j in range(y,round(325*sy)):
            pixels[j*size+i] = amber if j<y+4 else (87,88,60,255)

    # Screen (528,448) is the original Stage 1 hit centre.
    box(40,347,135,33,(255,223,150,255),(201,121,19,255),radius=16)
    box(42,349,131,29,(255,207,120,255),(246,156,45,255),radius=14)
    label(108,353,'STAGE 1',ink,7,True)
    box(231,349,94,30,mint,radius=6)
    box(232,350,92,28,ink,radius=5)
    label(278,356,'SH 30',white,5,True)
    box(19,400,322,.6,line)
    label(180,413,'© OpenStreetMap contributors',(196,219,218,255),4,True)
    return bytes(c for r,g,b,a in pixels for c in (b,g,r,a))


def build() -> dict[str,bytes]:
    output = {f'RCX-Grass/georgia{i}.bgra': _button(i) for i in range(2)}
    output['RCX-Grass/georgia-card.bgra'] = _card()
    return output
