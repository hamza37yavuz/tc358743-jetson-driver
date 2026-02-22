# TC358743 HDMI-to-CSI Bridge Driver Setup Guide
## NVIDIA Jetson Orin NX - JetPack 6.1 (L4T r36.4.0)

This guide contains all the necessary steps for successfully installing the TC358743 HDMI-to-CSI-2 bridge driver on JetPack 6.1.

> **Success Status:** ✅ `/dev/video0` device successfully created

---

## Quick Installation with Pre-built Files

> ⚡ **This section is for those who want to install using pre-built files without compiling.**
> 
> **Requirements:**
> - Jetson Orin NX (same model board and carrier board)
> - Device flashed with JetPack 6.1 (L4T r36.4.0)
> - `tc358743_files.tar.gz` file

### Step 1: Copy Files to Jetson

```bash
# Copy from Host PC to Jetson
scp tc358743_files.tar.gz <USER>@<JETSON_IP>:/home/<USER>/
```

### Step 2: Installation on Jetson

Connect to Jetson via SSH and run the following commands:

```bash
# Connect via SSH
ssh <USER>@<JETSON_IP>

# Extract files
cd /home/<USER>
tar xzvf tc358743_files.tar.gz
cd tc358743_files

# Backup existing files (recommended)
sudo cp /boot/Image /boot/Image.backup

# Install Kernel Image
sudo cp Image /boot/Image

# Install DTBO
sudo cp tegra234-p3767-camera-p3768-tc358743.dtbo /boot/

# Install modules
sudo rm -rf /lib/modules/5.15.148-tegra
tar xzvf 5.15.148-tegra.tar.gz 
sudo cp -r 5.15.148-tegra /lib/modules/
sudo chown -R root:root /lib/modules/5.15.148-tegra
sudo chmod -R u=rwX,go=rX /lib/modules/5.15.148-tegra

# Backup stock host1x.ko (if exists) (CRITICAL!)
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko.stock 2>/dev/null

# Update module dependencies
sudo depmod -a
```

### Step 3: Activate DTBO

```bash
# Activate DTBO with Jetson-IO
sudo /opt/nvidia/jetson-io/jetson-io.py
```

From the menu that opens:
1. Select **"Configure Jetson 24pin CSI Connector"**
2. Select **"Camera TC358743"**
3. Select **"Save and reboot to reconfigure pins"**

### Step 4: Verification

Verify the installation with the following commands after reboot:

```bash
# Kernel version
uname -r
# Expected: 5.15.148-tegra

# Video device
ls -la /dev/video0
# Expected: /dev/video0 file exists

# TC358743 module
lsmod | grep tc358743
# Expected: tc358743 module loaded

# Was host1x loaded from correct file?
modinfo host1x | grep filename
# Expected: /lib/modules/5.15.148-tegra/extra/host1x.ko

# Timing check when HDMI is connected
v4l2-ctl -d /dev/video0 --query-dv-timings
# Expected: 1920x1080 @ 60Hz
```

### tc358743_files.tar.gz Contents

```
tc358743_files/
├── Image                                          # Kernel Image (5.15.148-tegra)
├── tegra234-p3767-camera-p3768-tc358743.dtbo      # Device Tree Overlay
└── 5.15.148-tegra/                                # Kernel Modules
    ├── extra/                                     # NVIDIA OOT + Custom Modules
    │   ├── host1x.ko                              # ⭐ Custom host1x (CRITICAL)
    │   ├── host1x-nvhost.ko
    │   ├── nvhost-nvcsi.ko
    │   ├── tegra-camera.ko
    │   └── ... (160+ modules)
    └── kernel/                                    # In-tree Modules
        └── drivers/media/i2c/tc358743.ko          # TC358743 Driver
```

> ⚠️ **Important:** These files only work for the **Jetson Orin NX + JetPack 6.1** combination. If you are using a different Jetson model or JetPack version, follow the full installation guide below.

---

## 1. Requirements

### Required Files
| File | Description |
|------|-------------|
| `Jetson_Linux_R36.4.0_aarch64.tbz2` | JetPack 6.1 L4T BSP |
| `Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2` | Sample RootFS |
| `aarch64--glibc--stable-2022.08-1.tar.bz2` | NVIDIA Buildroot Toolchain |

