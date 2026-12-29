import importlib.util
import pathlib
import tempfile
import unittest
from test_spd import ddr5,ddr4
ROOT=pathlib.Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("collector",ROOT/"tools/collect_spd.py")
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
class Tests(unittest.TestCase):
    def test_registered_devices(self):
        with tempfile.TemporaryDirectory() as td:
            root=pathlib.Path(td);sys=root/"sys";out=root/"out";out.mkdir()
            devices=sys/"bus/i2c/devices";devices.mkdir(parents=True)
            for i,(vendor,driver,data) in enumerate([("0x8086","spd5118",ddr5()),("0x1022","ee1004",ddr4())]):
                pci=root/f"pci{i}";pci.mkdir();(pci/"vendor").write_text(vendor)
                dev=pci/f"{i}-0050";dev.mkdir();(dev/"eeprom").write_bytes(data)
                (dev/"driver").symlink_to(root/driver);(root/driver).mkdir()
                (devices/dev.name).symlink_to(dev)
                if driver=="spd5118":
                    sensor=dev/"hwmon/hwmon0";sensor.mkdir(parents=True);(sensor/"name").write_text("spd5118");(sensor/"temp1_input").write_text("43500")
            result=module.collect(sys,out)
            self.assertEqual(len(result),2);self.assertEqual(result[0]["controller"],"intel");self.assertEqual(result[1]["controller"],"amd")
            self.assertEqual(result[0]["temperature_milli_c"],43500);self.assertEqual((out/result[0]["file"]).read_bytes(),ddr5())
            self.assertEqual(module.collect(sys,out)[0]["error"],"output file exists")
if __name__=="__main__":unittest.main()
