#!/usr/bin/env python3
import importlib.util, sys, os, re, tempfile, hashlib, struct
# Studio 2.88.1 partition-table logic against a simulated chip (no hardware).
# Run from the repo root:  python3 tools/studio_flash_test/test_flash.py studio/Windows/app/openremote_studio.py
os.environ["XDG_DATA_HOME"]=tempfile.mkdtemp(); os.environ["XDG_CACHE_HOME"]=tempfile.mkdtemp()
spec=importlib.util.spec_from_file_location("studio",sys.argv[1]); S=importlib.util.module_from_spec(spec); spec.loader.exec_module(S)

class Chip:
    def __init__(s,size_mb,table=None,nvs=b"",chip="ESP32-S3"):
        s.size=size_mb*1048576; s.mem=bytearray(b"\xFF"*s.size); s.chip=chip; s.size_mb=size_mb
        if table: s.mem[0x8000:0x8C00]=table
        s.mem[0x9000:0x9000+len(nvs)]=nvs
        s.mem[0xE000:0xE020]=b"\x01"*32
        s.writes=[]; s.mutate_nvs_on_write=False
    def __call__(s,args):
        args=list(args); out="Chip is %s (QFN56) (revision v0.2)\nMAC: 7c:4f:ad:12:62:28\n"%s.chip
        cmd_i=next(i for i,a in enumerate(args) if a in("flash_id","chip_id","read_flash","write_flash","erase_region","read_mac"))
        cmd=args[cmd_i]; rest=args[cmd_i+1:]
        if cmd=="flash_id": out+="Detected flash size: %dMB\n"%s.size_mb
        elif cmd=="read_flash":
            off,sz,path=int(rest[0],16),int(rest[1],16),rest[2]; open(path,"wb").write(bytes(s.mem[off:off+sz]))
        elif cmd=="write_flash":
            pos=[a for a in rest if not a.startswith("--")]
            # drop option values
            i=0; clean=[]
            while i<len(rest):
                if rest[i].startswith("--"): i+=2; continue
                clean.append(rest[i]); i+=1
            for off,path in zip(clean[0::2],clean[1::2]):
                d=open(path,"rb").read(); o=int(off,16); s.mem[o:o+len(d)]=d; s.writes.append((o,len(d)))
                if s.mutate_nvs_on_write and o!=0x9000: s.mem[0x9000]=0x42
        elif cmd=="erase_region":
            o,sz=int(rest[0],16),int(rest[1],16); s.mem[o:o+sz]=b"\xFF"*sz; s.writes.append((o,sz,"erase"))
        return out

def firmware(size):
    hdr=bytearray(b"\xE9"+b"\x00"*23); hdr[12:14]=(9).to_bytes(2,"little")
    body=bytes(hdr)+b"\x00OPENREMOTE_FIRMWARE_VERSION=6.12.3\x00"
    return body+b"\xAA"*(size-len(body))

T8=S.build_partition_table(S.REMOTE_PARTITION_LAYOUTS["8MB"]); T16=S.build_partition_table(S.REMOTE_PARTITION_LAYOUTS["16MB"])
NVS=bytes(range(256))*80
def run(fn,chip,*a):
    S.run_esptool=chip; fn(*a); return dict(S.FACTORY_STATE)
ok=True
def check(name,cond):
    global ok; print(("PASS " if cond else "FAIL ")+name); ok&=bool(cond)

