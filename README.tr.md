# RAM Slot Inspector 3.0.0 — SPD Laboratuvarı

Windows x64 için yerel C ile geliştirilmiş taşınabilir RAM aracı. [İndir (ZIP)](dist/RAMSlotInspector-3.0.0-win-x64.zip) · [EXE](dist/RAMSlotInspector.exe) · [SHA-256](dist/SHA256SUMS.txt).

## Yenilikler

- DDR3/DDR4/DDR5 SPD ayrıştırıcı, CRC-16, kapasite ve modül organizasyonu.
- 16×16 ham HEX ekranı, bayt adresi, ikili/ASCII gösterim; ham .bin içe/dışa aktarma.
- JEDEC, DDR4 XMP 2.0, DDR5 XMP 3.0 ve EXPO v1.x ortak alanları; CL, tRCD, tRP, tRAS, tRC, seçili ikincil zamanlamalar ve voltaj karşılaştırması. JEDEC ~ satırları türetilmiş adaylardır; aktif ayar değildir.
- Tek iş parçacıklı okuma/yazma/kopyalama ve bağımlı erişim gecikmesi ölçümü.
- 32/64/128/256 MiB tamponlarda beş desenli hata testi, iptal, animasyonlu ilerleme.
- Intel/AMD için ayrı salt okunur Windows sağlayıcı istemcisi, Linux'ta kayıtlı EEPROM ve SPD5118 sensörü okuma aracı.
- İkonlu menüler, RAM yuva şemaları, açık/koyu tema, Türkçe, İngilizce, İspanyolca, Fransızca, Çince, Arapça ve Japonca.

![Profil karşılaştırması](docs/profiles.png)
![HEX](docs/hex.png)
![Performans](docs/performance.png)

Görseller sentetik önizlemelerdir; gerçek Windows ekran görüntüsü veya benchmark sonucu değildir.

## Kullanım

1. ZIP'i açıp EXE'yi çalıştırın. İmzasız olduğundan SmartScreen uyarısı çıkabilir.
2. SPD laboratuvarında .bin içe aktarın; örnekler deneme içindir, fiziksel RAM'e yazmayın.
3. Ayrıştır, Profiller ve HEX sekmelerini açın; bayt/profil satırına tıklayın.
4. Performans bölümünde tampon boyutunu seçin; ölçüm veya hata testini başlatın.

## Sınırlamalar

**Windows doğrudan donanım erişimi tamamlanmış değildir:** İmzalı, gerçek platformda doğrulanmış kernel sağlayıcısı (SYS) dağıtılmıyor. Fiziksel SPD okuma, DDR5 hub sıcaklığı, aktif bellek denetleyicisi saati, zamanlama ve kanal verisi bu sağlayıcı olmadan kullanılamaz. Donanım motoru bunları tahmin etmez. Ayrı Intel/AMD istemci yolları gerçek yonga seti sürücülerinin yerini tutmaz.

Linux'ta uygun mevcut kernel sürücüleri ile python3 tools/collect_spd.py ./spd-dumps çalıştırılabilir. Fiziksel donanım üzerinde henüz doğrulanmamıştır. EXPO ortak v1.x alanlarıyla sınırlıdır. Bellek testi tüm fiziksel RAM'i değil ayrılan sayfaları test eder. Benchmark CPU, cache ve OS etkilerini içerir. Ham SPD seri numarası içerebilir; klasik raporun gizlilik seçimi ham dosyayı değiştirmez.

[İngilizce README](README.md) · [Donanım mimarisi](hardware/README.md) · [SPD kapsamı](hardware/FORMAT.md).

Lisans: [PolyForm Noncommercial 1.0.0](LICENSE). Ticari kullanım ayrı izin gerektirir; kaynak erişilebilir, OSI onaylı açık kaynak lisansı değildir.
