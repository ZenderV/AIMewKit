"""Verify the exact supported inputs before generating the player overlay."""
from hashlib import file_digest, sha256
from struct import unpack_from

from distribution.compat.build_27561992 import GAME_HASH
from tools.prepare_sim import PACK_HASH, prepare
from sim.home.core.catalog import BASE


class Game:
    def __init__(self, game):
        self.image = (game / "Mewgenics.exe").read_bytes()
        if sha256(self.image).hexdigest() != GAME_HASH:
            raise ValueError("Expected Mewgenics.exe Steam Build 27561992")
        # Only the pinned image is accepted. Read guards from its file-backed sections.
        pe, = unpack_from("<I", self.image, 60)
        count, = unpack_from("<H", self.image, pe + 6)
        size, = unpack_from("<H", self.image, pe + 20)
        self.sections = [unpack_from("<III", self.image, pe + 24 + size + 40*i + 12)
                         for i in range(count)]
        # prepare() verifies the archive on first extraction and the catalog on reuse.
        if (BASE / "catalog").exists():
            with (game / "resources.gpak").open("rb") as stream:
                if file_digest(stream, "sha256").hexdigest() != PACK_HASH:
                    raise ValueError("Expected resources.gpak Steam Build 27561992")
        prepare(game)

    def read(self, address, length):
        for start, size, offset in self.sections:
            pos = address - start
            if 0 <= pos <= size - length:
                return self.image[offset+pos:offset+pos+length]
        raise ValueError("Address outside pinned image")
