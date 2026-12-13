SJ_port {version} - Spelljammer: Pirates of Realmspace, native on Windows
======================================================================

An unofficial port of the 1992 DOS game by SSI and Cybertech. It plays the
whole game from the title screen to the endings, natively on Windows 10 and
11 (64-bit), without DOSBox.

YOU NEED THE ORIGINAL GAME
SJ_port contains none of the original game's files. Buy and install
"Spelljammer: Pirates of Realmspace" from GOG first. The port is made and
tested for the GOG release.

HOW TO PLAY
1. Unzip this folder somewhere you can write to, for example
   Documents\SJ_port. Not into the GOG game's folder.
2. Start sjport.exe.
3. It finds the GOG installation by itself. If it cannot, it asks for the
   folder: choose the GOG folder of Spelljammer or its GAME\SPELLJAM folder.
   It remembers the choice.

Alt+Enter toggles full screen. Closing the window quits at once without
saving. Music and sound play through Windows' default audio device.

YOUR SAVES
Everything the port writes goes into the folder SJ_port_data beside
sjport.exe. It never changes the GOG installation. Its saves are its own: it
does not load the DOS game's saves, and its saves are not made for the DOS
game to load.
To keep your saves when you update the port, keep SJ_port_data.

HOW IT DIFFERS FROM THE DOS GAME
See DEVIATIONS.md.

FILES
sjport.exe              the game
SDL3.dll                SDL3 3.4.18 (zlib licence: SDL3-LICENSE.txt)
nukedopl3.dll           Nuked-OPL3 1.8, the music's sound chip emulator
                        (LGPL-2.1-or-later: nukedopl3-LICENSE.txt; its source
                        is in the repository's third_party/nuked-opl3/ folder,
                        and this DLL can be replaced by one rebuilt from it)
LICENSE                 CC0 1.0, for SJ_port's own code only
NOTICE.md               legal notice
DEVIATIONS.md           how the port differs from the DOS game

SJ_port is not affiliated with SNEG, Wizards of the Coast, SSI or Cybertech.
Dungeons & Dragons and Spelljammer are trademarks of Wizards of the Coast LLC.
Source and issues: {repo_url}
