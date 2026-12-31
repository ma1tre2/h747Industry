"""Build the two fixed reset entries and four independently linked applications."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
from types import SimpleNamespace
import zlib

import industry as mx
from build import ROOT, SDK
from check_industry import check

COMMON = ROOT/"shared/boot"
APP = ROOT/"application/slots"
BOOT = ROOT/"bootloader/app"
OA = SDK/"Middlewares/Third_Party/OpenAMP"
METAL = OA/"libmetal/lib"
AMP = OA/"open-amp/lib"
C = SimpleNamespace(**{k:int(v,16) for k,v in re.findall(
    r"^#define (\w+)\s+(0x\w+)$",(COMMON/"layout.h").read_text(),re.M)})


def check_layout():
    check((C.BANK7,C.BANK4,C.SECTOR_BYTES,C.OFFSET_A,C.OFFSET_B,C.SLOT_BYTES)==
          (0x08000000,0x08100000,0x20000,0x20000,0xa0000,0x60000), "H747xI S0/1-3/4/5-7")
    check((C.RAM7,C.RAM4,C.RAM_BYTES_CPU,C.DMA_START,C.DMA_BYTES)==
          (0x20000000,0x30000000,0x20000,0x24000000,0x80000), "private RAM")
    check(C.D3_START==C.RSC_START==0x38000000 and C.HANDOFF_START==C.SHARED_START and
          C.D3_END==0x38010000, "D3 boundaries")
    cuts=[C.RSC_START,C.RING0,C.RING1,C.POOL_START,C.SHARED_START,C.USER_START,C.D3_END]
    check([b-a for a,b in zip(cuts,cuts[1:])]==[4096,4096,4096,49152,256,3840],
          "OpenAMP / handoff / shared overlap")


def linker(app):
    template=(ROOT/"linker/sections.ld").read_text()
    template=mx.replace_once(template,"MEMORY {",f"""MEMORY {{
  AXI (rw) : ORIGIN = {C.DMA_START}, LENGTH = {C.DMA_BYTES}
  IPC (rw) : ORIGIN = {C.HANDOFF_START}, LENGTH = {C.USER_START-C.HANDOFF_START}""")
    template=mx.replace_once(template,"SECTIONS {","""SECTIONS {
  .handoff (NOLOAD) : { KEEP(*(.handoff)) } > IPC
  .sd_dma (NOLOAD) : { *(.sd_dma) } > AXI""")
    if app:
        template=mx.replace_once(template,"  .text :",f"""
  .image flash_base + {C.HEADER_OFFSET} : {{ KEEP(*(.image)) }} > FLASH
  ASSERT(SIZEOF(.image) == 32, "missing manifest")
  .text :""")
    return template


def gcc(out, args):
    (out/"gcc.rsp").write_text("\n".join('"'+str(s).replace("\\","/")+'"' for s in args),
                              encoding="utf-8")
    subprocess.run(["arm-none-eabi-gcc","@gcc.rsp"],cwd=out,check=True)


def seal(elf, core, slot, base, size, ram, release, sim):
    def binary():
        subprocess.run(["arm-none-eabi-objcopy","-O","binary",elf.name,elf.with_suffix(".bin").name],
                       cwd=elf.parent,check=True)
        return elf.with_suffix(".bin").read_bytes()

    data=bytearray(binary())
    nm=subprocess.check_output(["arm-none-eabi-nm",elf.name],cwd=elf.parent,text=True)
    sym={name:int(a,16) for a,name in re.findall(r"^(\w+) \w (\w+)$",nm,re.M)}
    sp,reset=struct.unpack_from("<II",data)
    check(sym["flash_base"]==sym["g_pfnVectors"]==base and sp==ram+C.RAM_BYTES_CPU and
          reset==sym["Reset_Handler"]+1 and base<reset<base+len(data)<=base+size and
          sym["handoff"]==C.HANDOFF_START, "vectors, MSP, reset or handoff")
    if slot is None:
        check("jump_to" in sym and ("boot_select" if core==7 else "image_release") in sym,
              "reset entry missing selector or image validation")
    if slot is not None:
        check(sym["image_placeholder"]==base+C.HEADER_OFFSET and
              "rpmsg_init_vdev" in sym and "health_exchange" in sym, "application ABI")
        if core==7:
            check("app_request_trial" in sym, "missing trial API")
            if not sim:
                check(sym["bounce"]==C.DMA_START, "SD DMA")
        start=C.HEADER_OFFSET
        struct.pack_into("<8I",data,start,C.IMAGE_MAGIC,core,slot,base,len(data),release,1,0)
        struct.pack_into("<I",data,start+28,zlib.crc32(data))
        header=elf.with_suffix(".hdr")
        header.write_bytes(data[start:start+32])
        subprocess.run(["arm-none-eabi-objcopy","--update-section",".image="+header.name,elf.name],
                       cwd=elf.parent,check=True)
        check(binary()==data, "sealed ELF/BIN mismatch")
    raw=elf.read_bytes()
    # Inspect actual ELF32 PT_LOAD addresses, including .data's Flash LMA.
    phoff=struct.unpack_from("<I",raw,28)[0]
    stride,count=struct.unpack_from("<HH",raw,42)
    for i in range(count):
        kind,off,va,pa,n,mem=struct.unpack_from("<6I",raw,phoff+i*stride)
        if kind!=1:
            continue
        if n:
            check(base<=pa and pa+n<=base+len(data) and
                  data[pa-base:pa-base+n]==raw[off:off+n],"ELF load vs BIN")
        ranges=[(base,base+size),(ram,ram+C.RAM_BYTES_CPU),(C.HANDOFF_START,C.USER_START)]
        if core==7 and slot is not None:
            ranges.append((C.DMA_START,C.DMA_START+C.DMA_BYTES))
        check(any(a<=va and va+mem<=b for a,b in ranges), "unexpected RAM or Flash segment")
    bank=C.BANK7 if core==7 else C.BANK4
    sectors=list(range((base-bank)//C.SECTOR_BYTES,(base+size-bank)//C.SECTOR_BYTES))
    check(sectors=={None:[0],0:[1,2,3],1:[5,6,7]}[slot],"erase sectors")
    print(f"PASS {elf.stem:16} {base:#010x} {len(data):6} bytes MSP {sp:#010x} S{sectors}",flush=True)
    return dict(file=elf.with_suffix(".bin").name,address=f"{base:#010x}",bytes=len(data),
                end_exclusive=f"{base+size:#010x}",bank=1 if core==7 else 2,sectors=sectors,
                fixed=slot is None,release=release if slot is not None else None,
                sha256=hashlib.sha256(data).hexdigest())


def bundle(out, core, images):
    """Package three Flash segments for a simulator accepting one ELF per CPU."""
    source=out/(core+".s")
    target=out/(core+"_Atlas.elf")
    sections=[".isr_vector",".app_a",".app_b"]
    script=["SECTIONS {"]
    asm=[]
    for sec,item in zip(sections,images):
        script.append(f"  {sec} {item['address']} : {{ *({sec}) }}")
        asm.extend([f'.section {sec},"ax"',f'.incbin "{item["file"]}"'])
    source.write_text("\n".join(asm)+"\n")
    (out/(core+".ld")).write_text("\n".join(script+["}"])+"\n")
    reset=struct.unpack_from("<I",(out/images[0]["file"]).read_bytes(),4)[0]
    gcc(out,["-mcpu=cortex-"+core[1:].lower(),"-mthumb","-nostdlib",source.name,
             "-T"+core+".ld","-Wl,-e,"+hex(reset),"-o",target.name])
    raw=target.read_bytes()
    entry,phoff=struct.unpack_from("<II",raw,24)
    stride,count=struct.unpack_from("<HH",raw,42)
    segments={}
    for i in range(count):
        kind,off,va,pa,n=struct.unpack_from("<5I",raw,phoff+i*stride)
        if kind==1:
            check(va==pa,"bundle VMA")
            segments[pa]=hashlib.sha256(raw[off:off+n]).hexdigest()
    check(entry==reset and segments=={int(i["address"],16):i["sha256"] for i in images},
          "Atlas segment addresses or payloads")
    print("PASS",target.name,"three original segments",flush=True)


class Targets:
    def __init__(self,args):
        self.args=args
        self.out=ROOT/"build"/("slots-sim" if args.sim else "slots")
        self.images=[]

    def build(self,core,out,sources,inc,asm,main,keep):
        m7=core=="CM7"
        ram,bank=(C.RAM7,C.BANK7) if m7 else (C.RAM4,C.BANK4)
        arch=["-mcpu=cortex-"+core[1:].lower(),"-mthumb","-mfloat-abi=hard",
              "-mfpu="+("fpv5-d16" if m7 else "fpv4-sp-d16")]
        inc=inc+[COMMON,APP,METAL/"include",AMP/"include"]
        flags=arch+["-DUSE_HAL_DRIVER","-DSTM32H747xx","-DCORE_"+core,
                    "-DUSE_PWR_DIRECT_SMPS_SUPPLY","-std=gnu11","-Os","-g","-Wall","-Wextra",
                    "-ffunction-sections","-fdata-sections","--specs=nano.specs",
                    *["-I"+str(p) for p in inc]]
        if m7 and not self.args.sim:
            flags.append("-DUSER_VECT_TAB_ADDRESS")  # Only Bootloader calls ST SystemInit.
        link=arch+["--specs=nano.specs","--specs=nosys.specs","-nostartfiles",
                   f"-Wl,--defsym=ram_base={ram},--defsym=ram_size={C.RAM_BYTES_CPU}"]
        if self.args.sim:
            flags+=["-DBOOT_SIM"]
            link+=["-Wl,--wrap=HAL_RCCEx_PeriphCLKConfig","-Wl,--wrap=HAL_RCCEx_GetPeriphCLKFreq",
                   "-Wl,--wrap=HAL_RCC_GetPCLK2Freq"]
        def compile_files(folder, files, extra=()):
            folder.mkdir(parents=True,exist_ok=True)
            objs=[folder/(s.stem+".o") for s in files]
            check(len(objs)==len(set(objs)), "object collision")
            gcc(folder,flags+list(extra)+["-c",*files])
            return objs

        # Both projects share CubeMX HAL/BSP objects. Only the selector sets clocks.
        shared=sources[2:-1]+[COMMON/"image.c",COMMON/"crc.c"]
        if m7:
            shared.append(COMMON/"boot.c")
        objects=compile_files(out,shared)
        for app in (False,True):
            folder=out/("app" if app else "fixed")
            folder.mkdir(exist_ok=True)
            startup=asm
            if app or not m7 or self.args.sim:
                startup=mx.replace_once(startup,"bl  ExitRun0Mode","nop")
                startup=mx.replace_once(startup,"bl  SystemInit","bl  slot_system_init")
            (folder/"startup.s").write_text(startup)
            (folder/"link.ld").write_text(linker(app))
            files=[folder/"startup.s",COMMON/"entry.c"]
            retain=[]
            if app:
                files+=[APP/"main.c",APP/"health.c",METAL/"io.c",METAL/"system/generic/generic_io.c",
                        METAL/"system/generic/cortexm/sys.c",AMP/"virtio/virtio.c",
                        AMP/"virtio/virtqueue.c",AMP/"remoteproc/remoteproc_virtio.c",
                        AMP/"rpmsg/rpmsg.c",AMP/"rpmsg/rpmsg_virtio.c"]
                files.append(ROOT.parent/"simulation/boot/exercise.c" if self.args.sim else sources[1])
                if m7:
                    retain=["app_request_trial"]+([] if self.args.sim else keep)
            else:
                files.append(BOOT/("selector.c" if m7 else "stub.c"))
                if m7 and not self.args.sim:
                    clock=main[main.index("void SystemClock_Config(void)\n{"):main.index("/* USER CODE BEGIN 4 */")]
                    (folder/"clock.c").write_text('#include "main.h"\n'+clock)
                    files.append(folder/"clock.c")
            group=compile_files(folder,files,["-DSLOT_APP","-DMETAL_INTERNAL"] if app else [])
            for slot in ([0,1] if app else [None]):
                name=core+("_App_"+"AB"[slot] if app else "_Bootloader" if m7 else "_Stub")
                base=bank+{None:0,0:C.OFFSET_A,1:C.OFFSET_B}[slot]
                size=C.SLOT_BYTES if app else C.SECTOR_BYTES
                elf=self.out/(name+".elf")
                inputs=[os.path.relpath(p,folder) for p in objects+group]
                gcc(folder,link+inputs+[f"-Wl,--defsym=flash_base={base},--defsym=flash_size={size}",
                    *["-Wl,-u,"+s for s in retain],"-Tlink.ld","-Wl,--gc-sections,-Map="+name+".map",
                    "-o",os.path.relpath(elf,folder)])
                self.images.append(seal(elf,int(core[-1]),slot,base,size,ram,
                                        self.args.release,self.args.sim))


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--generated",type=Path)
    cli.add_argument("--mx",type=Path,default=Path(os.getenv("CUBEMX_DIR","E:/STM32cubeMX")))
    cli.add_argument("--release",type=int,default=1)
    cli.add_argument("--sim",action="store_true")
    args=cli.parse_args()
    check_layout()
    check(0<args.release<=0xffffffff,"invalid release")
    targets=Targets(args)
    index=targets.out/"flash.json"
    index.unlink(missing_ok=True)
    mx.BUILD.mkdir(exist_ok=True,parents=True)
    src=args.generated.resolve() if args.generated else mx.generate(args.mx)
    check((src/mx.IOC.name).read_text(encoding="utf-8")==mx.IOC.read_text(encoding="utf-8"),
          "generated IOC mismatch")
    mx.check_generated(src)
    for core in ("CM7","CM4"):
        mx.compile_core(src,core,slots=targets)
        if args.sim:
            bundle(targets.out,core,targets.images[-3:])
    index.write_text(json.dumps(dict(simulation=args.sim,images=targets.images),indent=2)+"\n")
