"""Pure plan for an H3 trial in OTA0 beside the untouched, accepted H2.13 in OTA1.
No serial, device access or file writes. Image identities are pinned by the caller.
"""
from H29ImagePlan import APP_START, FLASH, META_END, META_START, OtaState, ota_record, require
from H3ReturnPlan import EXTENT, OPTIONAL, REGIONS, Write, image_ok

SLOT_START, SLOT_SIZE = 0x20000, APP_START - 0x20000
RECORD_START = 0xD000  # first metadata sector; the second one keeps selecting H2.13
SEQUENCE = 3
ABORTED = 4


def trial_record(state):
    record = bytearray(ota_record(SEQUENCE, OtaState.VALID))
    record[24:28] = int(state).to_bytes(4, "little")
    return bytes(record)


class TrialPlan:
    def __init__(self, reference, app):
        require(isinstance(reference, bytes) and len(reference) == FLASH, "Unexpected reference length")
        require(reference[RECORD_START:META_END] == ota_record(1, OtaState.VALID) + ota_record(2, OtaState.VALID),
                "Reference is not a two-VALID-record image")
        require(image_ok(reference[APP_START:APP_START + SLOT_SIZE]), "Fallback app is not a complete image")
        require(isinstance(app, bytes) and 0 < len(app) <= SLOT_SIZE and image_ok(app), "H3 app is not a complete image")
        self.reference = reference
        self.app = app.ljust(SLOT_SIZE, b"\xFF")  # whole slot, so earlier content does not matter

    def writes(self):
        """App first, record last. Any interruption before the record is complete starts H2.13."""
        return (Write("ota0", SLOT_START, self.app), Write("otadata-first", RECORD_START, trial_record(OtaState.NEW)))

    def image(self, state):
        expected = bytearray(self.reference)
        for start, data in ((SLOT_START, self.app), (RECORD_START, trial_record(state))):
            expected[start:start + len(data)] = data
        return bytes(expected)

    def changed(self, live):
        require(isinstance(live, bytes) and len(live) == FLASH, "Unexpected live flash length")
        return tuple(name for name, start, end, _ in REGIONS if live[start:end] != self.reference[start:end])

    def preflight(self, live):
        """H2.13 must be selected and exact. OTA0 is unused then, so its content is free."""
        require(set(self.changed(live)) <= {"ota0"}, "Live flash is not the exact accepted H2.13 image; STOP without writes")

    def accept(self, live):
        require(live == self.image(OtaState.PENDING), "Live flash is not the exact PENDING trial; STOP without writes")
        return (Write("otadata-first", RECORD_START, trial_record(OtaState.VALID)),), self.image(OtaState.VALID)

    def restore(self, live, factory=False):
        """Record first: from then on H2.13 is selected, whatever the OTA0 slot holds.
        NVS, assets and core dump changes are left alone, because H2.13 does not use them.
        """
        changed = self.changed(live)
        require(set(changed) <= {"ota0", "otadata-first", *OPTIONAL}, "A protected region differs; STOP without writes")
        # H2.13 also needs a complete image in the other slot, or it stays dark.
        names = ["otadata-first"]
        if "ota0" in changed and (factory or not image_ok(live[slice(*EXTENT["ota0"])])):
            names.append("ota0")
        expected, writes = bytearray(live), []
        for name in names:
            start, end = EXTENT[name]
            if name in changed:
                expected[start:end] = self.reference[start:end]
                writes.append(Write(name, start, self.reference[start:end]))
        return tuple(writes), bytes(expected)
