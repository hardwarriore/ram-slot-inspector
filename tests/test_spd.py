import ctypes as C
import pathlib
import random
import struct
import subprocess
import tempfile
import unittest
import binascii
ROOT=pathlib.Path(__file__).resolve().parents[1]
class Profile(C.Structure):
    _fields_=[("kind",C.c_uint8),("index",C.c_uint8),("crc",C.c_uint8),("offset",C.c_uint16),("length",C.c_uint16),("vdd_mv",C.c_uint16),("vddq_mv",C.c_uint16),("cmd_rate",C.c_uint16),("tck_ps",C.c_uint32),("rate",C.c_uint32),("cl",C.c_uint32),("timing_ps",C.c_uint32*9),("timing_ck",C.c_uint32*9),("name",C.c_char*24)]
class Region(C.Structure):
    _fields_=[("offset",C.c_uint16),("length",C.c_uint16),("stored",C.c_uint16),("computed",C.c_uint16),("result",C.c_uint8),("kind",C.c_uint8)]
class Info(C.Structure):
    _fields_=[(name,C.c_uint8) for name in "valid type revision module_type partial rank die_width bus_width channels base_crc xmp2 xmp3 expo".split()]+[(name,C.c_uint16) for name in "length expected_length module_mfg dram_mfg hub_mfg pmic_mfg".split()]+[(name,C.c_uint32) for name in "density_mbit profile_count region_count".split()]+[("capacity_bytes",C.c_uint64),("cas_mask",C.c_uint64),("part",C.c_char*32),("serial",C.c_char*9),("profiles",Profile*24),("regions",Region*10)]
def put(b,i,v):struct.pack_into("<H",b,i,v)
def crc(b,i,n,cover=None):
    put(b,i+n-2,binascii.crc_hqx(b[i:i+(n-2 if cover is None else cover)],0))
def ddr3():
    b=bytearray(256);b[0:4]=bytes([0x92,0x11,11,3]);b[4]=4;b[7]=1;b[8]=3;b[9]=0x11;b[10]=1;b[11]=8;b[12]=10;b[14]=0xf0;b[16]=110;b[18]=110;b[20]=110;b[21]=1;b[22]=24;crc(b,0,128,117);return b
def ddr4():
    b=bytearray(512);b[:4]=bytes([0x23,0x10,12,2]);b[4]=5;b[12]=1;b[13]=3;b[18]=5;b[19]=10;b[20:24]=bytes([0xff,0xff,0xff,0x1f]);b[24]=112;b[25]=112;b[26]=112;b[27]=1;b[28]=0x18
    b[320:322]=bytes([0,0x2c]);b[329:341]=b"DEMO-DDR4-16"
    b[384:388]=bytes([12,74,1,32]);q=393;b[q]=163;b[q+3]=5;b[q+4:q+7]=bytes([0,0x08,0xff]);b[q+8:q+11]=bytes([112,112,112]);b[q+11]=1;b[q+12]=24
    crc(b,0,128);crc(b,128,128);return b
def ddr5():
    b=bytearray(1024);b[:4]=bytes([0x30,0x12,18,3]);b[4]=5;b[6]=0x20;b[234]=8;b[235]=0x22
    put(b,20,357);put(b,22,625);b[24:29]=bytes([0xff]*5)
    for i,v in enumerate([14000,14000,14000,32000,46000,30000]):put(b,30+i*2,v)
    b[512:514]=bytes([0,0x2c]);b[521:535]=b"DEMO-DDR5-48GB"
    b[640:644]=bytes([12,74,48,1]);b[654:658]=b"DEMO";q=704;b[q+1]=0x27;b[q+2]=0x27;put(b,q+5,333);b[q+7:q+12]=bytes([255]*5)
    for i,v in enumerate([10000,12000,12000,30000,42000,30000]):put(b,q+13+i*2,v)
    crc(b,640,64);crc(b,704,64)
    b[832:838]=b"EXPO"+bytes([0x10,1]);q=842;b[q]=0x27;b[q+1]=0x27;put(b,q+4,333)
    for i,v in enumerate([10000,12000,12000,30000,42000,30000]):put(b,q+6+i*2,v)
    crc(b,832,128);crc(b,0,512);return b
class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(c):
        c.tmp=tempfile.TemporaryDirectory();so=pathlib.Path(c.tmp.name)/"spd.so"
        subprocess.run(["gcc","-Wall","-Wextra","-Werror","-shared","-fPIC","-fshort-wchar","-O2",str(ROOT/"src/spd.c"),"-o",str(so)],check=True)
        c.dll=C.CDLL(str(so));c.dll.spd_parse.argtypes=[C.POINTER(Info),C.c_void_p,C.c_size_t];c.dll.spd_parse.restype=C.c_int
    @classmethod
    def tearDownClass(c):c.tmp.cleanup()
    def parse(self,b):
        out=Info();ok=self.dll.spd_parse(C.byref(out),bytes(b),len(b));return ok,out
    def test_ddr3(self):
        ok,o=self.parse(ddr3());self.assertEqual(ok,1);self.assertEqual(o.capacity_bytes,4*1024**3);self.assertEqual(o.base_crc,1);self.assertEqual(o.profiles[0].rate,1600)
    def test_ddr4(self):
        ok,o=self.parse(ddr4());self.assertEqual(ok,1);self.assertEqual(o.capacity_bytes,8*1024**3);self.assertEqual(o.base_crc,1);self.assertTrue(any(p.kind==2 and p.vdd_mv==1350 for p in o.profiles[:o.profile_count]))
    def test_ddr5(self):
        ok,o=self.parse(ddr5());self.assertEqual(ok,1);self.assertEqual(o.capacity_bytes,48*1024**3);self.assertEqual(o.base_crc,1);self.assertEqual(o.profiles[0].rate,5600);self.assertTrue(any(p.kind==3 and p.crc==1 for p in o.profiles[:o.profile_count]));self.assertTrue(any(p.kind==4 and p.crc==1 for p in o.profiles[:o.profile_count]))
    def test_crc(self):
        b=ddr5();b[33]^=1;self.assertEqual(self.parse(b)[1].base_crc,2)
    def test_truncated_and_random(self):
        b=ddr5()
        for n in (0,127,128,235,236,511,512,703,704,767,959,960,1023,1024):
            ok,o=self.parse(b[:n]);self.assertEqual(ok,int(n>=128));self.assertLessEqual(o.region_count,10);self.assertLessEqual(o.profile_count,24)
        r=random.Random(3)
        for _ in range(600):
            n=r.randrange(128,1025);b=bytearray(r.randbytes(n));b[2]=r.choice([11,12,18]);self.parse(b)
if __name__=="__main__":unittest.main()
