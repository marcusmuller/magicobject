from pathlib import Path
import re
import struct
import zlib

root = Path(__file__).resolve().parent.parent
assets = root / "assets"
icons = assets / "icones"
icons.mkdir(exist_ok=True)
for name, rgb, path in re.findall(r'ICON\((\w+),\s*0x([0-9A-F]+), "([^"]+)"\)', (root / "src/Icons.inc").read_text()):
    (icons / f"{name}.svg").write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">'
        f'<path d="{path}" fill="#{rgb}" fill-opacity=".09" stroke="#{rgb}" '
        'stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"/></svg>\n', encoding="utf-8")

faces = (
    (((4,7), (12,3), (20,7), (12,11)), (201,191,255)),
    (((4,7), (12,11), (12,21), (4,17)), (144,119,249)),
    (((12,11), (20,7), (20,17), (12,21)), (76,223,199))
)
(assets / "MagicObejct.svg").write_text(
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><defs>'
    '<linearGradient id="tile" x2="1" y2="1"><stop stop-color="#5741c2"/><stop offset="1" stop-color="#211c48"/>'
    '</linearGradient></defs><rect width="24" height="24" rx="5" fill="url(#tile)"/>'
    + ''.join(f'<polygon points="{" ".join(f"{x},{y}" for x,y in poly)}" fill="rgb{color}"/>'
              for poly,color in faces) + '</svg>\n', encoding="utf-8")

def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

def pixel(x, y):
    if (x-min(19,max(5,x)))**2 + (y-min(19,max(5,y)))**2 > 25:
        return 0,0,0,0
    for polygon, color in faces:
        edges = zip(polygon, polygon[1:] + polygon[:1])
        if all((b[0]-a[0])*(y-a[1]) >= (b[1]-a[1])*(x-a[0]) for a,b in edges):
            return (*color,255)
    blend = (x+y)/48
    return (*(round(a+(b-a)*blend) for a,b in zip((87,65,194),(33,28,72))),255)

def png(size):
    raw = bytearray()
    offsets = (.25,.75)
    for y in range(size):
        raw.append(0)
        for x in range(size):
            samples = [pixel((x+i)*24/size,(y+j)*24/size) for i in offsets for j in offsets]
            opaque = [value for value in samples if value[3]]
            if opaque:
                raw.extend(sum(value[c] for value in opaque)//len(opaque) for c in range(3))
                raw.append(len(opaque)*255//4)
            else:
                raw.extend((0,0,0,0))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',struct.pack('>IIBBBBB',size,size,8,6,0,0,0))
            + chunk(b'IDAT',zlib.compress(raw,9)) + chunk(b'IEND',b''))

sizes = (16,24,32,48,64,128,256)
directory = bytearray(struct.pack("<HHH", 0,1,len(sizes)))
images = bytearray()
for size in sizes:
    image = png(size)
    directory.extend(struct.pack("<BBBBHHII",size%256,size%256,0,0,1,32,len(image),
                                 6+16*len(sizes)+len(images)))
    images.extend(image)
(assets / "MagicObejct.ico").write_bytes(directory+images)
