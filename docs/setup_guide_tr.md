# TC358743 HDMI-to-CSI Bridge Driver Setup Guide
## NVIDIA Jetson Orin NX - JetPack 6.1 (L4T r36.4.0)

Bu rehber, TC358743 HDMI-to-CSI-2 bridge driver'ının JetPack 6.1 üzerinde başarılı bir şekilde kurulumu için gerekli tüm adımları içermektedir.

> **Başarı Durumu:** ✅ `/dev/video0` cihazı başarıyla oluşturuldu

---

## İçindekiler

1. [Hazır Dosyalarla Hızlı Kurulum](#hazır-dosyalarla-hızlı-kurulum) ⭐ **ÖNERİLEN**
2. [Gereksinimler](#1-gereksinimler)
3. [Dizin Yapısı](#2-dizin-yapısı)
4. [BSP Hazırlığı](#3-bsp-hazırlığı)
5. [Toolchain Kurulumu](#4-toolchain-kurulumu)
6. [Kaynak Kod Senkronizasyonu](#5-kaynak-kod-senkronizasyonu)
7. [Kernel Konfigürasyonu](#6-kernel-konfigürasyonu)
8. [Custom Driver Dosyaları](#7-custom-driver-dosyaları)
9. [Kernel Derleme](#8-kernel-derleme)
10. [OOT Modül Derleme](#9-oot-modül-derleme)
11. [DTBO Oluşturma](#10-dtbo-oluşturma)
12. [Jetson'a Deployment](#11-jetsona-deployment)
13. [Modül Yükleme ve Doğrulama](#12-modül-yükleme-ve-doğrulama)
14. [Sorun Giderme](#13-sorun-giderme)

---

## Hazır Dosyalarla Hızlı Kurulum

> ⚡ **Bu bölüm, derleme yapmadan hazır dosyalarla kurulum yapmak isteyenler içindir.**
> 
> **Gereksinimler:**
> - Jetson Orin NX (aynı model board ve carrier board)
> - JetPack 6.1 (L4T r36.4.0) ile flashlanmış cihaz
> - `tc358743_files.tar.gz` dosyası

### Adım 1: Dosyaları Jetson'a Kopyala

```bash
# Host PC'den Jetson'a kopyala
scp tc358743_files.tar.gz <USER>@<JETSON_IP>:/home/<USER>/
```

### Adım 2: Jetson'da Kurulum

Jetson'a SSH ile bağlan ve aşağıdaki komutları çalıştır:

```bash
# SSH ile bağlan
ssh <USER>@<JETSON_IP>

# Dosyaları çıkar
cd /home/<USER>
tar xzvf tc358743_files.tar.gz
cd tc358743_files

# Mevcut dosyaları yedekle (önerilir)
sudo cp /boot/Image /boot/Image.backup

# Kernel Image'ı kur
sudo cp Image /boot/Image

# DTBO'yu kur
sudo cp tegra234-p3767-camera-p3768-tc358743.dtbo /boot/

# Modülleri kur
sudo rm -rf /lib/modules/5.15.148-tegra
sudo cp -r 5.15.148-tegra /lib/modules/
sudo chown -R root:root /lib/modules/5.15.148-tegra
sudo chmod -R u=rwX,go=rX /lib/modules/5.15.148-tegra

# Stock host1x.ko'yu (eger varsa) yedekle (KRİTİK!)
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko.stock 2>/dev/null

# Modül bağımlılıklarını güncelle
sudo depmod -a
```

### Adım 3: DTBO'yu Aktive Et

```bash
# Jetson-IO ile DTBO'yu aktive et
sudo /opt/nvidia/jetson-io/jetson-io.py
```

Açılan menüden:
1. **"Configure Jetson 24pin CSI Connector"** seç
2. **"Camera TC358743"** seç
3. **"Save and reboot to reconfigure pins"** seç

### Adım 4: Doğrulama

Reboot sonrası aşağıdaki komutlarla kurulumu doğrula:

```bash
# Kernel versiyonu
uname -r
# Beklenen: 5.15.148-tegra

# Video cihazı
ls -la /dev/video0
# Beklenen: /dev/video0 dosyası mevcut

# TC358743 modülü
lsmod | grep tc358743
# Beklenen: tc358743 modülü yüklü

# host1x doğru dosyadan yüklendi mi?
modinfo host1x | grep filename
# Beklenen: /lib/modules/5.15.148-tegra/extra/host1x.ko

# HDMI bağlıyken timing kontrolü
v4l2-ctl -d /dev/video0 --query-dv-timings
# Beklenen: 1920x1080 @ 60Hz
```

### tc358743_files.tar.gz İçeriği

```
tc358743_files/
├── Image                                          # Kernel Image (5.15.148-tegra)
├── tegra234-p3767-camera-p3768-tc358743.dtbo      # Device Tree Overlay
└── 5.15.148-tegra/                                # Kernel Modülleri
    ├── extra/                                     # NVIDIA OOT + Custom Modüller
    │   ├── host1x.ko                              # ⭐ Custom host1x (KRİTİK)
    │   ├── host1x-nvhost.ko
    │   ├── nvhost-nvcsi.ko
    │   ├── tegra-camera.ko
    │   └── ... (160+ modül)
    └── kernel/                                    # In-tree Modüller
        └── drivers/media/i2c/tc358743.ko          # TC358743 Driver
```

> ⚠️ **Önemli:** Bu dosyalar sadece **Jetson Orin NX + JetPack 6.1** kombinasyonu için çalışır. Farklı Jetson modeli veya JetPack versiyonu kullanıyorsanız, aşağıdaki tam kurulum rehberini takip edin.

---

## 1. Gereksinimler

### Gerekli Dosyalar
| Dosya | Açıklama |
|-------|----------|
| `Jetson_Linux_R36.4.0_aarch64.tbz2` | JetPack 6.1 L4T BSP |
| `Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2` | Sample RootFS |
| `aarch64--glibc--stable-2022.08-1.tar.bz2` | NVIDIA Buildroot Toolchain |

### Custom Driver Dosyaları
Aşağıdaki dosyalar forum tartışmalarından alınmalıdır:
- `tc358743.c` - TC358743 driver (kernel in-tree)
- `csi5_fops.c` - Modified CSI driver (lane_polarity ve mipi_clock_rate)
- `vi5_fops.c` - Modified VI driver
- `capture-vi.c` - Modified capture driver
- `tc358743.dtsi` - Device tree overlay source

### Sistem Gereksinimleri
- Ubuntu 20.04/22.04 host PC
- ~50GB boş disk alanı
- Jetson Orin NX (hedef cihaz)
- TC358743 HDMI-to-CSI bridge kartı

---

## 2. Dizin Yapısı

```
$TOP/
├── toolchain/                              # NVIDIA Buildroot toolchain
│   └── bin/
│       └── aarch64-buildroot-linux-gnu-gcc
│
└── jetpack_6_1/
    └── Linux_for_Tegra/                    # L4T BSP root
        ├── rootfs/                          # Sample root filesystem
        └── source/                          # Kernel & driver sources
            ├── kernel/
            │   └── kernel-jammy-src/        # Kernel source (5.15.148-tegra)
            ├── nvidia-oot/                  # NVIDIA out-of-tree drivers
            └── hardware/
                └── nvidia/t23x/nv-public/overlay/  # DTBO sources
```

---

## 3. BSP Hazırlığı

### Ortam Değişkenlerini Ayarla

```bash
export TOP=/home/amna/hmz/AIL-534/test
export TOOLCHAIN=$TOP/toolchain
export PATH=$TOOLCHAIN/bin:$PATH
export L4T_DIR=$TOP/jetpack_6_1/Linux_for_Tegra
export KERNEL_SRC=$L4T_DIR/source/kernel/kernel-jammy-src
export OUTPUT_DIR=/tmp/jetson_modules
export ARCH=arm64
export CROSS_COMPILE=$TOOLCHAIN/bin/aarch64-buildroot-linux-gnu-
```

### BSP'yi İndir ve Çıkar

```bash
mkdir -p $TOP/jetpack_6_1
cd $TOP/jetpack_6_1

# BSP dosyalarını indir (NVIDIA Developer Portal'dan)
# Jetson_Linux_R36.4.0_aarch64.tbz2
# Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2

# BSP'yi çıkar
tar xf Jetson_Linux_R36.4.0_aarch64.tbz2

# RootFS'i çıkar
cd Linux_for_Tegra
sudo tar xpf ../Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2 -C rootfs/

# Önkoşulları kur ve binary'leri uygula
sudo ./tools/l4t_flash_prerequisites.sh
sudo ./apply_binaries.sh
```

---

## 4. Toolchain Kurulumu

```bash
cd $TOP

# Toolchain'i indir
wget https://developer.nvidia.com/downloads/embedded/l4t/r36_release_v3.0/toolchain/aarch64--glibc--stable-2022.08-1.tar.bz2

# Çıkar
tar -xjf aarch64--glibc--stable-2022.08-1.tar.bz2
mv aarch64--glibc--stable-2022.08-1 toolchain

# Doğrula
${CROSS_COMPILE}gcc --version
# Beklenen: aarch64-buildroot-linux-gnu-gcc.br_real (Buildroot 2022.08) 11.3.0
```

---

## 5. Kaynak Kod Senkronizasyonu

```bash
cd $L4T_DIR/source

# Kernel kaynaklarını senkronize et
# NOT: Tag "jetson_36.4" olmalı, "jetson_36.4.0" DEĞİL!
./source_sync.sh -k -t jetson_36.4
```

> ⚠️ **Önemli:** Tag adı `jetson_36.4` şeklinde olmalıdır. `jetson_36.4.0` mevcut değildir.

---

## 6. Kernel Konfigürasyonu

### Git Suffix'ini Devre Dışı Bırak (Vermagic için Kritik)

```bash
cd $KERNEL_SRC

# .git'i yeniden adlandır (vermagic'ten "+" suffix'ini kaldırır)
mv .git .git.save

# Önceden oluşturulmuş versiyon dosyalarını temizle
rm -f .scmversion include/generated/utsrelease.h \
      include/config/kernel.release include/generated/compile.h Module.symvers
```

### Kernel Config Oluştur

```bash
cd $KERNEL_SRC

# Varsayılan config
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE defconfig
```

### .config Dosyasını Düzenle

Aşağıdaki değişiklikleri `.config` dosyasına uygula:

```bash
# Ekle veya değiştir:
CONFIG_MODULE_FORCE_UNLOAD=y
CONFIG_DYNAMIC_DEBUG=y
CONFIG_DYNAMIC_DEBUG_CORE=y
CONFIG_DEBUG_PINCTRL=y
CONFIG_EXPERT=y
CONFIG_MEDIA_SUPPORT=m
CONFIG_MEDIA_CAMERA_SUPPORT=y
CONFIG_MEDIA_CONTROLLER=y
CONFIG_VIDEO_V4L2_SUBDEV_API=y
CONFIG_V4L2_FWNODE=m
CONFIG_VIDEO_TC358743=m
LOCALVERSION="-tegra"

# Yorum satırı yap:
# CONFIG_MEDIA_HIDE_ANCILLARY_SUBDRV is not set
# CONFIG_LOCALVERSION_AUTO is not set
```

### Config'i Uygula

```bash
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE olddefconfig

# Doğrula
grep -E "CONFIG_VIDEO_TC358743|LOCALVERSION" .config
# Beklenen:
# CONFIG_VIDEO_TC358743=m
# LOCALVERSION="-tegra"
```

---

## 7. Custom Driver Dosyaları

### TC358743 Driver'ı Kopyala

```bash
cp /path/to/custom/tc358743.c $KERNEL_SRC/drivers/media/i2c/tc358743.c
```

### NVIDIA OOT Driver'larını Modifiye Et

Aşağıdaki dosyaları `$L4T_DIR/source/nvidia-oot/` dizinine kopyala:

```bash
# csi5_fops.c - lane_polarity ve mipi_clock_rate hardcoding içerir
cp /path/to/custom/csi5_fops.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/nvcsi/csi5_fops.c

# vi5_fops.c
cp /path/to/custom/vi5_fops.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/vi/vi5_fops.c

# capture-vi.c
cp /path/to/custom/capture-vi.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/capture-vi.c
```

### csi5_fops.c'deki Kritik Değişiklikler

`csi5_stream_set_config` fonksiyonunda:

```c
// mipi_clock_rate_hz initialization
unsigned int mipi_clock_rate_hz = 74250000;

// lane_polarity hardcoding
lane_polarity = 6;
if (csi_port == 0) {
    lane_polarity = 6;
}

// mipi_clock_rate hardcode override
cil_config.mipi_clock_rate = 74250;
```

---

## 8. Kernel Derleme

### Kernel Image ve Modülleri Derle

```bash
cd $KERNEL_SRC

# Hazırla
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE prepare modules_prepare

# Derle (10-20 dakika)
make -j$(nproc) ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE Image modules

# Kernel versiyonunu doğrula
make -s ARCH=arm64 kernelrelease
# Beklenen: 5.15.148-tegra

# tc358743.ko vermagic kontrolü
modinfo drivers/media/i2c/tc358743.ko | grep vermagic
# Beklenen: vermagic: 5.15.148-tegra SMP preempt mod_unload modversions aarch64
```

### Kernel Modüllerini Staging'e Kur

```bash
cd $KERNEL_SRC

# Staging dizinine kur
make -j$(nproc) ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE \
     INSTALL_MOD_PATH=$OUTPUT_DIR modules_install

# tc358743.ko'yu doğrula
find $OUTPUT_DIR -name "tc358743.ko"
```

---

## 9. OOT Modül Derleme

### NVIDIA OOT Modüllerini Derle

```bash
cd $L4T_DIR/source

# Ortam değişkeni
export KERNEL_HEADERS=$KERNEL_SRC

# OOT modüllerini derle
./nvbuild.sh -m

# nvhost-nvcsi.ko'yu bul
find kernel_out/nvidia-oot -name "nvhost-nvcsi*.ko"
```

### OOT Modüllerini Output Dizinine Kopyala

```bash
# Extra dizini oluştur
mkdir -p $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/

# Tüm OOT .ko dosyalarını kopyala
find kernel_out/nvidia-oot -name "*.ko" -exec cp -v {} $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/ \;

# Doğrula (yaklaşık 160 modül olmalı)
ls $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/*.ko | wc -l
```

---

## 10. DTBO Oluşturma

### Device Tree Overlay Dosyasını Hazırla

`$L4T_DIR/source/hardware/nvidia/t23x/nv-public/overlay/` dizininde `tegra234-p3767-camera-p3768-tc358743.dts` dosyası oluştur:

```dts
/dts-v1/;
/plugin/;

#include <dt-bindings/gpio/tegra234-gpio.h>
#include <dt-bindings/tegra234-p3767-0000-common.h>

#define CAM0_RST        TEGRA234_MAIN_GPIO(H, 3)
#define CAM0_PWDN       TEGRA234_MAIN_GPIO(H, 6)
#define CAM1_PWDN       TEGRA234_MAIN_GPIO(AC, 0)
#define CAM_I2C_MUX     TEGRA234_AON_GPIO(CC, 3)

/ {
    overlay-name = "Camera TC358743";
    jetson-header-name = "Jetson 24pin CSI Connector";
    compatible = JETSON_COMPATIBLE_P3768;

    /* TC358743 device tree content */
    fragment@0 {
        target-path = "/";
        __overlay__ {
            /* your TC358743 configuration */
        };
    };
};
```

> **Not:** Tam DTS içeriği için forum tartışmalarına bakın.

### Makefile'a DTBO Ekle

`$L4T_DIR/source/hardware/nvidia/t23x/nv-public/overlay/Makefile` dosyasına ekle:

```makefile
dtbo-y += tegra234-p3767-camera-p3768-tc358743.dtbo
```

### DTBO'yu Derle

```bash
cd $L4T_DIR/source

# DTBO'yu derle
./nvbuild.sh -d

# DTBO'yu bul
find . -name "tegra234-p3767-camera-p3768-tc358743.dtbo"
```

---

## 11. Jetson'a Deployment

### Dosyaları Paketleyip Transfer Et

```bash
# Modül tarball'ı oluştur
cd $OUTPUT_DIR/lib/modules
tar czf /tmp/jetson_modules.tar.gz 5.15.148-tegra/

# OOT modüllerini ayrı paketle
cd /tmp/jetson_modules
tar czvf nvidia_oot_modules.tar.gz lib/modules/5.15.148-tegra/extra/

# Kernel Image'ı transfer et
scp $KERNEL_SRC/arch/arm64/boot/Image <USER>@<JETSON_IP>:/home/<USER>/

# Modül tarball'ını transfer et
scp /tmp/jetson_modules.tar.gz <USER>@<JETSON_IP>:/home/<USER>/

# OOT modüllerini transfer et
scp /tmp/jetson_modules/nvidia_oot_modules.tar.gz <USER>@<JETSON_IP>:/home/<USER>/

# DTBO'yu transfer et
scp $L4T_DIR/source/kernel_out/kernel-devicetree/tegra234-p3767-camera-p3768-tc358743.dtbo <USER>@<JETSON_IP>:/home/<USER>/
```

### Jetson'da Kurulum (SSH ile)

```bash
ssh <USER>@<JETSON_IP>

# Yedekle
sudo cp /boot/Image /boot/Image.backup
sudo cp -r /lib/modules/5.15.148-tegra /lib/modules/5.15.148-tegra.backup

# Kernel Image'ı kur
sudo cp /home/<USER>/Image /boot/Image

# Modülleri kur
cd /home/<USER>
tar xzf jetson_modules.tar.gz
sudo rm -rf /lib/modules/5.15.148-tegra
sudo cp -r 5.15.148-tegra /lib/modules/
sudo chown -R root:root /lib/modules/5.15.148-tegra
sudo chmod -R u=rwX,go=rX /lib/modules/5.15.148-tegra

# OOT modüllerini çıkar
sudo tar xzvf nvidia_oot_modules.tar.gz -C /

# DTBO'yu kur
sudo cp /home/<USER>/tegra234-p3767-camera-p3768-tc358743.dtbo /boot/

# Modül bağımlılıklarını güncelle
sudo depmod -a
```

### Stock host1x.ko'yu Yedekle (KRİTİK!)

```bash
# Stock host1x.ko symbol uyumsuzluğuna neden olur
# Bizim derlediğimiz host1x.ko'nun kullanılması için stock olanı yedekle

sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock

sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko.stock 2>/dev/null

# Bağımlılıkları güncelle
sudo depmod -a
```

### DTBO'yu Aktive Et

```bash
sudo /opt/nvidia/jetson-io/jetson-io.py
```

Menüden:
1. "Configure Jetson 24pin CSI Connector" seç
2. "Camera TC358743" seç
3. "Save and reboot to reconfigure pins" seç

---

## 12. Modül Yükleme ve Doğrulama

### Reboot Sonrası Kontroller

```bash
# Kernel versiyonu
uname -r
# Beklenen: 5.15.148-tegra

# host1x'in doğru dosyadan yüklendiğini kontrol et
modinfo host1x | grep filename
# Beklenen: /lib/modules/5.15.148-tegra/extra/host1x.ko

# Kritik modülleri kontrol et
lsmod | grep -E 'nvcsi|host1x|tegra.camera|tc358743'

# Video cihazını kontrol et
ls -la /dev/video*
# Beklenen: /dev/video0

# TC358743 modülü
modinfo tc358743

# I2C'de cihaz kontrolü
sudo i2cdetect -y -r 10
# Beklenen: 0x0f adresinde cihaz görünmeli
```

### Beklenen lsmod Çıktısı

```
nvhost_nvcsi_t194      16384  0
tegra_camera          282624  4 nvhost_isp5,nvhost_nvcsi_t194,nv_imx219,nvhost_vi5
nvhost_nvcsi           28672  1 tegra_camera
host1x_nvhost          40960  6 nvhost_isp5,nvhost_nvcsi_t194,tegra_camera,nvhost_capture,nvhost_nvcsi,nvhost_vi5
tegra_camera_platform    24576  4 nvhost_isp5,nvhost_nvcsi_t194,tegra_camera,nvhost_vi5
host1x_fence           24576  0
host1x                221184  2 host1x_nvhost,host1x_fence
tc358743               49152  0
```

### Video Capture Testi

```bash
# v4l-utils kur
sudo apt install v4l-utils -y

# Cihazları listele
v4l2-ctl --list-devices

# TC358743 detayları
v4l2-ctl -d /dev/video0 --all

# HDMI timing kontrolü (HDMI kaynak bağlıysa)
v4l2-ctl -d /dev/video0 --query-dv-timings
```

### Beklenen v4l2-ctl Çıktıları

**--list-devices:**
```
NVIDIA Tegra Video Input Device (platform:tegra-camrtc-ca):
	/dev/media0

vi-output, tc358743 10-000f (platform:tegra-capture-vi:0):
	/dev/video0
```

**--query-dv-timings (HDMI bağlıyken):**
```
	Active width: 1920
	Active height: 1080
	Total width: 2200
	Total height: 1125
	Frame format: progressive
	Polarities: -vsync -hsync
	Pixelclock: 148500000 Hz (60.00 frames per second)
	Horizontal frontporch: 0
	Horizontal sync: 280
	Horizontal backporch: 0
	Vertical frontporch: 0
	Vertical sync: 45
	Vertical backporch: 0
```

**--all çıktısında önemli alanlar:**
```
Driver Info:
	Driver name      : tegra-video
	Card type        : vi-output, tc358743 10-000f
	Bus info         : platform:tegra-capture-vi:0
	Driver version   : 5.15.148

Format Video Capture:
	Width/Height      : 1920/1080
	Pixel Format      : 'AB24' (32-bit RGBA 8-8-8-8)

Digital Video Controls:
                  power_present 0x00a00964 (bitmask): value=1
```

### dmesg'de Beklenen TC358743 Mesajları

```
tc358743_probe
tc358743 10-000f: chip found @ 0xf (i2c-2-mux (chan_id 0))
tc358743 10-000f: Chip ID val: 0
tc358743 10-000f: Subdev init done
tegra-camrtc-capture-vi tegra-capture-vi: subdev tc358743 10-000f bound
tc358743 10-000f: tc358743 found @0x1e (i2c-2-mux (chan_id 0))
tc358743 10-000f: Probe complete
```

**HDMI bağlandığında:**
```
tc358743 10-000f: tc358743_hdmi_sys_int_handler: Tx 5V power present: yes
tc358743 10-000f: tc358743_format_change: Format changed. New format: 1920x1080p60.00 (2200x1125)
```

### Video Capture ile Frame Alma

```bash
# GStreamer ile test (1 frame)
gst-launch-1.0 v4l2src device=/dev/video0 num-buffers=1 ! \
    'video/x-raw,format=RGBA,width=1920,height=1080' ! \
    jpegenc ! filesink location=test_capture.jpg

# v4l2-ctl ile frame kaydet
v4l2-ctl -d /dev/video0 --set-fmt-video=width=1920,height=1080,pixelformat=AB24 \
    --stream-mmap --stream-count=1 --stream-to=frame.raw
```

---

## 13. Sorun Giderme

### Symbol Version Mismatch Hatası

**Belirti:**
```
host1x_nvhost: disagrees about version of symbol host1x_fence_create
host1x_nvhost: Unknown symbol host1x_fence_create (err -22)
```

**Çözüm:**
Stock `host1x.ko`'yu yedekle ve `depmod -a` çalıştır:
```bash
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock
sudo depmod -a
sudo reboot
```

### /dev/video* Oluşmuyor

1. DTBO'nun aktif olduğunu kontrol et:
```bash
sudo cat /boot/extlinux/extlinux.conf | grep -A5 "LABEL JetsonIO"
```

2. tc358743 modülünün yüklendiğini kontrol et:
```bash
lsmod | grep tc358743
```

3. I2C'de cihazın görünüp görünmediğini kontrol et:
```bash
sudo i2cdetect -y -r 10
```

### Vermagic Uyumsuzluğu

**Belirti:**
```
modprobe: ERROR: could not insert 'xxx': Invalid argument
```

**Çözüm:**
1. Kernel'in `.git` dizininin `.git.save` olarak yeniden adlandırıldığından emin ol
2. `LOCALVERSION="-tegra"` ayarlandığından emin ol
3. Kernel ve modülleri temiz bir şekilde yeniden derle

### DTBO "Device Error" Hatası

Jetson-IO yerine DTBO'yu manuel olarak eklemeyi dene:
```bash
# extlinux.conf'u manuel düzenle
sudo nano /boot/extlinux/extlinux.conf

# JetsonIO entry'sine ekle:
OVERLAYS /boot/tegra234-p3767-camera-p3768-tc358743.dtbo
```

### I2C Bus 9'da "Chip ID val: 99" Hatası

dmesg'de şu mesajı görürseniz:
```
tc358743 9-000f: Chip ID val: 99
tc358743 9-000f: tc358743: ERROR: not a TC358743 on address 0xf
```

Bu normal bir davranıştır. Driver her iki I2C bus'ı (9 ve 10) tarar. Bus 10'da cihaz bulunursa sorun yoktur:
```
tc358743 10-000f: Chip ID val: 0
tc358743 10-000f: Probe complete
```

### HDMI Sinyal Algılanmıyor

**Belirti:**
```
tc358743_get_detected_timings: no valid signal
v4l2-ctl --query-dv-timings: "Link has been severed"
```

**Çözüm:**
1. HDMI kablonun bağlı olduğundan emin ol
2. HDMI kaynağının (laptop) aktif olduğunu kontrol et
3. Birkaç saniye bekle ve tekrar dene:
```bash
# HDMI kaynağını bağla, ardından:
sleep 3
v4l2-ctl -d /dev/video0 --query-dv-timings
```

### "Lanes needed: 6, Lanes in use: 1" Uyarısı

dmesg'de şu mesajları görebilirsiniz:
```
tc358743 10-000f: Lanes needed: 6
tc358743 10-000f: Lanes in use: 1
```

Bu, 1080p60 için 4 lane gerektiğini gösterir. Device tree'de `num_data_lanes` ayarını kontrol edin.

---

## Özet

Bu rehber ile JetPack 6.1 (L4T r36.4.0) üzerinde TC358743 HDMI-to-CSI-2 bridge driver'ının başarılı kurulumu için:

1. ✅ Kernel 5.15.148-tegra derlemesi
2. ✅ tc358743.ko modülü (vermagic uyumlu)
3. ✅ NVIDIA OOT modülleri (nvhost-nvcsi, tegra-camera, host1x, vb.)
4. ✅ Device tree overlay (DTBO)
5. ✅ Symbol uyumsuzluğu çözümü (stock host1x.ko yedeği)
6. ✅ /dev/video0 cihazı oluşturulması
7. ✅ HDMI sinyal algılama (1920x1080p60)
8. ✅ V4L2 video capture desteği

### Doğrulama Kontrol Listesi

| Kontrol | Komut | Beklenen Sonuç |
|---------|-------|----------------|
| Kernel versiyonu | `uname -r` | 5.15.148-tegra |
| host1x dosya yolu | `modinfo host1x \| grep filename` | /lib/modules/.../extra/host1x.ko |
| Video cihazı | `ls /dev/video0` | Dosya mevcut |
| TC358743 modülü | `lsmod \| grep tc358743` | Yüklü |
| nvcsi modülü | `lsmod \| grep nvcsi` | nvhost_nvcsi yüklü |
| I2C cihaz | `sudo i2cdetect -y -r 10` | 0x0f adresinde cihaz |
| HDMI algılama | `v4l2-ctl -d /dev/video0 --query-dv-timings` | 1920x1080 (HDMI bağlıyken) |

---

## Referanslar

- [NVIDIA Forum: How to Enable TC358743 on 36.3](https://forums.developer.nvidia.com/t/how-to-enable-tc358743-on-36-3/293215)
- [NVIDIA Forum: Orin Fails to Capture Frame](https://forums.developer.nvidia.com/t/orin-fails-to-capture-frame-uncorr-err-request-timed-out-after-2500-ms/314142/33)
- [NVIDIA Forum: TC358743 in JetPack 6.2](https://forums.developer.nvidia.com/t/tc358743-in-jetpack-6-2/347502/16)
- [NVIDIA L4T Developer Guide](https://docs.nvidia.com/jetson/archives/r36.4/DeveloperGuide/)

---

**Son Güncelleme:** 28 Aralık 2025
