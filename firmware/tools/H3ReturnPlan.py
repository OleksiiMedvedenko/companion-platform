"""Pure plan for returning an H3 trial image to the accepted H2.13 VALID image.
No serial, device access or file writes. Reference identity is pinned by the caller.
"""
from dataclasses import dataclass
from functools import reduce
import hashlib
from operator import xor
import struct

from H29ImagePlan import APP_START, FLASH, META_END, META_START, OtaState, SLOT_END, ota_record, require

STOP, RESTORE, CHOICE = "stop", "restore", "choice"
REGIONS = (
    ("bootloader", 0x0, 0x8000, STOP),
    ("partition-table", 0x8000, 0x9000, STOP),
    ("nvs", 0x9000, 0xD000, CHOICE),
    ("otadata-first", 0xD000, META_START, STOP),  # selects OTA0; no reviewed path changes it
    ("otadata-second", META_START, META_END, RESTORE),
    ("phy-init", META_END, 0x10000, STOP),
    ("gap-before-ota0", 0x10000, 0x20000, STOP),
    ("ota0", 0x20000, APP_START, STOP),
    ("ota1", APP_START, SLOT_END, RESTORE),
    ("assets", SLOT_END, 0xE00000, CHOICE),
    ("coredump", 0xE00000, 0xE10000, CHOICE),
    ("gap-after-coredump", 0xE10000, FLASH, STOP),
)
EXTENT = {name: (start, end) for name, start, end, _ in REGIONS}
OPTIONAL = tuple(name for name, _, _, policy in REGIONS if policy == CHOICE)
# App first, metadata last. Optional regions are used only by factory firmware.
ORDER = ("ota1", *OPTIONAL, "otadata-second")


@dataclass(frozen=True)
class Write:
    region: str
    start: int
    data: bytes


@dataclass(frozen=True)
class Plan:
    kind: str  # nothing | restorable | choice | stop
    changed: tuple
    undecided: tuple
    writes: tuple
    expected: bytes | None


def image_ok(slot):
    """ESP image check: header, segments, XOR checksum and appended SHA256."""
    if len(slot) < 24 or slot[0] != 0xE9 or not 0 < slot[1] <= 16 or slot[23] != 1:
        return False
    offset, checksum = 24, 0xEF
    for _ in range(slot[1]):
        if offset + 8 > len(slot):
            return False
        size = struct.unpack_from("<I", slot, offset + 4)[0]
        offset += 8
        if offset + size > len(slot):
            return False
        checksum = reduce(xor, slot[offset:offset + size], checksum)
        offset += size
    end = (offset // 16 + 1) * 16
    return (end + 32 <= len(slot) and slot[end - 1] == checksum and
            hashlib.sha256(slot[:end]).digest() == bytes(slot[end:end + 32]))


def boots(image):
    """Model of the ESP-IDF rollback bootloader on the next reset. Not device evidence."""
    best = (0, 0)
    for start in (0xD000, META_START):
        sequence, state, crc = struct.unpack_from("<I20xII", image, start)
        # PENDING at reset becomes ABORTED; the CRC covers only the sequence.
        if (sequence not in (0, 0xFFFFFFFF) and state not in (1, 3, 4) and
                crc == struct.unpack_from("<I", ota_record(sequence, OtaState.NEW), 28)[0]):
            best = max(best, (sequence, state))
    choice = (best[0] - 1) % 2 if best[0] else 0
    if choice == 1 and image_ok(image[slice(*EXTENT["ota1"])]):
        return "ota1"
    return "ota0"


class ReturnPlan:
    def __init__(self, reference):
        require(isinstance(reference, bytes) and len(reference) == FLASH, "Unexpected reference length")
        require(reference[0xD000:META_END] == ota_record(1, OtaState.VALID) + ota_record(2, OtaState.VALID),
                "Reference is not a two-VALID-record image")
        require(image_ok(reference[APP_START:SLOT_END]), "Reference OTA1 app is not a complete image")
        self.reference = reference

    def changed(self, live):
        require(isinstance(live, bytes) and len(live) == FLASH, "Unexpected live flash length")
        return tuple(name for name, start, end, _ in REGIONS if live[start:end] != self.reference[start:end])

    def plan(self, live, restore=(), keep=()):
        """restore/keep: the separate explicit choice for each changed optional region."""
        restore, keep = tuple(restore), tuple(keep)
        changed = self.changed(live)
        policy = {name: kind for name, _, _, kind in REGIONS}
        if any(policy[name] == STOP for name in changed):
            return Plan("stop", changed, (), (), None)
        chosen = restore + keep
        optional = {name for name in changed if policy[name] == CHOICE}
        require(len(set(chosen)) == len(chosen) and set(chosen) <= optional,
                "A choice must name one changed optional region, once")
        undecided = tuple(name for name in OPTIONAL if name in optional - set(chosen))
        if undecided:
            return Plan("choice", changed, undecided, (), None)
        expected, writes = bytearray(live), []
        for name in ORDER:
            if name in changed and name not in keep:
                start, end = EXTENT[name]
                expected[start:end] = self.reference[start:end]
                writes.append(Write(name, start, self.reference[start:end]))
        return Plan("restorable" if writes else "nothing", changed, (), tuple(writes), bytes(expected))
