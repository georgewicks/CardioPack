#!/usr/bin/env python3
"""Capture CH1 and CH2 traces from a Rigol DS1000-series oscilloscope."""

import argparse
import csv
import json
import os
import sys
import time
from pathlib import Path


def ieee4882_payload(raw: bytes) -> bytes:
    raw = raw.strip()
    if raw.startswith(b"#"):
        digits = int(chr(raw[1]))
        length = int(raw[2:2 + digits])
        return raw[2 + digits:2 + digits + length]
    return raw


def query(dev, command: str) -> bytes:
    dev.write(command.rstrip("\n") + "\n")
    dev.flush()
    time.sleep(0.05)
    return dev.readline()


def parse_preamble(text: str) -> dict:
    values = [float(value) for value in text.strip().strip('"').split(",")]
    if len(values) < 9:
        raise RuntimeError("Unexpected waveform preamble: " + text)
    return {
        "format": int(values[0]),
        "type": int(values[1]),
        "points": int(values[2]),
        "count": int(values[3]),
        "xincrement": values[4],
        "xorigin": values[5],
        "xreference": values[6],
        "yincrement": values[7],
        "yorigin": values[8],
        "yreference": values[9] if len(values) > 9 else 0.0,
    }


def capture_device(device_path: str, output_dir: Path) -> None:
    with open(device_path, "rb+", buffering=0) as dev:
        identity = query(dev, "*IDN?")
        dev.write(b":STOP\n")
        dev.flush()
        dev.write(b":WAVeform:MODE RAW\n")
        dev.write(b":WAVeform:FORMat BYTE\n")
        dev.flush()

        channels = {}
        preambles = {}
        for channel in ("CHAN1", "CHAN2"):
            dev.write(f":WAVeform:SOURce {channel}\n".encode())
            dev.flush()
            preamble = query(dev, ":WAVeform:PREamble?")
            preamble_text = preamble.decode("ascii", "replace")
            metadata = parse_preamble(preamble_text)
            preambles[channel] = metadata

            dev.write(b":WAVeform:DATA?\n")
            dev.flush()
            time.sleep(0.25)
            data = dev.readline()
            channels[channel] = ieee4882_payload(data)

        output_dir.mkdir(parents=True, exist_ok=True)
        stamp = time.strftime("%Y-%m-%d-%H%M%S")
        metadata_path = output_dir / f"rigol-{stamp}-metadata.json"
        csv_path = output_dir / f"rigol-{stamp}-trace.csv"

        metadata_path.write_text(json.dumps({
            "identity": identity.decode("ascii", "replace").strip(),
            "channels": preambles,
        }, indent=2) + "\n")

        with csv_path.open("w", newline="") as csv_file:
            writer = csv.writer(csv_file)
            writer.writerow(["time_s", "ch1_V", "ch2_V"])
            points = max(len(channels["CHAN1"]), len(channels["CHAN2"]))
            ch1_meta = preambles["CHAN1"]
            ch2_meta = preambles["CHAN2"]
            for index in range(points):
                time_s = ch1_meta["xorigin"] + index * ch1_meta["xincrement"]
                ch1 = None
                ch2 = None
                if index < len(channels["CHAN1"]):
                    ch1 = (channels["CHAN1"][index] - ch1_meta["yreference"]) * ch1_meta["yincrement"] + ch1_meta["yorigin"]
                if index < len(channels["CHAN2"]):
                    ch2 = (channels["CHAN2"][index] - ch2_meta["yreference"]) * ch2_meta["yincrement"] + ch2_meta["yorigin"]
                writer.writerow([f"{time_s:.10g}",
                                 "" if ch1 is None else f"{ch1:.6g}",
                                 "" if ch2 is None else f"{ch2:.6g}"])

        print(f"Captured {points} samples")
        print(f"CSV: {csv_path}")
        print(f"Metadata: {metadata_path}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("-d", "--device", default="/dev/usbtmc0")
    parser.add_argument("-o", "--output", default="docs/DebugCLI/captures")
    args = parser.parse_args()

    if not os.path.exists(args.device):
        print(f"USBTMC device not found: {args.device}", file=sys.stderr)
        print("Check lsusb, the USB cable, and /dev/usbtmc*", file=sys.stderr)
        return 1

    capture_device(args.device, Path(args.output))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