### Custom Driver Files
The following files should be obtained from forum discussions:
- `tc358743.c` - TC358743 driver (kernel in-tree)
- `csi5_fops.c` - Modified CSI driver (lane_polarity and mipi_clock_rate)
- `vi5_fops.c` - Modified VI driver
- `capture-vi.c` - Modified capture driver
- `tc358743.dts` - Device tree overlay source

### System Requirements
- Ubuntu 20.04/22.04 host PC
- ~50GB free disk space
- Jetson Orin NX (target device)
- TC358743 HDMI-to-CSI bridge board

---

## 2. Directory Structure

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

## 3. BSP Preparation

### Set Environment Variables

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

### Download and Extract BSP

```bash
mkdir -p $TOP/jetpack_6_1
cd $TOP/jetpack_6_1

# Download BSP files (from NVIDIA Developer Portal)
# Jetson_Linux_R36.4.0_aarch64.tbz2
# Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2

# Extract BSP
tar xf Jetson_Linux_R36.4.0_aarch64.tbz2

# Extract RootFS
cd Linux_for_Tegra
sudo tar xpf ../Tegra_Linux_Sample-Root-Filesystem_R36.4.0_aarch64.tbz2 -C rootfs/

# Install prerequisites and apply binaries
sudo ./tools/l4t_flash_prerequisites.sh
sudo ./apply_binaries.sh
```

---

## 4. Toolchain Installation

```bash
cd $TOP

# Download toolchain
wget https://developer.nvidia.com/downloads/embedded/l4t/r36_release_v3.0/toolchain/aarch64--glibc--stable-2022.08-1.tar.bz2

# Extract
tar -xjf aarch64--glibc--stable-2022.08-1.tar.bz2
mv aarch64--glibc--stable-2022.08-1 toolchain

# Verify
${CROSS_COMPILE}gcc --version
# Expected: aarch64-buildroot-linux-gnu-gcc.br_real (Buildroot 2022.08) 11.3.0
```

---

## 5. Source Code Synchronization

```bash
cd $L4T_DIR/source

# Synchronize kernel sources
# NOTE: Tag should be "jetson_36.4", NOT "jetson_36.4.0"!
./source_sync.sh -k -t jetson_36.4
```

> ⚠️ **Important:** The tag name should be `jetson_36.4`. `jetson_36.4.0` does not exist.

---

## 6. Kernel Configuration

### Disable Git Suffix (Critical for Vermagic)

```bash
cd $KERNEL_SRC

# Rename .git (removes "+" suffix from vermagic)
mv .git .git.save

# Clean pre-generated version files
rm -f .scmversion include/generated/utsrelease.h \
      include/config/kernel.release include/generated/compile.h Module.symvers
```

### Generate Kernel Config

```bash
cd $KERNEL_SRC

# Default config
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE defconfig
```

### Edit .config File

Apply the following changes to the `.config` file:

```bash
# Add or modify:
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

# Comment out:
# CONFIG_MEDIA_HIDE_ANCILLARY_SUBDRV is not set
# CONFIG_LOCALVERSION_AUTO is not set
```

### Apply Config

```bash
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE olddefconfig

# Verify
grep -E "CONFIG_VIDEO_TC358743|LOCALVERSION" .config
# Expected:
# CONFIG_VIDEO_TC358743=m
# LOCALVERSION="-tegra"
```

---

## 7. Custom Driver Files

### Copy TC358743 Driver

```bash
cp /path/to/custom/tc358743.c $KERNEL_SRC/drivers/media/i2c/tc358743.c
```

### Modify NVIDIA OOT Drivers

Copy the following files to the `$L4T_DIR/source/nvidia-oot/` directory:

```bash
# csi5_fops.c - contains lane_polarity and mipi_clock_rate hardcoding
cp /path/to/custom/csi5_fops.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/nvcsi/csi5_fops.c

# vi5_fops.c
cp /path/to/custom/vi5_fops.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/vi/vi5_fops.c

# capture-vi.c
cp /path/to/custom/capture-vi.c $L4T_DIR/source/nvidia-oot/drivers/media/platform/tegra/camera/capture-vi.c
```

### Critical Changes in csi5_fops.c

