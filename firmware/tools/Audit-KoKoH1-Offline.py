"""Audit the first H1 stage using existing local files only. No USB, writes or reset."""
import argparse
import binascii
import hashlib
from pathlib import Path
import struct
import sys
import unittest

FLASH = 0x1000000
OTA1 = 0x510000
APP_SIZE = 478496
APP_SHA = 'a34fa8f1b77ea2cec00cbea55e0dc84c02a52900c1ff43578a8e690cbc799399'
BASE_SHA = '21e19e87280415bdccb0472f071c599fb8b105042f8b0c4afce2326494687016'
REGIONS = (
    ('bootloader/table', 0, 0x9000), ('NVS/calibration', 0x9000, 0xD000),
    ('OTA metadata', 0xD000, 0xF000), ('PHY', 0xF000, 0x10000),
    ('reserved before OTA0', 0x10000, 0x20000), ('factory OTA0', 0x20000, OTA1),
    ('KoKo OTA1', OTA1, 0xA00000), ('assets', 0xA00000, 0xE00000),
    ('coredump', 0xE00000, 0xE10000), ('reserved tail', 0xE10000, FLASH),
)
STATES = {0: 'NEW', 1: 'PENDING_VERIFY', 2: 'VALID', 3: 'INVALID', 4: 'ABORTED', 0xFFFFFFFF: 'UNDEFINED'}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def crc(seq):
    return binascii.crc32(struct.pack('<I', seq), 0xFFFFFFFF)


def records(meta):
    require(len(meta) == 8192, 'OTA metadata must be exactly 8192 bytes')
    result = []
    for offset in (0, 4096):
        sector = meta[offset:offset+4096]
        if sector == b'\xff' * 4096:
            result.append(None)
            continue
        seq = struct.unpack_from('<I', sector)[0]
        state, stored_crc = struct.unpack_from('<II', sector, 24)
        require(seq not in (0, 0xFFFFFFFF) and stored_crc == crc(seq), 'Invalid OTA record sequence/CRC')
        require(state in STATES, 'Unknown OTA state')
        result.append((seq, state))
    return result


def verify_stage(before, after, app, base_sha=BASE_SHA, app_sha=APP_SHA):
    require(len(before) == len(after) == FLASH, 'Invalid flash snapshot length')
    require(sha(before) == base_sha, 'Unexpected reviewed baseline hash')
    require(len(app) == APP_SIZE and sha(app) == app_sha, 'Unexpected reviewed app length/hash')
    require(records(before[0xD000:0xF000]) == [(1, 2), None], 'Unexpected original OTA selection')
    require(before[OTA1:0xA00000] == b'\xff' * (0xA00000-OTA1), 'Original OTA1 not erased')
    require(after == before[:OTA1] + app + before[OTA1+len(app):], 'Staged snapshot differs from expected image-only change')


def changed_regions(staged, current):
    require(len(staged) == len(current) == FLASH, 'Invalid flash snapshot length')
    return [(name, lo, hi) for name, lo, hi in REGIONS if staged[lo:hi] != current[lo:hi]]


def describe(meta):
    for i, record in enumerate(records(meta), 1):
        if record is None:
            print(f'OTA record {i}: erased')
        else:
            seq, state = record
            print(f'OTA record {i}: seq={seq} state={state} ({STATES[state]}); CRC OK')
    if records(meta) == [(1, 2), (2, 4)]:
        print('Recorded state matches observed first-boot rollback (OTA0 VALID, OTA1 ABORTED).')
    else:
        print('Different metadata state; review before any selection or boot.')


def read_exact(path, size):
    require(path.is_file() and path.stat().st_size == size, f'Missing or wrong-sized input: {path.name}')
    data = path.read_bytes()
    require(len(data) == size, f'Input length changed: {path.name}')
    return data


class SyntheticTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        b = bytearray(b'\xff' * FLASH)
        struct.pack_into('<I', b, 0xD000, 1)
        struct.pack_into('<II', b, 0xD018, 2, crc(1))
        cls.before = bytes(b)
        cls.app = b'\xe9' + b'\x11' * (APP_SIZE-1)
        cls.after = cls.before[:OTA1] + cls.app + cls.before[OTA1+APP_SIZE:]
        cls.meta = bytearray(cls.before[0xD000:0xF000])
        struct.pack_into('<I', cls.meta, 4096, 2)
        struct.pack_into('<II', cls.meta, 4096+24, 4, crc(2))

    def verify(self, before, after, app):
        verify_stage(before, after, app, sha(self.before), sha(self.app))

    def test_exact_stage(self):
        self.verify(self.before, self.after, self.app)

    def test_modified_stage(self):
        for offset in (0x9000, 0xD000, OTA1, 0xE10000):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                b = bytearray(self.after)
                b[offset] ^= 1
                self.verify(self.before, bytes(b), self.app)

    def test_wrong_hash(self):
        with self.assertRaises(ValueError):
            self.verify(self.before, self.after, b'\xff' * APP_SIZE)

    def test_wrong_length(self):
        with self.assertRaises(ValueError):
            self.verify(self.before, self.after[:-1], self.app)

    def test_rollback_records(self):
        self.assertEqual(records(self.meta), [(1, 2), (2, 4)])

    def test_invalid_crc(self):
        meta = bytearray(self.meta)
        meta[4096+28] ^= 1
        with self.assertRaises(ValueError):
            records(meta)

    def test_unknown_state(self):
        meta = bytearray(self.meta)
        struct.pack_into('<I', meta, 4096+24, 17)
        with self.assertRaises(ValueError):
            records(meta)

    def test_region_coverage(self):
        self.assertEqual(REGIONS[0][1], 0)
        self.assertEqual(REGIONS[-1][2], FLASH)
        for left, right in zip(REGIONS, REGIONS[1:]):
            self.assertEqual(left[2], right[1])
        b = bytearray(self.after)
        for _, lo, _ in REGIONS:
            b[lo] ^= 1
        self.assertEqual(changed_regions(self.after, bytes(b)), list(REGIONS))

    def test_metadata_only_difference(self):
        current = self.after[:0xD000] + bytes(self.meta) + self.after[0xF000:]
        self.assertEqual([x[0] for x in changed_regions(self.after, current)], ['OTA metadata'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--stage-dir', type=Path)
    parser.add_argument('--metadata', type=Path, help='Existing 8192-byte metadata readback')
    parser.add_argument('--post-boot', type=Path, help='Existing full 16 MiB post-boot readback (optional)')
    args = parser.parse_args()
    if args.self_test:
        suite = unittest.defaultTestLoader.loadTestsFromTestCase(SyntheticTests)
        return 0 if unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful() else 1
    if args.stage_dir is None:
        parser.error('--stage-dir is required unless using --self-test')
    print('OFFLINE ONLY — NO USB / NO FLASH / NO DEVICE RESET')
    before = read_exact(args.stage_dir / 'before-stage.bin', FLASH)
    staged = read_exact(args.stage_dir / 'after-stage.bin', FLASH)
    app = read_exact(args.stage_dir / 'reviewed-app.bin', APP_SIZE)
    verify_stage(before, staged, app)
    print('STAGE EVIDENCE PASS: reviewed hashes and image-only change verified.')
    if args.metadata:
        describe(read_exact(args.metadata, 8192))
    if not args.post_boot:
        print('POST-BOOT FULL FLASH AUDIT NOT PERFORMED: no full post-boot snapshot supplied.')
        return 0
    current = read_exact(args.post_boot, FLASH)
    describe(current[0xD000:0xF000])
    changes = {name for name, _, _ in changed_regions(staged, current)}
    for name, _, _ in REGIONS:
        print(f'{name}: {"CHANGED" if name in changes else "unchanged"}')
    unexpected = changes - {'OTA metadata', 'coredump'}
    if unexpected:
        print('REVIEW REQUIRED: non-metadata/non-coredump differences. Attribution is not possible from these snapshots alone.')
        return 2
    print('Snapshot comparison complete; no differences outside OTA metadata/coredump. Not deployment approval.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError) as exc:
        print(f'STOP: {exc}', file=sys.stderr)
        sys.exit(1)
