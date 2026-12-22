# Mazethingie Embedded Version
![DownloadCountTotal](https://img.shields.io/github/downloads/joyrider3774/mazethingie_embedded/total?label=total%20downloads&style=plastic) ![DownloadCountLatest](https://img.shields.io/github/downloads/joyrider3774/mazethingie_embedded/latest/total?style=plastic) ![LatestVersion](https://img.shields.io/github/v/tag/joyrider3774/mazethingie_embedded?label=Latest%20version&style=plastic) ![License](https://img.shields.io/github/license/joyrider3774/mazethingie_embedded?style=plastic)

Mazethingie is a maze generator / game. I initially developed it to learn how to generate mazes for the levels in Waternet.

## Screenshots
The game at twice its own 128x128:

| Title screen | In game | Box art |
| --- | --- | --- |
| ![Mazethingie title screen](metadata/screenshots/title.png) | ![Mazethingie in game](metadata/screenshots/ingame.png) | <img src="metadata/boxart.png" alt="Mazethingie box art" width="256"> |

## Gameplay video
[metadata/video/gameplay.mp4](metadata/video/gameplay.mp4) shows a 30x30 maze being solved, with sound. It was recorded
from the [Mote port](https://github.com/joyrider3774/mote_games/tree/master/mazethingie) of Mazethingie for the Thumby Color, in
Mote Studio's emulator, at 512x512 (four times the game's 128x128).

## Game Features:
- Every maze is generated on the spot, no two are the same
- Maze width and height can be set from 10 up to 30 rooms
- The maze size can also be changed while playing, which generates a new maze
- Saves the chosen maze size

## Playing the Game:
You are the little box, always starting in the lower right corner of the maze, and you need to try and reach the exit in the top left of the mazes you generated.

## Controls 

| Button | Action |
| ------ | ------ |
| Up / Down | Select menu, move player |
| Left / Right | Change maze width / height in the menu, move player |
| A | Confirm in menu, back to the title screen after solving a maze |
| B | Back to the title screen |
| (Hold) A + Dpad | Increase or decrease the maze width & height while playing |
| (A) + Left + Down | Show or hide the debug info |

### Buttons
The game's buttons on every device:

| Device | D-pad | A | B |
| ------ | ----- | - | - |
| ESPboy | d-pad | ACT | ESC |
| Gamebuino META | d-pad | A | B |
| Adafruit PyBadge | d-pad | A | B |
| Adafruit PyGamer | joystick | A | B |
| Pimoroni PicoSystem | d-pad | A | B |
| Pimoroni Explorer | A up, C down, B left, Y right | X | Z |
| Pimoroni Tufty 2350 | UP up, DOWN down, A left, C right | B | HOME |
| TinyCircuits Thumby Color | d-pad | A | B |
| CHGame | d-pad | A | B |
| Gamebuino AKA | d-pad | A | B |
| Playdate | d-pad | A | B |
| Libretro | d-pad | A | B |
| Kode Dot | d-pad | top (blue) | bottom (red) |
| Game Boy Advance | d-pad | A | B |
| Nintendo DS | d-pad | A | B |
| Nintendo 3DS | d-pad or circle pad | A | B |
| Nintendo 64 | d-pad | A | B |
| PlayStation | d-pad | Cross | Circle |
| PlayStation Portable | d-pad or the analog stick | Cross | Circle |
| PlayStation Vita | d-pad or the left stick | Cross | Circle |
| Nintendo Switch | d-pad or either stick | A | B |
| Wii, Wii Remote held sideways | d-pad | 2 | 1 |
| Wii, Wii Remote held upright | d-pad | A | B |
| Wii, Classic Controller | d-pad | a | b |
| GameCube (and Wii) | d-pad or the stick | A | B |
| Wii U, GamePad or Pro Controller | d-pad or the left stick | A | B |
| PlayStation 2 | d-pad or the left stick | Cross | Circle |
| PlayStation 3 | d-pad or the left stick | Cross | Circle |
| Windows | arrow keys | X | C |
| MS-DOS | arrow keys | X | C |
| Browser | arrow keys | X | C |

On the Tufty 2350 a tap of HOME is B when it is let go.

On the Gamebuino META holding HOME for a second goes back to its loader.

On the CHGame holding START for 3 seconds goes back to the SD game menu.

The bottom button and left held together for a second go back to kodeOS on the Kode Dot, as in every kodeOS app.

## Devices
Every [release](https://github.com/joyrider3774/mazethingie_embedded/releases) has a build for every device. `releases/` is where a build of your own puts them, it is not part of the repository:

| Device | File | How to install |
| ------ | ---- | -------------- |
| [ESPboy](https://www.espboy.com/) | ESPboy_Mazethingie.bin | flash it, the board is a LOLIN(WEMOS) D1 mini |
| [Gamebuino META](https://gamebuino.com/gamebuino-meta) | GamebuinoMeta_Mazethingie.zip | unzip it onto the SD card, it holds a Mazethingie_embedded folder with the game, its save and the loader's images, the .hex in it is for flashing the game directly |
| [Adafruit PyBadge](https://www.adafruit.com/product/4200) | PyBadge_Mazethingie.uf2 | double press reset and copy it onto the drive that appears |
| [Adafruit PyGamer](https://www.adafruit.com/product/4242) | PyGamer_Mazethingie.uf2 | same as the PyBadge |
| [Pimoroni PicoSystem](https://shop.pimoroni.com/products/picosystem) | PicoSystem_Mazethingie.uf2 | hold X while switching on and copy it onto the drive that appears |
| [Pimoroni Explorer](https://shop.pimoroni.com/products/explorer?variant=42092697845843) | Explorer_Mazethingie.uf2 | hold BOOT while pressing RESET and copy it onto the drive that appears |
| [Pimoroni Tufty 2350](https://shop.pimoroni.com/products/tufty-2350?variant=55811986227579) | Tufty_Mazethingie.uf2 | hold HOME while pressing RESET and copy it onto the drive that appears |
| [TinyCircuits Thumby Color](https://tinycircuits.com/products/thumby-color) | ThumbyColor_Mazethingie.uf2 | put it into bootloader mode and copy it onto the RPI-RP2 drive that appears |
| [CHGame](https://github.com/bateske/CHGame) | CHGame_Mazethingie.bin (and `CHGame_Mazethingie.chgame`) | **Which board:** `CHGame_Mazethingie.bin` is for CHGame Rev1 and Rev 1.5, the current boards (`CHGame_Mazethingie_rev1.bin` is the same build); a Rev0 takes `CHGame_Mazethingie_rev0.bin`. A build runs only on the board it was built for, and the `.chgame` cart holds both, so the tools that install it pick the right one. Then flash it over USB with the `chgame-upload` that comes with the board package: `chgame-upload -port COM6 flash CHGame_Mazethingie.bin -run`. A `.chgame` cart of the same build is written beside it, `CHGame_Mazethingie.chgame`: one file holding the program, its cover picture and the game's details, in the format that repository's `spec/chgame.md` sets out. Install it from a clone of [CHGame](https://github.com/bateske/CHGame). **On to the SD card**, which is how the console installs it from its own menu: `python tools/chgame.py cart prepare CHGame_Mazethingie.chgame cardfiles` writes the game as a `.CHG` under `GAMES/` and the menu's own files beside it, and you copy everything in `cardfiles` to the card's root. `cart deploy CHGame_Mazethingie.chgame --card E:\ --no-flash` writes straight to a mounted card instead, without the menu's files. **Over USB**: `cart deploy CHGame_Mazethingie.chgame --port COM6`. The `.bin` above is all you need to do it by hand instead. |
| [Gamebuino AKA](https://gamebuino.com/) | Aka_Mazethingie.bin | put it on the card the AKA's loader reads |
| [Playdate](https://play.date/) | Playdate_Mazethingie.pdx.zip | unzip it and sideload Mazethingie.pdx, the same pdx runs in the Playdate simulator |
| [Libretro / RetroArch](https://www.retroarch.com/) | Libretro_Mazethingie.zip | copy mazethingie_libretro.dll into RetroArch's cores folder and mazethingie_libretro.info into its info folder, then Load Core and Start Core |
| [Kode Dot](https://docs.kode.diy) | KodeDot_Mazethingie.bin | a kodeOS app: write it into kodeOS's mailbox, `python -m esptool --chip esp32p4 write-flash 0x1a00000 KodeDot_Mazethingie.bin`, and kodeOS adopts it on the next boot and keeps it in its launcher. In the [kode-emu](https://github.com/kodediy/kode-emu) emulator: `kode-emu install KodeDot_Mazethingie.bin` |
| [Game Boy Advance](https://en.wikipedia.org/wiki/Game_Boy_Advance) | GBA_Mazethingie.gba | put it on a flash cart or open it in an emulator, the settings are saved in the cartridge's SRAM |
| [Nintendo DS](https://en.wikipedia.org/wiki/Nintendo_DS) | NDS_Mazethingie.nds | put it on a flash card or open it in an emulator, the settings are saved next to it in Mazethingie.sav |
| [Nintendo 3DS](https://en.wikipedia.org/wiki/Nintendo_3DS) | 3DS_Mazethingie.3dsx | copy it into /3ds/ on the SD card and start it from the Homebrew Launcher, or open it in an emulator, the settings are saved in sdmc:/3ds/Mazethingie/ |
| [Nintendo 64](https://en.wikipedia.org/wiki/Nintendo_64) | N64_Mazethingie.z64 | put it on a flash cart or open it in an emulator, the settings are saved in the cartridge EEPROM |
| [PlayStation](https://en.wikipedia.org/wiki/PlayStation_(console)) | PSX_Mazethingie.exe | open it in an emulator or send it to a console that runs unsigned code, the settings are not saved yet |
| [PlayStation Portable](https://en.wikipedia.org/wiki/PlayStation_Portable) | PSP_Mazethingie.PBP | rename it to EBOOT.PBP and put it in ms0:/PSP/GAME/Mazethingie/ on the memory stick, or open it in PPSSPP |
| [PlayStation Vita](https://en.wikipedia.org/wiki/PlayStation_Vita) | Vita_Mazethingie.vpk | install it with VitaShell on a Vita with homebrew enabled, or open it in Vita3K |
| [Nintendo Switch](https://en.wikipedia.org/wiki/Nintendo_Switch) | Switch_Mazethingie.nro | copy it into /switch/ on the SD card and start it from the Homebrew Menu, or open it in Ryujinx. + goes back to the Homebrew Menu, the options are saved in sdmc:/switch/Mazethingie_v1.0/ |
| [Wii](https://en.wikipedia.org/wiki/Wii) | Wii_Mazethingie.zip | unzip it into the root of the SD card (or USB drive): the Homebrew Channel lists it from apps/Mazethingie/, with its icon and description. HOME goes back to the Homebrew Channel, the options are saved beside boot.dol. Or open boot.dol in Dolphin |
| [PlayStation 2](https://en.wikipedia.org/wiki/PlayStation_2) | PS2_Mazethingie.zip | unzip it onto OPL's USB drive, SMB share or hard disk: OPL lists it among its apps from APPS/Mazethingie/ (its title.cfg). Or start APPS/Mazethingie/Mazethingie.ELF from uLaunchELF or FreeMcBoot, or open it in PCSX2. The options are saved on the memory card in slot 1, in mc0:/JOYR00009/, which the console's browser shows as Mazethingie with the box art |
| [PlayStation 3](https://en.wikipedia.org/wiki/PlayStation_3) | PS3_Mazethingie.pkg | install it from the XMB's Package Manager on a console with custom firmware or HEN, or with File > Install Packages in RPCS3. It appears in the Game column as Mazethingie with its icon and background, title ID JOYR00009, and saves its options in its own folder, /dev_hdd0/game/JOYR00009/USRDIR/ |
| [GameCube](https://en.wikipedia.org/wiki/GameCube) | GameCube_Mazethingie.dol | start it from Swiss, or open it in Dolphin. START goes back to the loader, the options are saved beside the .dol when it was started from an SD card adapter |
| [Wii U](https://en.wikipedia.org/wiki/Wii_U) | WiiU_Mazethingie.wuhb | copy it into wiiu/apps/ on the SD card and start it from Aroma's menu, with its icon and splash screens, or open it in Cemu. HOME is the console's own menu, the options are saved in wiiu/Mazethingie_v1.0/ on the SD card |
| Windows | Windows_Mazethingie.exe | runs on its own, the settings are saved next to it in Mazethingie.sav |
| MS-DOS | DOS_Mazethingie.zip | unzip MAZETHIN.EXE onto a DOS machine or into DOSBox and run it, the settings are saved next to it in MAZETHIN.SAV |
| MS-DOS, not dithered | DOS_Mazethingie_ND.zip | the same program with `DITHERING` 0, unzip MAZET_ND.EXE and run it the same way. On a 256 colour screen a shade the palette has no colour for is the nearer one it does have, instead of a pattern of the two |
| Browser | Web_Mazethingie.zip | upload it to an itch.io HTML project, or unzip it and open index.html from a web server, the settings are saved in the browser |

Holding RESET on the Tufty 2350 until the rear LEDs are dark puts it to sleep, a front button wakes it up again, with UP and DOWN held as well it goes into shipping mode instead.

The Thumby Color's display is 128x128, the game's own size, so it is shown 1:1 over the whole screen. Both revisions of the device work: the game reads the display's ID at start and sets up the GC9107 of the first units or the ST7735S of later ones. That build has not been tried on the device itself yet.

The CHGame's display is 128x128 as well. The game draws straight to it, a 1 bpp screen buffer can be built in with `-DSCREENBUFFER=1`. Its 20464 bytes of RAM have no room for an 8 bpp one.

The Playdate shows the game in black and white, scaled up in the middle of its display. The menu marks the selected line with a `>` there, and the player is drawn white instead of red.

The Game Boy Advance shows the game scaled to 160x160 in the middle of its screen, with black bars at the sides.

On the Nintendo DS the game is scaled to 192x192 in the middle of the top screen, with black bars at the sides, and the bottom screen stays dark. The settings go into Mazethingie.sav on the card it was started from, so a card that libfat can not write to (or an emulator without one) plays the game but forgets them afterwards.

On the Nintendo 3DS the game is scaled to 240x240 in the middle of the top screen, with black bars at the sides, and the bottom screen stays dark. The settings go into sdmc:/3ds/Mazethingie/Mazethingie.sav.

On MS-DOS the game runs in VGA mode X, 320x240 in 256 colours, blown up to 240x240 in the middle of the screen with black bars at the sides. That mode rather than the usual 320x200 one because its pixels are square, where 320x200 is stretched over the same screen and would show the game a fifth too tall. The 256 colours are set to the RGB332 cube, which is exactly what the game's 8 bpp screen buffer holds, so a frame reaches the card without a colour being worked out. The settings are saved next to the program in MAZETHIN.SAV, and Escape quits. The program is 32 bit and carries the CWSDPMI host inside it, so it needs nothing beside it on the disk.

In a browser the game is drawn into a canvas of its own 128x128 pixels, which the page stretches to whatever room it is given while keeping it square and keeping the pixels sharp. The settings are saved in the browser's localStorage under the game's name, so a private window plays it but forgets them afterwards. The zip holds index.html, index.js and index.wasm and is what an itch.io HTML project takes as it is.

On the Nintendo 64 the game is drawn into memory in the colours the RDP takes and the RDP shows it scaled to 240x240 in the middle of its 320x240 screen, with black bars at the sides. The settings are saved in the cartridge EEPROM, which the ROM says it has, so a cartridge or an emulator without one plays the game but forgets them afterwards.

On the PlayStation the game is drawn into memory in the colours the GPU takes, handed to it as a texture and shown scaled to 240x240 in the middle of its 320x240 screen, with black bars at the sides. The memory card is not written yet, so the settings are gone when the console is switched off.

On the PlayStation Portable the game is doubled to 256x256 in the middle of the display, and the settings are saved next to the EBOOT.PBP in Mazethingie.sav.

On the PlayStation Vita the game is blown up four times to 512x512 in the middle of the display, and the settings are saved in ux0:data/Mazethingie/Mazethingie.sav.

On the Nintendo Switch the game is scaled to 720x720 in the middle of the 1280x720 screen, docked or in the hand, with black bars at the sides. Any of the usual controllers plays it. Its tones are a square wave played through audout at 48 kHz. The .nro carries its own icon (the box art) and details for the Homebrew Menu, and its application ID is 054A4F5952009000, in step with the Vita's JOYR00009.

On the PlayStation 2 the game is scaled to the height of the 640x448 television picture in its middle, kept square, through SDL2 and gsKit. Its tones are a square wave made in SDL2's audio callback and played through audsrv. The program loads only the drivers it needs (the controllers, the sound and the memory card), so it starts on a console without a network adapter or hard disk too. Its save folder, JOYR00009, follows the game's Vita title ID, and its icon.sys and icon (made from the box art by tools/ps2icn.py) are what the console's browser shows.

On the PlayStation 3 the game is scaled to the screen's height in its middle, at whatever resolution the console is set to, in two frame buffers the RSX shows in turn. Its tones are a square wave written into the audio port's ring of blocks. The package's PARAM.SFO carries the title, version and title ID JOYR00009 (the game's Vita title ID, which is also a valid PlayStation 3 one), and its ICON0.PNG and PIC1.PNG are made from the box art. The PS button opens the console's own menu, which can end the game.

On the Wii and the GameCube the game is scaled to the height of the television picture in its middle, with black bars at the sides, and kept square on a PAL picture and on a Wii set to 16:9. The Wii plays it with a Wii Remote held sideways or upright (its accelerometer tells the game which, so the d-pad always points the way it looks; - and + are L and R), a Classic Controller or a GameCube controller, the GameCube with its own controller. Its tones are a square wave looped on one of ASND's voices.

On the Wii U the game is scaled to 720x720 in the middle of the television picture and shown on the GamePad at the same time, through SDL2, with black bars at the sides. It plays with the GamePad, a Pro Controller, a Classic Controller or a Wii Remote held sideways (2 = A, 1 = B, - and + are L and R), and its tones are a square wave made in SDL2's audio callback. The .wuhb has no title ID of its own: Aroma and Cemu make one from it.

On the Kode Dot the game is scaled three times to 384x384 in the middle of its 410x502 screen, by the ESP32-P4's pixel accelerator. What the game saves is saved in kodeOS's own flash storage, in flash/Mazethingie_embedded/save.bin, so it is kept without a microSD card. That build has been tried in the kode-emu emulator, not on the device itself yet.

## Building
`python tools/build_releases.py` builds a release for every device

### Where the tools are
The script looks for everything in the place it is installed in here. A tool somewhere else is passed on the command line, or set as the environment variable in the last column and left off the command line:

| Option | What it points at | Default, or environment variable |
| ------ | ----------------- | -------------------------------- |
| `--arduino-cli PATH` | arduino-cli, which builds the Arduino devices | `ARDUINO_CLI` |
| `--arduino DIR` | the Arduino IDE 1.8 folder, used when there is no arduino-cli | `C:/arduino`, `ARDUINO_DIR` |
| `--arduino2 DIR` | the Arduino IDE 2 folder, whose own arduino-cli builds the CHGame | `C:/arduino2`, `ARDUINO2_DIR` |
| `--lovyangfx DIR` | LovyanGFX for the Windows build, when it is not the one in the sketchbook | `LOVYANGFX_DIR` |
| `--msys2 DIR` | MSYS2's mingw64 bin folder, for cmake and ninja | `C:/msys64/mingw64/bin`, `MSYS2_BIN` |
| `--playdate-sdk DIR` | the Playdate SDK | `C:/playdate/PlaydateSDK`, `PLAYDATE_SDK_PATH` |
| `--playdate-arm DIR` | the bin folder of the ARM gcc the Playdate needs | `PLAYDATE_ARM_BIN` |
| `--libretro-common DIR` | libretro-common | `C:/github/libretro-common`, `LIBRETRO_COMMON_DIR` |
| `--idf DIR` | ESP-IDF, for the Gamebuino AKA | `C:/github/esp-idf`, `IDF_PATH` |
| `--idf-tools DIR` | where ESP-IDF installed its tools | `IDF_TOOLS_PATH`, else `~/.espressif` or `C:/Espressif` |
| `--aka-lib DIR` | a checkout of Gamebuino_AKA_lib | `C:/github/Gamebuino_AKA_lib`, `AKA_LIB_DIR` |
| `--devkitpro DIR` | devkitARM with libgba, libnds, calico, libctru, devkitA64 with libnx, devkitPPC with libogc and wut, SDL2 for the Wii U, and tools | `C:/devkitarm`, `DEVKITPRO` |
| `--psn00bsdk DIR` | PSn00bSDK | `C:/psn00bsdk`, `PSN00BSDK_PREFIX` |
| `--n64 DIR` | the mips64-elf toolchain with libdragon | `C:/n64_dev`, `N64_INST` |
| `--emsdk DIR` | the Emscripten SDK | `C:/github/emsdk`, `EMSDK` |
| `--dosdev DIR` | DJGPP with CWSDPMI | `C:/dos_dev`, `DOSDEV` |
| `--chgame DIR` | the CHGame source repository, whose tools write the `.chgame` cart | `C:/github/CHGame`, `CHGAME_DIR` |
| `--pspdev DIR` | the pspdev toolchain | `C:/psp_dev`, `PSPDEV_DIR` |
| `--vitasdk DIR` | VitaSDK | `C:/psvita_dev`, `VITASDK` |
| `--ps2dev DIR` | ps2dev (ee, ps2sdk with its SDL2, gsKit) | `C:/ps2_dev`, `PS2DEV` |
| `--ps3dev DIR` | ps3dev with PSL1GHT, Linux binaries (run through WSL on Windows) | `C:/ps3_dev`, `PS3DEV` |
| `--sdl2-mingw DIR` | SDL2's mingw package, its x86_64-w64-mingw32 folder | `SDL2_MINGW` |
| `--kodedot-idf DIR` | ESP-IDF 6.1 for the Kode Dot build, which fetches kode-sdk itself on its first build | `C:/github/esp-idf-v6.1`, `KODEDOT_IDF_PATH` |

Only the devices being built need their tool, so one missing toolchain does not stop the rest:

```
python tools/build_releases.py --only N64 DOS --n64 D:/n64_dev --dosdev D:/dos_dev
python tools/build_releases.py --list          shows what would be built
python tools/build_releases.py --only Web      one device only
```

### Build settings
Every device is built with its own settings. These change them for all of the devices at once, and `--list` shows what the defines would be without building anything. They are the same defines the device headers and the `platforms/*/CMakeLists.txt` files take, so a single device can be built with `-D<name>=<value>` from cmake instead:

| Option | What it sets | Values |
| ------ | ------------ | ------ |
| `--forcescreenbuffer N` | `SCREENBUFFER`, where drawing goes | `0`, `1`, `8` or `16` bits per pixel |
| `--forcescale N` | `SCALESCREEN`, how the game fills the display | `1` blown up, `0` 1:1 in the middle |
| `--forcewindowscale N` | `WINDOW_SCALE`, how big the Windows window opens | `1` to `8` times the game's size |
| `--forcedithering N` | `DITHERING`, whether an 8 or 1 bpp buffer spreads its colours | `1` spread, `0` the nearest colour |
| `--forcedebug` | `FORCEDEBUG 1`, the debug header is always shown | no value, on when it is given |
| `--define NAME[=VALUE]` | any other define, for every build | `VALUE` defaults to `1` |

Not every device takes every buffer mode, the device header in `source/mazethingie_embedded/Platform<device>.h` says which, and one it does not take stops that build with a message. A 1 bpp buffer only shows white on black, so there the grey menu items and the red player are drawn white and the selected menu line is marked with a `>`.

```
python tools/build_releases.py --only Windows --forcescreenbuffer 1
python tools/build_releases.py --list --forcedebug          what the defines would be
```

### Board packages and libraries
The Arduino devices are built with arduino-cli 1.5.1 and the versions below. They are the ones every release is built with, `.github/workflows/build-releases.yml` pins them:

| Device | Board package | Libraries |
| ------ | ------------- | --------- |
| ESPboy | esp8266:esp8266 3.1.2 | LovyanGFX 1.1.9, TFT_eSPI 2.4.72 |
| Gamebuino META | gamebuino:samd 1.2.2 | Gamebuino META 1.3.3 |
| Adafruit PyBadge, PyGamer | adafruit:samd 1.7.16 | Adafruit GFX Library 1.12.6, Adafruit ST7735 and ST7789 Library 1.5.15, Adafruit BusIO 1.17.4, Adafruit NeoPixel 1.15.5, Adafruit SPIFlash 5.1.1 |
| PicoSystem, Explorer, Tufty 2350, Thumby Color | rp2040:rp2040 5.5.0 | none, everything they use comes with the core |
| CHGame | CHGame:ch32v 0.4.1 | none, the core brings its own riscv-none-embed-gcc |

The ESPboy draws through LovyanGFX and only includes TFT_eSPI's header, so the exact TFT_eSPI does not matter much.  
The Gamebuino's core needs Arduino's own arduino:samd 1.8.14 beside it for sam.h, without it the build stops at "sam.h: No such file or directory".  
The CHGame's board package is only published for the Arduino IDE 2, so that device is built with the
arduino-cli that IDE 2 ships (`--arduino2`) while the rest use the IDE 1.8 folder, in the same run.
Its CH32X035 has 50944 bytes of flash for the game and 20464 bytes of RAM, see
`source/mazethingie_embedded/PlatformCHGame.h`.

The Windows build draws through the same LovyanGFX 1.1.9, see `platforms/windows/CMakeLists.txt`.

### Toolchains
The Playdate build also needs the Playdate SDK, see `platforms/playdate/CMakeLists.txt`  
The libretro core needs libretro-common, see `platforms/libretro/CMakeLists.txt`  
The Gamebuino AKA build needs ESP-IDF and Gamebuino_AKA_lib, see `platforms/aka/CMakeLists.txt`  
The Game Boy Advance build needs devkitARM and libgba, see `platforms/gba/CMakeLists.txt`  
The Nintendo DS build needs devkitARM, libnds and calico, see `platforms/nds/CMakeLists.txt`  
The Nintendo 3DS build needs devkitARM and libctru, see `platforms/3ds/CMakeLists.txt`  
The PlayStation build needs PSn00bSDK, see `platforms/psx/CMakeLists.txt`  
The Nintendo 64 build needs the mips64-elf toolchain and libdragon, see `platforms/n64/CMakeLists.txt`  
The PSP build needs the pspdev toolchain, see `platforms/psp/CMakeLists.txt` (pspdev has no Windows build, so on Windows it is built from WSL)  
The Vita build needs VitaSDK, see `platforms/vita/CMakeLists.txt`  
The Nintendo Switch build needs devkitA64 and libnx, see `platforms/switch/CMakeLists.txt`  
The Wii and GameCube builds need devkitPPC and libogc, see `platforms/ogc/CMakeLists.txt`  
The Wii U build needs devkitPPC, wut and devkitPro's wiiu-sdl2, see `platforms/wiiu/CMakeLists.txt`  
The PlayStation 3 build needs ps3dev with PSL1GHT built into it, see `platforms/ps3/CMakeLists.txt`. ps3dev only runs on Linux and macOS: on Windows `build_releases.py` runs that build in WSL, from the Linux toolchain in `--ps3dev`  
The PlayStation 2 build needs ps2dev with its SDL2, see `platforms/ps2/CMakeLists.txt`. On Windows its release is a 32 bit build that leaves out the MinGW DLLs its compiler needs (libgcc_s_dw2-1, libgmp-10, libisl-23, libmpc-3, libmpfr-6, libiconv-2, libwinpthread-1 and libzstd): copy MSYS2's 32 bit (mingw32) ones next to every program in it, or it fails with 0xc000007b  
The browser build needs Emscripten, see `platforms/web/CMakeLists.txt`  
The MS-DOS build needs DJGPP, see `platforms/dos/CMakeLists.txt`


## Credits
Mazethingie was created by Willems Davy.
