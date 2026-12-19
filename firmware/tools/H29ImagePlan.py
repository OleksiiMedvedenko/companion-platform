"""Pure H29 exact-image planning; no serial, device access or file writes.
The deployment adapter must pin independently reviewed app/baseline hashes,
verify target identity, collect live review evidence and require owner consent.
"""
import binascii
from enum import IntEnum
import struct

FLASH = 0x1000000
APP_START, SLOT_END = 0x510000, 0xA00000
META_START, META_END = 0xE000, 0xF000
SECTOR = 4096


class OtaState(IntEnum):
    NEW = 0
    PENDING = 1
    VALID = 2


def require(ok, message):
    if not ok:
        raise ValueError(message)


def ota_record(sequence, state):
    crc = binascii.crc32(struct.pack("<I", sequence), 0xFFFFFFFF)
    return struct.pack("<I20sII", sequence, b"\xFF" * 20, state, crc).ljust(SECTOR, b"\xFF")


class ImagePlan:
    def __init__(self, original, app):
        require(isinstance(original, bytes) and len(original) == FLASH, "Unexpected H1 snapshot length")
        require(isinstance(app, bytes) and 0 < len(app) <= SLOT_END-APP_START and app[0] == 0xE9,
                "Unexpected app header/length")
        require(original[0xD000:META_END] == ota_record(1, OtaState.VALID) + ota_record(2, OtaState.VALID),
                "Expected reviewed H1 two-VALID-record metadata")
        self.original = original
        self.app_end = APP_START + ((len(app) + SECTOR - 1) // SECTOR) * SECTOR
        self.app_sectors = app.ljust(self.app_end-APP_START, b"\xFF")

    def image(self, state):
        require(isinstance(state, OtaState), "Invalid image state")
        expected = bytearray(self.original)
        expected[APP_START:self.app_end] = self.app_sectors
        expected[META_START:META_END] = ota_record(2, state)
        return bytes(expected)

    def accept(self, live):
        # Do not accept NEW, already VALID, ABORTED, changed app/padding, or
        # any changed protected byte. No automatic retry or fallback acceptance.
        require(live == self.image(OtaState.PENDING), "Live flash is not the exact reviewed PENDING image")
        expected = self.image(OtaState.VALID)
        return expected[META_START:META_END], expected

    def restore(self, live):
        require(len(live) == FLASH, "Unexpected live flash length")
        for start, end in ((0, META_START), (META_END, APP_START), (self.app_end, FLASH)):
            require(live[start:end] == self.original[start:end], "Protected bytes differ; STOP without writes")
        return self.original[APP_START:self.app_end], self.original[META_START:META_END], self.original
