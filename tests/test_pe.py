"""Load the exact linked PE into a Linux mapping and execute its core using Microsoft x64 ABI.
This is a cross-ABI/relocation test, NOT a Windows GUI test."""
import ctypes as C
import json,mmap,os,pathlib,re,struct,subprocess,tempfile
from test_model import ROOT,Model,U16,firmware,array,device,utf16
from test_spd import Info,ddr5
with tempfile.TemporaryDirectory() as td:
    td=pathlib.Path(td);env=dict(os.environ,RAMSLOT_LINK_MAP=str(td/'link.map'))
    subprocess.run(['bash',str(ROOT/'build-linux.sh'),str(td/'test.exe')],env=env,check=True)
    binary=(td/'test.exe').read_bytes()
    if (ROOT/'RAMSlotInspector.exe').exists():
        assert binary==(ROOT/'RAMSlotInspector.exe').read_bytes(),'Non-reproducible local rebuild'
    def u16(i):return struct.unpack_from('<H',binary,i)[0]
    def u32(i):return struct.unpack_from('<I',binary,i)[0]
    def u64(i):return struct.unpack_from('<Q',binary,i)[0]
    pe=u32(0x3c);assert binary[pe:pe+4]==b'PE\0\0' and u16(pe+4)==0x8664
    coff=pe+4;opt=coff+20;assert u16(opt)==0x20b and u16(opt+68)==2
    n=u16(coff+2);base=u64(opt+24);image_size=u32(opt+56)
    image=mmap.mmap(-1,image_size,prot=mmap.PROT_READ|mmap.PROT_WRITE|mmap.PROT_EXEC)
    actual=C.addressof(C.c_char.from_buffer(image));image[:u32(opt+60)]=binary[:u32(opt+60)]
    for i in range(n):
        s=opt+u16(coff+16)+i*40
        _,va,raw_size,raw_offset=struct.unpack_from('<IIII',binary,s+8)
        if raw_size and raw_offset:image[va:va+raw_size]=binary[raw_offset:raw_offset+raw_size]
    addr,size=struct.unpack_from('<II',binary,opt+112+5*8);end=addr+size
    assert size>100 # includes the UTF-16 translation pointer array, not just window procedure
    while addr<end:
        page,block=struct.unpack_from('<II',image,addr);assert block>=8
        for p in range(addr+8,addr+block,2):
            flag=struct.unpack_from('<H',image,p)[0];kind=flag>>12
            if kind==10:
                loc=page+(flag&0xfff);val=struct.unpack_from('<Q',image,loc)[0]
                struct.pack_into('<Q',image,loc,(val+actual-base)&((1<<64)-1))
            else:assert kind==0
        addr+=block
    linker_map=(td/'link.map').read_text()
    def fn(name):
        match=re.search(r'0x([0-9a-fA-F]+)\s+'+name+r'\s*$',linker_map,re.M);assert match
        rva=int(match.group(1),16)-base;assert 0<rva<image_size
        return actual+rva
    (td/'shim.c').write_text('''#include <stdint.h>
#include <stddef.h>
typedef int (__attribute__((ms_abi)) * Parser)(void*,const uint8_t*,size_t);
typedef void (__attribute__((ms_abi)) * Text)(const void*,int,int,uint16_t*,size_t);
typedef void (__attribute__((ms_abi)) * Json)(const void*,int,uint16_t*,size_t);
int parse(void *p,void *m,const uint8_t *b,size_t n){return ((Parser)p)(m,b,n);}
void render(void *p,const void *m,int l,int s,uint16_t *o,size_t cap){((Text)p)(m,l,s,o,cap);}
void json(void *p,const void *m,int s,uint16_t *o,size_t cap){((Json)p)(m,s,o,cap);}
''')
    subprocess.run(['gcc','-shared','-fPIC',str(td/'shim.c'),'-o',str(td/'shim.so')],check=True)
    d=C.CDLL(str(td/'shim.so'));d.parse.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t]
    d.render.argtypes=[C.c_void_p,C.c_void_p,C.c_int,C.c_int,C.c_void_p,C.c_size_t]
    d.json.argtypes=[C.c_void_p,C.c_void_p,C.c_int,C.c_void_p,C.c_size_t]
    d.render.restype=d.json.restype=None
    b=firmware(array(),device(48,'A',0x110,extended=True),device(48,'B',0x111));m=Model()
    assert d.parse(fn('model_parse'),C.byref(m),b,len(b))==1
    assert m.module_bytes==96*1024**3
    out=(U16*524288)()
    for lang,term in [(0,'Installed RAM'),(1,'Takılı RAM'),(2,'RAM instalada'),(3,'RAM installée'),(4,'已安装内存'),(5,'الذاكرة المثبتة'),(6,'搭載メモリ')]:
        d.render(fn('make_report'),C.byref(m),lang,0,out,len(out));report=utf16(out);assert term in report and '48 GiB' in report and 'PRIVATE-123' not in report
    d.json(fn('make_json'),C.byref(m),0,out,len(out));j=json.loads(utf16(out));assert j['modules'][0]['size_bytes']==48*1024**3 and j['modules'][0]['serial_number'] is None
    spd=ddr5();info=Info();assert d.parse(fn('spd_parse'),C.byref(info),bytes(spd),len(spd))==1
    assert info.capacity_bytes==48*1024**3 and info.base_crc==1 and info.profiles[1].kind==3 and info.profiles[2].kind==4
    print('PASS: exact PE SPD parser, DDR5 capacity, XMP 3 and EXPO')
    print('PASS: exact PE, relocated UTF-16 translation tables, Microsoft x64 ABI, 96 GiB, seven languages, JSON privacy')
    image.close()
