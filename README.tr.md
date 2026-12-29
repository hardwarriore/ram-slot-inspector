# RAM Slot Inspector 2.0.0

Windows x64 için yerel C ile geliştirilmiş küçük, taşınabilir ve internet bağlantısı gerektirmeyen RAM tanılama aracı.

## İndir ve çalıştır

[Taşınabilir Windows x64 ZIP](dist/RAMSlotInspector-2.0.0-win-x64.zip) dosyasını açıp `RAMSlotInspector.exe` dosyasını başlatın. Kurulum, yönetici izni, .NET veya PowerShell gerekmez. Uygulama imzasız olduğu için SmartScreen uyarısı çıkabilir. Kaynağını inceleyip kendiniz de derleyebilirsiniz.

## Arayüz ve özellikler

- Takılı RAM, Windows görünür RAM, bildirilen maksimum kapasite.
- Dolu, boş ve belirsiz yuva haritası. DIMM ve SO-DIMM farklı oranlarda, diğer tipler temsili olarak çizilir.
- Modül kapasitesi, DDR türü, form faktörü, üretici, seri/parça numarası, rank, genişlik, voltajlar, ECC, nominal/ayarlı hız.
- Her saniye güncellenen canlı fiziksel RAM kullanımı ve son 60 saniye grafiği.
- UTF-8 TXT, JSON, panoya kopyalama ve gizlilik modu. Seri numaraları varsayılan olarak gizli.
- Türkçe, İngilizce, İspanyolca, Fransızca, Basitleştirilmiş Çince, Arapça ve Japonca. Unicode ve Arapça RTL metin yönü. Pencerenin tamamı aynalanmaz.
- Açık/koyu tema, modül seçimi, önceki/sonraki ve F5 yenileme. Dil/tema seçimi oturum süresince geçerli.

![Örnek genel bakış](docs/overview.png)

Bu görüntü gerçek bir bilgisayarda çekilmemiştir; uygulamanın çizim kodundan sentetik verilerle üretilmiş önizlemedir.

## Önemli sınırlamalar

Uygulama doğrudan SPD EEPROM/SMBus okumaz. CL, tRCD, tRP, tRAS, XMP/EXPO, anlık DDR saati ve kesin kanal modu bu sürümde mevcut değildir. Şemadaki çipler ve çentikler ölçülmüş PCB tasarımı değildir. BIOS'un bildirdiği maksimum kapasite, RAM uyumu garantisi değildir. Eksik kayıtlar boş slot kabul edilmez; boş firmware kaydı erişilebilir fiziksel soket garantisi de değildir.

Windows donanımı üzerinde GUI, firmware okuma veya dosya kayıt penceresi henüz gerçek cihazda doğrulanmamıştır. Linux'ta 11 çekirdek test ve gerçek PE makine kodu ile 96 GiB, Unicode, JSON ve yedi dil testi geçmiştir.

## Derleme ve test

```bash
bash build-linux.sh
python3 tests/test_model.py
python3 tests/test_pe.py
```

Ayrıntılar için [İngilizce README](README.md).

## Lisans

[PolyForm Noncommercial 1.0.0](LICENSE). Ticari kullanım ayrı izin gerektirir; ticari olmayan kullanım, değişiklik ve yeniden dağıtım lisans hükümlerine tabidir. Bu bir kaynak kodu erişilebilir lisanstır, OSI onaylı açık kaynak lisansı değildir.
