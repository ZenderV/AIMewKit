"""Regression: the first sample is from v0.1.11 RoomCatList.dll at RVA 0x283e55."""

from tools.check_cpu import inspect_code


def main():
    for encoded, feature in [
        ("62f17c48110589593500", "AVX512F"),
        ("c5f877", "AVX"),
        ("c5fdfec1", "AVX2"),
        ("c4e270f2c2", "BMI1"),
        ("f3480fb8c0", "POPCNT"),
        ("660f3838c1", "SSE4_1"),
        ("62", "INVALID"),
    ]:
        counts, _ = inspect_code(bytes.fromhex(encoded))
        assert feature in counts, (encoded, feature, counts)
    assert not inspect_code(bytes.fromhex("554889e5660fefc05dc3"))[0]
    print("CPU guard regression tests passed")


if __name__ == "__main__":
    main()
