"""Generate only a staged house sidebar for an unpacked update. No game writes."""
from pathlib import Path
import hashlib, json, struct, sys, zlib

def original(game):
    with (game/'resources.gpak').open('rb') as stream:
        def number(fmt):
            return struct.unpack(fmt,stream.read(struct.calcsize(fmt)))[0]
        count=number('<I')
        if count!=20015:raise ValueError('Unexpected game archive')
        offset=0
        selected=[]
        for _ in range(count):
            key=stream.read(number('<H'))
            size=number('<I')
            if key==b'swfs/house.swf':selected.append((offset,size))
            offset+=size
        pos=stream.tell()
        if pos+offset!=stream.seek(0,2):raise ValueError('Truncated archive')
        (start,length),=selected
        stream.seek(pos+start)
        raw=stream.read(length)
    return b'FWS'+raw[3:8]+zlib.decompress(raw[8:]) if raw[:3]==b'CWS' else raw
