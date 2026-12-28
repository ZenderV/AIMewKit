import struct
from .state import require

def string_at(raw, offset, width=1):
    require(0 <= offset <= len(raw)-8, "存档字符串长度截断")
    size, = struct.unpack_from("<Q", raw, offset)
    first = offset+8
    end = first+size*width
    require(end <= len(raw), "存档字符串截断")
    return raw[first:end].decode("utf-16-le" if width == 2 else "utf8"), end


def names(raw, pos):
    require(0<=pos<=len(raw)-8, "存档列表头截断")
    count, = struct.unpack_from("<Q", raw, pos)
    require(count <= 2048, "存档列表长度异常")
    pos += 8
    result = []
    for _ in range(count):
        name, pos = string_at(raw, pos)
        result.append(name)
    return result, pos