In the `csi5_stream_set_config` function:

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

## 8. Kernel Compilation

### Compile Kernel Image and Modules

```bash
cd $KERNEL_SRC

# Prepare
make ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE prepare modules_prepare

# Compile (10-20 minutes)
make -j$(nproc) ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE Image modules

# Verify kernel version
make -s ARCH=arm64 kernelrelease
# Expected: 5.15.148-tegra

# tc358743.ko vermagic check
modinfo drivers/media/i2c/tc358743.ko | grep vermagic
# Expected: vermagic: 5.15.148-tegra SMP preempt mod_unload modversions aarch64
```

### Install Kernel Modules to Staging

```bash
cd $KERNEL_SRC

# Install to staging directory
make -j$(nproc) ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE \
     INSTALL_MOD_PATH=$OUTPUT_DIR modules_install

# Verify tc358743.ko
find $OUTPUT_DIR -name "tc358743.ko"
```

---

## 9. OOT Module Compilation

### Compile NVIDIA OOT Modules

```bash
cd $L4T_DIR/source

# Environment variable
export KERNEL_HEADERS=$KERNEL_SRC

# Compile OOT modules
./nvbuild.sh -m

# Find nvhost-nvcsi.ko
find kernel_out/nvidia-oot -name "nvhost-nvcsi*.ko"
```

### Copy OOT Modules to Output Directory

```bash
# Create extra directory
mkdir -p $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/

# Copy all OOT .ko files
find kernel_out/nvidia-oot -name "*.ko" -exec cp -v {} $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/ \;

# Verify (should be approximately 160 modules)
ls $OUTPUT_DIR/lib/modules/5.15.148-tegra/extra/*.ko | wc -l
```

---

## 10. DTBO Creation

### Prepare Device Tree Overlay File

Create `tegra234-p3767-camera-p3768-tc358743.dts` file in the `$L4T_DIR/source/hardware/nvidia/t23x/nv-public/overlay/` directory:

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

> **Note:** See forum discussions for complete DTS content.

### Add DTBO to Makefile

Add to `$L4T_DIR/source/hardware/nvidia/t23x/nv-public/overlay/Makefile` file:

```makefile
dtbo-y += tegra234-p3767-camera-p3768-tc358743.dtbo
```

### Compile DTBO

```bash
cd $L4T_DIR/source

# Compile DTBO
./nvbuild.sh -d

# Find DTBO
find . -name "tegra234-p3767-camera-p3768-tc358743.dtbo"
```

---

## 11. Deployment to Jetson

### Package and Transfer Files

```bash
# Create module tarball
cd $OUTPUT_DIR/lib/modules
tar czf /tmp/jetson_modules.tar.gz 5.15.148-tegra/

# Package OOT modules separately
cd /tmp/jetson_modules
tar czvf nvidia_oot_modules.tar.gz lib/modules/5.15.148-tegra/extra/

# Transfer Kernel Image
scp $KERNEL_SRC/arch/arm64/boot/Image <USER>@<JETSON_IP>:/home/<USER>/

# Transfer module tarball
scp /tmp/jetson_modules.tar.gz <USER>@<JETSON_IP>:/home/<USER>/

# Transfer OOT modules
scp /tmp/jetson_modules/nvidia_oot_modules.tar.gz <USER>@<JETSON_IP>:/home/<USER>/

# Transfer DTBO
scp $L4T_DIR/source/kernel_out/kernel-devicetree/tegra234-p3767-camera-p3768-tc358743.dtbo <USER>@<JETSON_IP>:/home/<USER>/
```

### Installation on Jetson (via SSH)

```bash
ssh <USER>@<JETSON_IP>

# Backup
sudo cp /boot/Image /boot/Image.backup
sudo cp -r /lib/modules/5.15.148-tegra /lib/modules/5.15.148-tegra.backup

# Install Kernel Image
sudo cp /home/<USER>/Image /boot/Image

# Install modules
cd /home/<USER>
tar xzf jetson_modules.tar.gz
sudo rm -rf /lib/modules/5.15.148-tegra
sudo cp -r 5.15.148-tegra /lib/modules/
sudo chown -R root:root /lib/modules/5.15.148-tegra
sudo chmod -R u=rwX,go=rX /lib/modules/5.15.148-tegra

# Extract OOT modules
sudo tar xzvf nvidia_oot_modules.tar.gz -C /

# Install DTBO
sudo cp /home/<USER>/tegra234-p3767-camera-p3768-tc358743.dtbo /boot/

# Update module dependencies
sudo depmod -a
```

