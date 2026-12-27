"""Pure plan for an H3 trial in OTA0 beside the untouched, accepted H2.13 in OTA1.
No serial, device access or file writes. Image identities are pinned by the caller.
"""
from H29ImagePlan import APP_START, FLASH, META_END, META_START, SECTOR, OtaState, ota_record, require
from H3ReturnPlan import image_ok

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
        self.app = app.ljust((len(app) + SECTOR - 1) // SECTOR * SECTOR, b"\xFF")

    def writes(self):
        """App first, record last. Any interruption before the record is complete starts H2.13."""
        return ((SLOT_START, self.app), (RECORD_START, trial_record(OtaState.NEW)))

    def image(self, state):
        expected = bytearray(self.reference)
        for start, data in ((SLOT_START, self.app), (RECORD_START, trial_record(state))):
            expected[start:start + len(data)] = data
        return bytes(expected)

    def preflight(self, live):
        require(isinstance(live, bytes) and len(live) == FLASH, "Unexpected live flash length")
        require(live == self.reference, "Live flash is not the exact accepted H2.13 image; STOP without writes")
