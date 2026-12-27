"""Package an ICO as Win32 resources without requiring the Windows SDK."""
from struct import pack, unpack_from


def resource(kind, number, data, flags=0):
    header = pack('<IIHHHHIHHII', len(data), 32, 0xffff, kind, 0xffff, number,
                  0, flags, 0, 0, 0)
    return header + data + bytes(-len(data) % 4)


def compile_icon(source, target):
    ico = source.read_bytes()
    reserved, kind, count = unpack_from('<HHH', ico)
    if reserved or kind != 1 or not count:
        raise ValueError('Expected a Windows icon')
    group = bytearray(ico[:6])
    with target.open('wb') as out:
        out.write(resource(0, 0, b''))  # Required null header.
        for i in range(count):
            entry = 6 + i * 16
            size, offset = unpack_from('<II', ico, entry + 8)
            if not size or offset < 6 + 16 * count or offset + size > len(ico):
                raise ValueError('Invalid icon offset or size')
            # A group entry references an RT_ICON ID instead of a file offset.
            group.extend(ico[entry:entry + 12] + pack('<H', i + 1))
            out.write(resource(3, i + 1, ico[offset:offset + size], 0x1010))
        out.write(resource(14, 101, group, 0x1030))