### Backup Stock host1x.ko (CRITICAL!)

```bash
# Stock host1x.ko causes symbol incompatibility
# Backup the stock one so our compiled host1x.ko is used

sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock

sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x-fence.ko.stock 2>/dev/null

# Update dependencies
sudo depmod -a
```

### Activate DTBO

```bash
sudo /opt/nvidia/jetson-io/jetson-io.py
```

From the menu:
1. Select "Configure Jetson 24pin CSI Connector"
2. Select "Camera TC358743"
3. Select "Save and reboot to reconfigure pins"

---

## 12. Module Loading and Verification

### Post-Reboot Checks

```bash
# Kernel version
uname -r
# Expected: 5.15.148-tegra

# Check that host1x is loaded from correct file
modinfo host1x | grep filename
# Expected: /lib/modules/5.15.148-tegra/extra/host1x.ko

# Check critical modules
lsmod | grep -E 'nvcsi|host1x|tegra.camera|tc358743'

# Check video device
ls -la /dev/video*
# Expected: /dev/video0

# TC358743 module
modinfo tc358743

# Device check on I2C
sudo i2cdetect -y -r 10
# Expected: device should appear at address 0x0f
```

### Expected lsmod Output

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

### Video Capture Test

```bash
# Install v4l-utils
sudo apt install v4l-utils -y

# List devices
v4l2-ctl --list-devices

# TC358743 details
v4l2-ctl -d /dev/video0 --all

# HDMI timing check (if HDMI source is connected)
v4l2-ctl -d /dev/video0 --query-dv-timings
```

### Expected v4l2-ctl Outputs

**--list-devices:**
```
NVIDIA Tegra Video Input Device (platform:tegra-camrtc-ca):
	/dev/media0

vi-output, tc358743 10-000f (platform:tegra-capture-vi:0):
	/dev/video0
```

**--query-dv-timings (when HDMI is connected):**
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

**Important fields in --all output:**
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

### Expected TC358743 Messages in dmesg

```
tc358743_probe
tc358743 10-000f: chip found @ 0xf (i2c-2-mux (chan_id 0))
tc358743 10-000f: Chip ID val: 0
tc358743 10-000f: Subdev init done
tegra-camrtc-capture-vi tegra-capture-vi: subdev tc358743 10-000f bound
tc358743 10-000f: tc358743 found @0x1e (i2c-2-mux (chan_id 0))
tc358743 10-000f: Probe complete
```

**When HDMI is connected:**
```
tc358743 10-000f: tc358743_hdmi_sys_int_handler: Tx 5V power present: yes
tc358743 10-000f: tc358743_format_change: Format changed. New format: 1920x1080p60.00 (2200x1125)
```

### Capture Frames with Video Capture

```bash
# Test with GStreamer (1 frame)
gst-launch-1.0 v4l2src device=/dev/video0 num-buffers=1 ! \
    'video/x-raw,format=RGBA,width=1920,height=1080' ! \
    jpegenc ! filesink location=test_capture.jpg

# Save frame with v4l2-ctl
v4l2-ctl -d /dev/video0 --set-fmt-video=width=1920,height=1080,pixelformat=AB24 \
    --stream-mmap --stream-count=1 --stream-to=frame.raw
```

---

## 13. Troubleshooting

### Symbol Version Mismatch Error

**Symptom:**
```
host1x_nvhost: disagrees about version of symbol host1x_fence_create
host1x_nvhost: Unknown symbol host1x_fence_create (err -22)
```

**Solution:**
Backup stock `host1x.ko` and run `depmod -a`:
```bash
sudo mv /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko \
        /lib/modules/5.15.148-tegra/kernel/drivers/gpu/host1x/host1x.ko.stock
sudo depmod -a
sudo reboot
```

### /dev/video* Not Created

1. Check that DTBO is active:
```bash
sudo cat /boot/extlinux/extlinux.conf | grep -A5 "LABEL JetsonIO"
```

