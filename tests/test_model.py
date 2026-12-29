"""Linux host tests for the UTF-16 parser, localizations and exports."""
import ctypes as C
import json
import pathlib
import random
import struct
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
U8,U16,U32,U64=C.c_uint8,C.c_uint16,C.c_uint32,C.c_uint64
TXT=U16*128
class Module(C.Structure):
    _fields_=[(s,U16) for s in ['handle','array_handle','data_width','total_width','min_mv','max_mv','configured_mv']]+[(s,U8) for s in ['status','form','type','rank','tech']]+[(s,U32) for s in ['speed','configured']]+[('bytes',U64)]+[(s,TXT) for s in ['locator','bank','manufacturer','part','serial']]
class Array(C.Structure):
    _fields_=[('handle',U16),('devices',U16),('ecc',U8),('max_bytes',U64)]
class Model(C.Structure):
    _fields_=[(s,U64) for s in ['installed_bytes','visible_bytes','available_bytes','module_bytes','max_bytes']]+[(s,U32) for s in ['count','used','empty','unknown','array_count','declared','load']]+[(s,U8) for s in ['smbios_major','smbios_minor','valid','partial','max_known','declared_known']]+[(s,TXT) for s in ['system_maker','system_model','board_maker','board_model']]+[('arrays',Array*64),('modules',Module*256)]
def utf16(x):
    return bytes(x).decode('utf-16-le').split('\x00')[0]
def entry(kind,length,handle,fields=(),strings=()):
    a=bytearray(length);a[:4]=struct.pack('<BBH',kind,length,handle)
    for off,fmt,val in fields:struct.pack_into('<'+fmt,a,off,val)
    return bytes(a)+(b'\0'.join(x.encode('utf-8') for x in strings)+b'\0\0' if strings else b'\0\0')
def array(count=2,max_gib=96,handle=0x100,usage=3):
    return entry(16,23,handle,[(5,'B',usage),(6,'B',3),(7,'I',0x80000000),(13,'H',count),(15,'Q',max_gib*1024**3)])
def device(gib,slot,handle,*,unknown=False,array_handle=0x100,extended=False,form=12,typ=34,name='Exämple RAM',part='DEMO-"48GB"'):
    sz=0xffff if unknown else 0x7fff if gib*1024>=32767 else gib*1024
    return entry(17,92,handle,[(4,'H',array_handle),(8,'H',64),(10,'H',64),(12,'H',sz),(14,'B',form),(16,'B',1),(17,'B',2),(18,'B',typ),(21,'H',0xffff if extended else 5600),(23,'B',3),(24,'B',4),(26,'B',5),(27,'B',2),(28,'I',gib*1024 if sz==0x7fff else 0),(32,'H',0xffff if extended else 5200),(34,'H',1100),(36,'H',1100),(38,'H',1100),(84,'I',7200 if extended else 0),(88,'I',6400 if extended else 0)],[slot,'BANK 0',name,'PRIVATE-123',part])
def firmware(*items,terminator=True):
    table=b''.join(items)+(entry(127,4,0xffff) if terminator else b'')
    return struct.pack('<BBBBI',0,3,7,0,len(table))+table
