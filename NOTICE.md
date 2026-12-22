# Source credits and terms

This repository contains hardware integration and build tooling. Upstream code is retrieved locally during preparation. The revisions below identify the source used by the build. Each upstream project retains its own terms and notices. No rights to third-party game data or trademarks are granted here.

- [recrof/Duke3D-ESP32S3 at 9053c219c1](https://github.com/recrof/Duke3D-ESP32S3/tree/9053c219c1dd87898fa5988ebbb68c951fbbe9fa) — recrof's Duke3D-ESP32S3, based on Nicola Wrachien's MGM240 work and Chocolate Duke3D. The panel, font, codec initialization, engine and data converter come from this tree as required by each build. See LICENSE and individual source headers, including the Build engine terms.
- [libretro/mame2000-libretro at 181b42e5da](https://github.com/libretro/mame2000-libretro/tree/181b42e5da0d2f0c7a2e59244f23633ed594de2e) — MAME 2000 and the libretro contributors. See readme.txt for the original MAME terms and the individual notices in the CPU and YM2151 sources. Treat this as a noncommercial project. The board code also references the [MAME Asterix driver](https://github.com/mamedev/mame/blob/master/src/mame/konami/asterix.cpp) and [FBNeo driver](https://github.com/finalburnneo/FBNeo/blob/master/src/burn/drv/konami/d_asterix.cpp) for device behaviour.
- [recrof/Quake-ESP32S3 at b4c8c22bae](https://github.com/recrof/Quake-ESP32S3/tree/b4c8c22bae3298b98c02166116eaeb91a34ffc24) — recrof's Quake-ESP32S3. The port uses the SPI display backend, font and board headers. See LICENSE and individual headers.

See also [ESP32 arcade board support](https://github.com/mike84/esp32-arcade-platform). The exact board support commit is recorded in prepare.py.

Keep generated projects, firmware, archives, converted data and saves local. Review the applicable source and distribution terms before sharing any derived build.
