"""Build the local sidebar from the player's installed archive. No GPAK writes."""
from pathlib import Path
import hashlib, struct, sys, zlib

BASE='2bd717f7e30b4251fceed6661f06f277cdf907dd88362d96e620b1b22d39649f'
OLD='09a02b3ab61b163ef4b095afa34afcdc0b15972d76136ff2d8a1dda3e6bac49b'
NEW='1aec9ff9b1a7a2e92e452a68dec4d37d58ad40ed46b1709fadd11fa9902a8aa1'

def delta(base,patched):
    # Store only the new button and changed fields, in original byte coordinates.
    assert hashlib.sha256(base).hexdigest()==BASE and hashlib.sha256(patched).hexdigest()==NEW
    i=j=0
    parts=[]
    while j<len(patched):
        while j+65536<=len(patched) and base[i:i+65536]==patched[j:j+65536]:
            i+=65536
            j+=65536
        while j<len(patched) and base[i]==patched[j]:
            i+=1
            j+=1
        if j==len(patched):break
        for pos in range(j,min(j+2000,len(patched))):
            end=base.find(patched[pos:pos+64],i,i+4096)
            if end>=0:break
        else:raise ValueError('unrecognized change in game asset')
        parts.append([i,end-i,patched[j:pos].hex()])
        i,j=end,pos
    if len(parts)!=13 or sum(len(x[2]) for x in parts)!=2058:raise ValueError('unexpected patch size')
    return parts
