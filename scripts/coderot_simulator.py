import argparse
import os
import random
import shutil
from pathlib import Path


def corrupt_bytes(
        data: bytearray,
        percent: float,
        mode: str = "BW",
        replacement_byte: int | None = None,
        seed: int | None = None,
) -> tuple[bytearray, int]:
    """
    Corrupts `percent` (0-100) of the bytes in `data` in place.

    Modes:
      - BW (Byte Write): writes a random byte (0x00..0xFF) to each chosen offset.
      - BR (Byte Replace): replaces each chosen byte with a specified byte
        (or a distinct random byte if none is specified).
    """
    if not data or percent <= 0:
        return data, 0

    rng = random.Random(seed)
    total_bytes = len(data)
    num_to_corrupt = max(1, round((percent / 100.0) * total_bytes))
    num_to_corrupt = min(num_to_corrupt, total_bytes)

    indices = rng.sample(range(total_bytes), num_to_corrupt)
    mode = mode.upper()

    if mode == "BW":
        for idx in indices:
            data[idx] = rng.randint(0, 255)
    elif mode == "BR":
        for idx in indices:
            if replacement_byte is not None:
                data[idx] = replacement_byte & 0xFF
            else:
                # Pick a different byte value so the byte is guaranteed to change
                new_val = rng.randint(0, 254)
                if new_val >= data[idx]:
                    new_val += 1
                data[idx] = new_val
    else:
        raise ValueError(f"Unsupported corruption mode: {mode}. Use 'BW' or 'BR'.")

    return data, num_to_corrupt


def corrupt_file(
        input_path: Path,
        output_path: Path,
        percent: float = 5.0,
        mode: str = "BW",
        replacement_byte: int | None = None,
        seed: int | None = None,
        keep_backup: bool = True,
) -> int:
    if not input_path.is_file():
        raise FileNotFoundError(f"Input file not found: {input_path}")

    if keep_backup and output_path.resolve() == input_path.resolve():
        backup_path = input_path.with_suffix(input_path.suffix + ".bak")
        shutil.copy2(input_path, backup_path)

    raw = bytearray(input_path.read_bytes())
    corrupted, modified_count = corrupt_bytes(
        data=raw,
        percent=percent,
        mode=mode,
        replacement_byte=replacement_byte,
        seed=seed,
    )

    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_bytes(corrupted)
    return modified_count


def parse_byte_value(val: str) -> int:
    return int(val, 0)  # Supports decimal (65) or hex (0x00, 0xFF)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Corrupt a file by a given percentage using BW (Byte Write) or BR (Byte Replace)."
    )
    parser.add_argument("input_file", type=Path, help="Path to the source file")
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=None,
        help="Output file path (defaults to <input>_corrupted<ext>)",
    )
    parser.add_argument(
        "-p",
        "--percent",
        type=float,
        default=5.0,
        help="Corruption percentage from 0 to 100 (default: 5.0)",
    )
    parser.add_argument(
        "-m",
        "--mode",
        choices=["BW", "BR", "bw", "br"],
        default="BW",
        help="Corruption mode: BW (Byte Write) or BR (Byte Replace) (default: BW)",
    )
    parser.add_argument(
        "-r",
        "--replace-with",
        type=parse_byte_value,
        default=None,
        help="Fixed byte for BR mode (e.g., 0x00, 0xFF, or 0..255). Omit for random distinct byte.",
    )
    parser.add_argument(
        "-s",
        "--seed",
        type=int,
        default=None,
        help="Optional random seed for reproducible corruption",
    )
    parser.add_argument(
        "--in-place",
        action="store_true",
        help="Overwrite the input file directly (creates a .bak copy unless --no-backup is set)",
    )
    parser.add_argument(
        "--no-backup",
        action="store_true",
        help="Skip creating a .bak file when using --in-place",
    )

    args = parser.parse_args()

    if not (0.0 <= args.percent <= 100.0):
        parser.error("--percent must be between 0 and 100")

    if args.in_place:
        out_path = args.input_file
    elif args.output is not None:
        out_path = args.output
    else:
        out_path = args.input_file.with_name(
            f"{args.input_file.stem}{args.input_file.suffix}"
        )

    modified = corrupt_file(
        input_path=args.input_file,
        output_path=out_path,
        percent=args.percent,
        mode=args.mode,
        replacement_byte=args.replace_with,
        seed=args.seed,
        keep_backup=not args.no_backup,
    )

    total = os.path.getsize(out_path)
    print(
        f"Mode={args.mode.upper()} | Modified {modified}/{total} bytes "
        f"({args.percent}% target) -> {out_path}"
    )


if __name__ == "__main__":
    main()
