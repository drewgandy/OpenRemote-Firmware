#!/usr/bin/env python3
"""Fails if Studio's built-in remote partition tables drift from the firmware's.

Studio writes the remote's partition table itself (it picks 8 MB or 16 MB from
the chip), so its copies in studio/*/app/openremote_studio.py must describe
exactly the same partitions as remote/partitions_8MB.csv and
remote/partitions.csv. Run from the repository root:

    python3 tools/check_partition_tables.py
"""
import ast, glob, sys
from pathlib import Path

TYPES={"app":0,"data":1}
SUBTYPES={"ota":0x00,"phy":0x01,"nvs":0x02,"coredump":0x03,"spiffs":0x82,
          "factory":0x00,"ota_0":0x10,"ota_1":0x11}

def read_csv(path):
    rows=[]
    for line in Path(path).read_text().splitlines():
        line=line.split("#",1)[0].strip()
        if not line: continue
        name,ptype,subtype,offset,size=[f.strip() for f in line.split(",")[:5]]
        rows.append((name,TYPES[ptype],SUBTYPES[subtype],int(offset,0),int(size,0)))
    return rows

def studio_layouts(path):
    tree=ast.parse(Path(path).read_text(encoding="utf-8"))
    for node in tree.body:
        if isinstance(node,ast.Assign) and any(getattr(t,"id","")=="REMOTE_PARTITION_LAYOUTS" for t in node.targets):
            return {k:[tuple(e) for e in v] for k,v in ast.literal_eval(node.value).items()}
    raise SystemExit(path+": REMOTE_PARTITION_LAYOUTS not found")

expected={"8MB":read_csv("remote/partitions_8MB.csv"),"16MB":read_csv("remote/partitions.csv")}
failed=False
copies=sorted(glob.glob("studio/*/app/openremote_studio.py"))
if not copies: raise SystemExit("No Studio copies found - run from the repository root.")
for path in copies:
    layouts=studio_layouts(path)
    for size,rows in expected.items():
        if layouts.get(size)!=rows:
            print("MISMATCH",path,size,"\n  studio:",layouts.get(size),"\n  csv:   ",rows); failed=True
    for size,rows in expected.items():
        nvs=[r for r in rows if r[0] in("nvs","otadata")]
        if nvs!=[r for r in expected["8MB"] if r[0] in("nvs","otadata")]:
            print("nvs/otadata differ between layouts - Expand to 16 MB would move settings"); failed=True
print("Partition tables match in "+", ".join(copies) if not failed else "Partition table check FAILED")
sys.exit(1 if failed else 0)