class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory()
        path=pathlib.Path(cls.temp.name)/'core.so'
        subprocess.run(['gcc','-shared','-fPIC','-std=c11','-Wall','-Wextra','-Werror','-fshort-wchar','-O2',*(str(ROOT/'src'/x) for x in ['model.c','report.c','i18n.c']),'-o',str(path)],check=True)
        cls.dll=C.CDLL(str(path));d=cls.dll
        d.model_parse.argtypes=[C.POINTER(Model),C.c_void_p,C.c_size_t];d.model_parse.restype=C.c_int
        d.make_report.argtypes=[C.POINTER(Model),C.c_int,C.c_int,C.c_void_p,C.c_size_t];d.make_report.restype=None
        d.make_json.argtypes=[C.POINTER(Model),C.c_int,C.c_void_p,C.c_size_t];d.make_json.restype=None
        d.standard_pins.argtypes=[C.POINTER(Module)];d.standard_pins.restype=C.c_uint
        d.tr.argtypes=[C.c_int,C.c_int];d.tr.restype=C.POINTER(U16)
    @classmethod
    def tearDownClass(cls):cls.temp.cleanup()
    def parse(self,raw):
        m=Model();ok=self.dll.model_parse(C.byref(m),raw,len(raw));return ok,m
    def render(self,m,lang=0,serials=0):
        out=(U16*524288)();self.dll.make_report(C.byref(m),lang,serials,out,len(out));return utf16(out)
    def json(self,m,serials=0):
        out=(U16*524288)();self.dll.make_json(C.byref(m),serials,out,len(out));return json.loads(utf16(out))
    def test_32gb(self):
        ok,m=self.parse(firmware(array(),device(16,'DIMM A',0x110),device(16,'DIMM B',0x111)))
        self.assertEqual(ok,1);self.assertEqual(m.module_bytes,32*1024**3);self.assertEqual((m.used,m.empty,m.unknown),(2,0,0));self.assertEqual(m.modules[0].configured,5200)
    def test_96gb_extended(self):
        ok,m=self.parse(firmware(array(),device(48,'DIMM A',0x110,extended=True),device(48,'DIMM B',0x111)))
        self.assertEqual(m.module_bytes,96*1024**3);self.assertEqual(m.max_bytes,96*1024**3);self.assertEqual(m.modules[0].speed,7200);self.assertEqual(m.modules[0].configured,6400);self.assertEqual(m.modules[0].bytes,48*1024**3)
    def test_empty_not_guessed(self):
        _,m=self.parse(firmware(array(4),device(16,'A',0x110),device(0,'B',0x111),device(0,'C',0x112,unknown=True)))
        self.assertEqual((m.declared,m.count,m.used,m.empty,m.unknown),(4,3,1,1,1))
        self.assertIn('missing records are not empty',self.render(m))
    def test_ignore_video(self):
        _,m=self.parse(firmware(array(),array(1,24,0x200,4),device(16,'A',0x110),device(24,'VRAM',0x210,array_handle=0x200)))
        self.assertEqual(m.count,1);self.assertEqual(m.module_bytes,16*1024**3)
    def test_pin_counts(self):
        for form,typ,pins in [(8,34,288),(12,34,262),(8,26,288),(12,26,260),(12,24,204),(8,24,240),(5,35,0),(17,34,0)]:
            _,m=self.parse(firmware(array(),device(16,'A',0x110,form=form,typ=typ)))
            self.assertEqual(self.dll.standard_pins(C.byref(m.modules[0])),pins)
    def test_json_privacy_and_escaping(self):
        _,m=self.parse(firmware(array(),device(48,'A',0x110),device(0,'B',0x111)))
        j=self.json(m);self.assertEqual(j['modules'][0]['manufacturer'],'Exämple RAM');self.assertEqual(j['modules'][0]['part_number'],'DEMO-"48GB"')
        self.assertIsNone(j['modules'][0]['serial_number']);self.assertEqual(j['modules'][1]['status'],'empty');self.assertEqual(j['modules'][1]['size_bytes'],0)
        self.assertEqual(self.json(m,1)['modules'][0]['serial_number'],'PRIVATE-123');self.assertNotIn('PRIVATE-123',self.render(m));self.assertIn('PRIVATE-123',self.render(m,serials=1))
    def test_localizations(self):
        _,m=self.parse(firmware(array(),device(16,'A',0x110)))
        for i,word in enumerate(['Installed RAM','Takılı RAM','RAM instalada','RAM installée','已安装内存','الذاكرة المثبتة','搭載メモリ']):
            self.assertIn(word,self.render(m,i))
        for lang in range(7):
            for key in range(139):
                self.assertNotEqual(self.dll.tr(lang,key)[0],0)
    def test_unicode_strings(self):
        _,m=self.parse(firmware(array(),device(16,'A',0x110,name='記憶 ذاكرة 日本語')))
        self.assertEqual(utf16(m.modules[0].manufacturer),'記憶 ذاكرة 日本語')
    def test_invalid_header(self):
        self.assertEqual(self.parse(b'\0'*4)[0],0)
        self.assertEqual(self.parse(b'\0'*4+b'\xff'*4)[0],0)
    def test_truncated_entry(self):
        b=firmware(array(),terminator=False);payload=b[8:]+b'\x11\x07\x00'
        _,m=self.parse(struct.pack('<BBBBI',0,3,7,0,len(payload))+payload)
        self.assertEqual(m.partial,1);self.assertEqual(m.max_known,0);self.assertEqual(m.declared_known,0)
    def test_fuzz(self):
        r=random.Random(5090)
        for _ in range(500):
            p=r.randbytes(r.randrange(0,300));self.parse(struct.pack('<BBBBI',0,3,7,0,len(p))+p)
if __name__=='__main__':unittest.main(verbosity=2)
