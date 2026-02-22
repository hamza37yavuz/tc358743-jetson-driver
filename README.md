# TC358743 Jetson HDMI-to-CSI Bridge Driver

TC358743 HDMI-to-CSI-2 bridge driver setup for NVIDIA Jetson Orin NX / Xavier on JetPack 6.1. Includes kernel driver source files, device tree overlay, and step-by-step installation guides.

## Repository Structure

```
├── LICENSE
├── README.md
├── .gitignore
├── docs/
│   ├── setup_guide_en.md          # Installation guide (English)
│   ├── setup_guide_tr.md          # Installation guide (Turkish)
│   └── cross_compile_cpp.md       # Cross-compilation guide for JetPack 6.2
├── kernel/
│   ├── drivers/
│   │   ├── tc358743.c             # TC358743 bridge driver
│   │   ├── capture-vi.c           # Video input capture driver
│   │   ├── csi5_fops.c            # CSI5 file operations
│   │   └── vi5_fops.c             # VI5 file operations
│   └── devicetree/
│       └── tc358743.dts           # Device tree overlay for TC358743
```

## Getting Started

- **TC358743 Setup:** See [docs/setup_guide_en.md](docs/setup_guide_en.md) (or [Turkish version](docs/setup_guide_tr.md))
- **Cross-Compilation:** See [docs/cross_compile_cpp.md](docs/cross_compile_cpp.md)
- **Kernel Driver Source:** See [kernel/drivers/](kernel/drivers/)
- **Device Tree Overlay:** See [kernel/devicetree/](kernel/devicetree/)
- **Quick Install:** Use [tc358743_quick_installation.tar.gz](https://drive.google.com/file/d/1fTv9BrQZ97CIlrC0ulojWbl7hWHhgd0p/view?usp=sharing) as described in the setup guide.

## Not Included

- `jetpack_6_1/`: Main JetPack system files and root filesystem. Too large for version control. See [NVIDIA's official documentation](https://developer.nvidia.com/embedded/jetpack) for details.

## Acknowledgments

The kernel driver source files and device tree overlay in this repository were originally obtained from [NVIDIA Developer Forums](https://forums.developer.nvidia.com/) discussions related to the TC358743 HDMI-to-CSI bridge on Jetson platforms. Minor modifications have been applied for compatibility and bug fixes. Key references:

- [VI cannot recv any data from TC358743](https://forums.developer.nvidia.com/t/vi-cannot-recv-any-data-form-tc358743/264645)

## License

This project is licensed under the [MIT License](LICENSE).
