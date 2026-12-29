#!/usr/bin/env python3
"""Read registered Linux SPD EEPROM/hwmon files only; never scan or write SMBus.
No modprobe, root escalation, raw I2C access, or arbitrary /dev/mem operation.
"""
import argparse
import json
import pathlib
import re
import sys

SUPPORTED = {"ee1004", "spd5118", "eeprom", "at24"}
def read_text(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ""
def backend(device):
    for parent in (device.resolve(), *device.resolve().parents):
        vendor = read_text(parent / "vendor").lower()
        if vendor == "0x8086":
            return "intel"
        if vendor in {"0x1022", "0x1002"}:
            return "amd"
    return "unknown"

def collect(root, out):
    results = []
    for device in sorted((root / "bus/i2c/devices").glob("*-00[5][0-7]")):
        driver = (device / "driver").resolve().name
        if driver not in SUPPORTED or not (device / "eeprom").is_file():
            continue
        try:
            with (device / "eeprom").open("rb") as fp:
                data = fp.read(1025)
        except OSError as exc:
            results.append({"device":device.name,"driver":driver,"error":str(exc)})
            continue
        if len(data) not in (128,256,512,1024) or data[2] not in (11,12,18):
            continue
        # Generic EEPROM drivers must not be mistaken for SPD absent a plausible layout.
        if data[2] == 18 and driver not in {"spd5118", "at24"}:
            continue
        if data[2] == 12 and driver not in {"ee1004", "at24"}:
            continue
        record={"device":device.name,"controller":backend(device),"driver":driver,"bytes":len(data),
                "type":{11:"DDR3",12:"DDR4",18:"DDR5"}[data[2]],"temperature_milli_c":None}
        if driver == "spd5118":
            for node in sorted((device/"hwmon").glob("hwmon*")):
                if read_text(node/"name") != "spd5118":
                    continue
                val=read_text(node/"temp1_input")
                if re.fullmatch(r"-?\d+",val) and -40000<=int(val)<=150000:
                    record["temperature_milli_c"]=int(val)
                    break
        target=out / f"spd-{device.name}.bin"
        # No overwrite: each run should use a new directory.
        try:
            with target.open("xb") as fp:
                fp.write(data)
        except FileExistsError:
            record["error"]="output file exists"
        else:
            record["file"]=target.name
        results.append(record)
    return results

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=pathlib.Path)
    args=parser.parse_args()
    args.directory.mkdir(parents=True,exist_ok=True)
    records=collect(pathlib.Path("/sys"),args.directory)
    print(json.dumps(records,ensure_ascii=False,indent=2))
    if not records:
        print("No readable, registered SPD device. No raw bus scan was attempted.",file=sys.stderr)
        return 1
    return 0 if any("file" in row for row in records) else 1
if __name__=="__main__":
    raise SystemExit(main())