2. Check that tc358743 module is loaded:
```bash
lsmod | grep tc358743
```

3. Check if device is visible on I2C:
```bash
sudo i2cdetect -y -r 10
```

### Vermagic Mismatch

**Symptom:**
```
modprobe: ERROR: could not insert 'xxx': Invalid argument
```

**Solution:**
1. Make sure the kernel's `.git` directory is renamed to `.git.save`
2. Make sure `LOCALVERSION="-tegra"` is set
3. Rebuild kernel and modules cleanly

### DTBO "Device Error" Error

Try adding DTBO manually instead of Jetson-IO:
```bash
# Manually edit extlinux.conf
sudo nano /boot/extlinux/extlinux.conf

# Add to JetsonIO entry:
OVERLAYS /boot/tegra234-p3767-camera-p3768-tc358743.dtbo
```

### "Chip ID val: 99" Error on I2C Bus 9

If you see this message in dmesg:
```
tc358743 9-000f: Chip ID val: 99
tc358743 9-000f: tc358743: ERROR: not a TC358743 on address 0xf
```

This is normal behavior. The driver scans both I2C buses (9 and 10). If the device is found on Bus 10, there is no problem:
```
tc358743 10-000f: Chip ID val: 0
tc358743 10-000f: Probe complete
```

### HDMI Signal Not Detected

**Symptom:**
```
tc358743_get_detected_timings: no valid signal
v4l2-ctl --query-dv-timings: "Link has been severed"
```

**Solution:**
1. Make sure the HDMI cable is connected
2. Check that the HDMI source (laptop) is active
3. Wait a few seconds and try again:
```bash
# Connect HDMI source, then:
sleep 3
v4l2-ctl -d /dev/video0 --query-dv-timings
```

### "Lanes needed: 6, Lanes in use: 1" Warning

You may see these messages in dmesg:
```
tc358743 10-000f: Lanes needed: 6
tc358743 10-000f: Lanes in use: 1
```

This indicates that 4 lanes are needed for 1080p60. Check the `num_data_lanes` setting in the device tree.

---

## Summary

With this guide, for successful installation of TC358743 HDMI-to-CSI-2 bridge driver on JetPack 6.1 (L4T r36.4.0):

1. ✅ Kernel 5.15.148-tegra compilation
2. ✅ tc358743.ko module (vermagic compatible)
3. ✅ NVIDIA OOT modules (nvhost-nvcsi, tegra-camera, host1x, etc.)
4. ✅ Device tree overlay (DTBO)
5. ✅ Symbol incompatibility solution (stock host1x.ko backup)
6. ✅ /dev/video0 device creation
7. ✅ HDMI signal detection (1920x1080p60)
8. ✅ V4L2 video capture support

### Verification Checklist

| Check | Command | Expected Result |
|-------|---------|-----------------|
| Kernel version | `uname -r` | 5.15.148-tegra |
| host1x file path | `modinfo host1x \| grep filename` | /lib/modules/.../extra/host1x.ko |
| Video device | `ls /dev/video0` | File exists |
| TC358743 module | `lsmod \| grep tc358743` | Loaded |
| nvcsi module | `lsmod \| grep nvcsi` | nvhost_nvcsi loaded |
| I2C device | `sudo i2cdetect -y -r 10` | Device at address 0x0f |
| HDMI detection | `v4l2-ctl -d /dev/video0 --query-dv-timings` | 1920x1080 (when HDMI connected) |

---

## References

- [NVIDIA Forum: How to Enable TC358743 on 36.3](https://forums.developer.nvidia.com/t/how-to-enable-tc358743-on-36-3/293215)
- [NVIDIA Forum: Orin Fails to Capture Frame](https://forums.developer.nvidia.com/t/orin-fails-to-capture-frame-uncorr-err-request-timed-out-after-2500-ms/314142/33)
- [NVIDIA Forum: TC358743 in JetPack 6.2](https://forums.developer.nvidia.com/t/tc358743-in-jetpack-6-2/347502/16)
- [NVIDIA L4T Developer Guide](https://docs.nvidia.com/jetson/archives/r36.4/DeveloperGuide/)

---

**Last Updated:** December 28, 2025