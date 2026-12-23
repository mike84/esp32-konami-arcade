# Konami arcade games for ESP32-S3

Build one of three single-player arcade firmware images with MAME 2000 CPU and YM2151 cores and dedicated ESP32-S3 video and audio drivers. Each game has its own build directory and launches directly. This supports the specific sets below.

**Bring your own game files.** This repository contains the port and preparation tools. It downloads pinned engine sources and board support when you prepare the project. No launcher, ROMs, game archives or prebuilt images are included.

## 1. Choose the hardware

Use an ESP32-S3 N16R8 with 16 MiB QIO flash, 8 MiB octal PSRAM, a landscape 320 × 240 ILI9341 and a FAT32 microSD card. See the [wiring table, button order and pin overrides](https://github.com/mike84/esp32-arcade-platform/tree/2a8aa0717eb95d573542c16a35d4150366a2a5af#hardware) before connecting your hardware.

| Board option | Display and storage | Controls and sound |
| --- | --- | --- |
| `freenove` | FNK0104 onboard LCD and one-bit SDMMC | External MCP23017 at 0x20, onboard ES8311 |
| `generic` | SPI LCD and separate one-bit SDMMC | Eleven active-low GPIO switches and I²S amplifier |

The generic example uses LCD MOSI/CLK/CS/DC/BL on 11/12/10/13/21, SD CLK/CMD/D0 on 38/40/39, and I²S BCLK/WS/DOUT on 5/7/8. Each switch connects to ground. A shared SPI card reader needs a different driver. Check your board for reserved pins.

## 2. Prepare the project

Use Git and [ESP-IDF 5.3.5](https://github.com/espressif/esp-idf/releases/tag/v5.3.5) with its ESP32-S3 tools, CMake, Ninja and Python 3.11. Open an ESP-IDF PowerShell terminal in a short path without spaces. Run all commands in the same session. The first preparation needs internet access.

```powershell
git clone https://github.com/mike84/esp32-konami-arcade.git
cd esp32-konami-arcade
$env:IDF_COMPONENT_MANAGER = "0"
$env:PYTHONUTF8 = "1"
$game = "tmnt"
$roms = "C:/Games/Arcade"
python -X utf8 prepare.py --board freenove --game $game --rom-dir "$roms"
```

Set `$game` to `tmnt`, `simpsons` or `asterix` and `$roms` to the directory of ZIPs before running preparation. For direct GPIO, replace `--board freenove` with `--board generic`. Append `--pins my-pins.json` for local overrides. The generated project lives under `build/$game`. Repeat preparation after changing pins or source. Keep edits in this repository’s source files. Generated files may be overwritten.

## 3. Prepare the card

Use a complete local archive for each selected game. The packer looks up members by CRC. Split sets with missing parent ROMs will fail.

| Game variable | Required archive | SD file |
| --- | --- | --- |
| `tmnt` | `tmntu.zip` (US R) | `TMNT.KON` |
| `simpsons` | `simpsons4pa.zip` (World J) | `SIMPSONS.KON` |
| `asterix` | `asterixaad.zip` (Asia AAD) | `ASTERIX.KON` |

```powershell
python -X utf8 pack.py "$roms" $game
```

Copy the matching file from **build/konami/** into **/roms/dos/** on the card. The Simpsons and Asterix builds also read the 128-byte EEPROM image from your archive during preparation. **Keep the generated firmware private.** EEPROM changes last for the current session only. To switch games, change `$game`, then repeat preparation, packing, building and flashing.

## 4. Build and run

```powershell
idf.py -C "build/$game" -D IDF_TARGET=esp32s3 build
```

**Flashing replaces the bootloader, partition table and app.** Use a dedicated board or back up the existing installation first. This is a single-game factory layout. Keep it off an existing multigame cabinet. Insert the prepared card with power off, connect USB, replace COM7 with your port and run the following.

```powershell
idf.py -C "build/$game" -p COM7 flash monitor
```

Press Ctrl+] to close the monitor. If the game restarts at boot, check the card format, data paths, SD pull-ups and PSRAM detection. For a blank screen, verify backlight enable and D/C, then try `{"spi_hz": 20000000}` as a pin override. A revision mismatch means the dependency cache is stale. Move the reported checkout aside and prepare again.

## 5. Play

Press L to insert a credit, then Start. A attacks, B jumps, and R presses both. Use the joystick to move.

In TMNT and The Simpsons, hold Left, Up, Right or Down as you press L to credit player slot 1, 2, 3 or 4 respectively. Use the same slot to continue. Changing slots mid-game can leave the previous character standing idle. Asterix stays on player one. Select Asterix or Obelix in the game.

Rendering uses a 288 × 224 playfield and adaptive frame skipping. Audio is 16 kHz mono. Speech, shadows and sprite zoom are approximate. Asterix streams samples through a 512 KiB cache, so leave the card inserted.

Volume cycles through off, low, normal and high. Hold the game Reset button alone for three seconds to reboot. Unsaved progress will be lost.

## Verification and credits

Both profiles were cross-compiled for ESP32-S3 on Windows. The standalone images have not been play-tested on hardware. See [source credits and usage terms](NOTICE.md) and the [dependency lock](https://github.com/mike84/esp32-arcade-platform/blob/2a8aa0717eb95d573542c16a35d4150366a2a5af/sources.json). Keep your game files and generated outputs private.

### Asterix depth test

The renderer tracks sprite priority independently of tile priority. Run this check from the repository root with Zig after preparing Asterix. It uses synthetic graphics to check overlapping sprites, clipping, transparency, shadows and the HUD.

~~~powershell
zig cc -O2 -Ibuild/asterix/components/konami tests/asterix_depth.c video.c -o build/asterix-depth.exe
./build/asterix-depth.exe
~~~