# 1 expand happy path
c=Chip(16,T8,NVS); st=run(S.expand_remote_flash,c,"COM10",firmware(4_000_000))
check("expand: done",st["done"] and not st["error"])
check("expand: 16MB table",bytes(c.mem[0x8000:0x8C00])==T16)
check("expand: app written",bytes(c.mem[0x10000:0x10004])==b"\xE9\x00\x00\x00")
check("expand: otadata cleared",bytes(c.mem[0xE000:0x10000])==b"\xFF"*0x2000)
check("expand: nvs untouched",bytes(c.mem[0x9000:0xE000])==NVS+b"\xFF"*(0x5000-len(NVS)))
check("expand: backup file",any(p.name.endswith("-nvs.bin") for p in S.NVS_BACKUP_DIR.iterdir()))
# 2 8MB chip refused, no writes
c=Chip(8,T8,NVS); st=run(S.expand_remote_flash,c,"COM10",firmware(3_000_000))
check("8MB chip: refused",st["error"] and "nothing to expand" in st["error"] and not c.writes)
# 3 already 16MB
c=Chip(16,T16,NVS); st=run(S.expand_remote_flash,c,"COM10",firmware(3_000_000))
check("already 16MB: no writes",st["done"] and not c.writes and "already" in st["status"])
# 4 nvs changes -> restored
c=Chip(16,T8,NVS); c.mutate_nvs_on_write=True; st=run(S.expand_remote_flash,c,"COM10",firmware(3_000_000))
check("nvs restored",st["done"] and bytes(c.mem[0x9000:0x9000+len(NVS)])==NVS and "restored" in " ".join(st["log"]))
# 5 dock firmware / too big refused
c=Chip(16,T8,NVS); st=run(S.expand_remote_flash,c,"COM10",firmware(5_000_000))
check("too big for 16MB: refused",st["error"] and not c.writes)
# 6 app-only update: too big for 8MB slot
c=Chip(16,T8,NVS); st=run(S.flash_remote_application,c,"COM10",firmware(3_500_000))
check("update: too big for 8MB slot refused w/ expand hint",st["error"] and "Expand to 16 MB" in st["error"] and not c.writes)
c=Chip(16,T16,NVS); st=run(S.flash_remote_application,c,"COM10",firmware(3_500_000))
check("update: fits 16MB slot",st["done"] and not st["error"] and bytes(c.mem[0x8000:0x8C00])==T16)
# 7 partition info
S.run_esptool=Chip(16,T8,NVS); i=S.remote_partition_info("COM10"); check("info expandable",i["expandable"] and i["layout"]=="8MB")
S.run_esptool=Chip(8,T8,NVS); i=S.remote_partition_info("COM10"); check("info 8MB not expandable",not i["expandable"])
# 8 setup: detect + flash on 8MB and 16MB, prefix table replaced
for mb,T in ((8,T8),(16,T16)):
    c=Chip(mb); S.run_esptool=c
    S.detect_factory_board("COM10")
    fw=tempfile.mktemp(suffix=".bin"); open(fw,"wb").write(firmware(3_000_000))
    S.SETUP_SELECTION["firmware"]=S.inspect_firmware_file(fw)
    boot=bytearray(b"\xFF"*0x10000); boot[0]=0xE9; boot[0x8000:0x8C00]=T16  # bootstrap carrying 16MB table
    bp=tempfile.mktemp(suffix=".bin"); open(bp,"wb").write(bytes(boot))
    S.verify_factory_image=lambda: ({}, S.Path(bp))
    S.factory_manifest=lambda: {"flashMode":"dio","flashFrequency":"80m","flashSize":"16MB"}
    seen={}
    orig=c.__call__
    def spy(args,c=c):
        if "write_flash" in args: seen["size"]=args[args.index("--flash_size")+1]
        return c(args)
    S.run_esptool=spy
    S.flash_factory_board("COM10"); st=dict(S.FACTORY_STATE)
    check("setup %dMB: table matches chip"%mb, st["done"] and bytes(c.mem[0x8000:0x8C00])==T and seen.get("size")=="%dMB"%mb)
# 9 setup refuses 4MB chip
S.run_esptool=Chip(4)
try: S.detect_factory_board("COM10"); check("4MB refused",False)
except RuntimeError as e: check("4MB refused","8 MB or 16 MB" in str(e))
# 10 setup: firmware too big for 8MB board
c=Chip(8); S.run_esptool=c; S.detect_factory_board("COM10")
fw=tempfile.mktemp(suffix=".bin"); open(fw,"wb").write(firmware(4_000_000)); S.SETUP_SELECTION["firmware"]=S.inspect_firmware_file(fw)
S.flash_factory_board("COM10"); st=dict(S.FACTORY_STATE)
check("setup 8MB: oversize refused",st["error"] and "does not fit" in st["error"] and bytes(c.mem[0:0x10])==b"\xFF"*16)
# 11 fork version numbers (6.12.3) pass USB minimum-version checks
f=lambda v,m: S.firmware_at_least({"firmwareVersion":v},m)
check("version: 6.12.3 >= 1.24",f("6.12.3","1.24"))
check("version: 6.12.3 >= 6.12.2",f("6.12.3","6.12.2"))
check("version: 6.12 < 6.12.1",not f("6.12","6.12.1"))
check("version: 1.23 < 1.24",not f("1.23","1.24"))
sys.exit(0 if ok else 1)
