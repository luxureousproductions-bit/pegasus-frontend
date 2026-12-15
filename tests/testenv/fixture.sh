#!/bin/bash
# Pegasus X test environment: a small library that has every kind of source
# Pegasus X reads, so they can be checked working together.
#   $1: the folder to make it in
# Makes:
#   storage/ES-DE ............ an ES-DE setup (settings, a gamelist, art)
#   storage/ROMs/snes, gba ... its ROMs folder (snes has a gamelist and art)
#   MyGames/Nintendo 64 ...... a ROM folder without metadata, named the usual way
#   MyGames/switch2, switch .. Nintendo Switch 2 (.nup) and Nintendo Switch
#   MyGames/psx .............. a ROM folder with a gamelist.xml of its own and
#                              a two-disc game (.cue/.bin + .m3u); its empty
#                              Extra/ gets a game after the first start
#   genres, for Library > Genres: Platform (Super Mario World) and platform
#   (Crash Bandicoot), Shoot'em Up (Metroid Prime) and Shoot’em Up (Wind
#   Waker, a curly apostrophe): two genres of two spellings each; and Action
#   (A Link to the Past, in ES-DE's gamelist), a genre of one game
#   Pegasus/gamecube ......... a folder with a Pegasus metadata file
#   storage/ROMs/metadata.pegasus.txt  your own file for a game ES-DE has too
#   home/.config/pegasus-frontend/game_dirs.txt (Pegasus/gamecube, storage/ROMs)
set -euo pipefail
T="$1"
S="$T/storage"
rm -rf "$T"
mkdir -p "$S/ES-DE/settings" "$S/ES-DE/gamelists/snes" "$S/ROMs/snes" "$S/ROMs/gba" \
         "$T/MyGames/Nintendo 64" "$T/MyGames/psx/media" "$T/MyGames/psx/Extra" "$T/Pegasus/gamecube" \
         "$T/home/.config/pegasus-frontend"

# a picture with a label (ImageMagick)
pic() {  # file size color label (the label left out if ImageMagick can't draw text)
    mkdir -p "$(dirname "$1")"
    convert -size "$2" "xc:$3" -fill white -gravity center -pointsize 34 -annotate 0 "$4" "$1" 2>/dev/null \
        || convert -size "$2" "xc:$3" "$1"
}
rom() { head -c 2048 /dev/urandom > "$1"; }

# -- ES-DE ------------------------------------------------------------------------
cat > "$S/ES-DE/settings/es_settings.xml" <<XML
<?xml version="1.0"?>
<string name="ROMDirectory" value="$S/ROMs" />
<string name="MediaDirectory" value="" />
<bool name="ShowHiddenGames" value="true" />
XML
for g in "Super Mario World (USA)" "The Legend of Zelda - A Link to the Past (USA)" "Chrono Trigger (USA)"; do
    rom "$S/ROMs/snes/$g.sfc"
done
cat > "$S/ES-DE/gamelists/snes/gamelist.xml" <<'XML'
<?xml version="1.0"?>
<gameList>
  <game>
    <path>./Super Mario World (USA).sfc</path>
    <name>Super Mario World</name>
    <desc>Mario and Yoshi in Dinosaur Land. (from the ES-DE gamelist)</desc>
    <developer>Nintendo EAD</developer>
    <publisher>Nintendo</publisher>
    <genre>Platform</genre>
    <releasedate>19901121T000000</releasedate>
    <players>2</players>
  </game>
  <game>
    <path>./The Legend of Zelda - A Link to the Past (USA).sfc</path>
    <genre>Action</genre>
  </game>
  <game>
    <path>./Chrono Trigger (USA).sfc</path>
    <name>Chrono Trigger</name>
    <desc>A time-travel RPG. (from the ES-DE gamelist)</desc>
  </game>
</gameList>
XML
M="$S/ES-DE/downloaded_media/snes"
pic "$M/covers/Super Mario World (USA).png" 400x560 "#c33" "SMW cover"
pic "$M/screenshots/Super Mario World (USA).png" 512x448 "#36c" "SMW screenshot"
pic "$M/marquees/Super Mario World (USA).png" 600x200 "#fb0" "SMW logo"
pic "$M/3dboxes/Super Mario World (USA).png" 420x560 "#933" "SMW 3D box"
pic "$M/physicalmedia/Super Mario World (USA).png" 400x300 "#777" "SMW cart"
pic "$M/screenshots/Chrono Trigger (USA).png" 512x448 "#396" "CT screenshot"
rom "$S/ROMs/gba/Metroid Fusion (USA).gba"

# -- a ROM folder without metadata ---------------------------------------------------
rom "$T/MyGames/Nintendo 64/Mario Kart 64 (USA).z64"
rom "$T/MyGames/Nintendo 64/Star Fox 64 (USA).z64"
# its own art, ES-DE's folder names (some spelled differently), the same name for every kind
N="$T/MyGames/Nintendo 64/media"
pic "$N/covers/Mario Kart 64 (USA).png" 400x280 "#c33" "MK64 cover"
pic "$N/3D Boxes/Mario Kart 64 (USA).png" 420x300 "#933" "MK64 3D box"
pic "$N/screenshot/Mario Kart 64 (USA).png" 640x480 "#36c" "MK64 screenshot"
pic "$N/wheel/Mario Kart 64 (USA).png" 600x200 "#fb0" "MK64 logo"
pic "$N/fanart/Mario Kart 64 (USA).png" 1280x720 "#393" "MK64 fan art"
# Pegasus' own layout: media/<game>/<kind>
pic "$N/Star Fox 64 (USA)/boxFront.png" 400x280 "#339" "SF64 boxFront"
pic "$N/Star Fox 64 (USA)/screenshot.png" 640x480 "#933" "SF64 screenshot"

# -- Nintendo Switch 2 (.nup, Pegasus X's own system) next to Nintendo Switch ---------------
# (both take .nup: a Switch game with its Switch 2 update stays in the switch folder)
mkdir -p "$T/MyGames/switch2" "$T/MyGames/switch"
rom "$T/MyGames/switch2/Donkey Kong Bananza.nup"
rom "$T/MyGames/switch/Super Mario Odyssey.nsp"
rom "$T/MyGames/switch/Super Mario Party Jamboree.nup"

# -- a ROM folder with its own gamelist.xml and a two-disc game ----------------------------
for d in 1 2; do
    rom "$T/MyGames/psx/Final Fantasy VII (USA) (Disc $d).bin"
    printf 'FILE "Final Fantasy VII (USA) (Disc %s).bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n' "$d" \
        > "$T/MyGames/psx/Final Fantasy VII (USA) (Disc $d).cue"
done
printf 'Final Fantasy VII (USA) (Disc 1).cue\nFinal Fantasy VII (USA) (Disc 2).cue\n' > "$T/MyGames/psx/Final Fantasy VII (USA).m3u"
rom "$T/MyGames/psx/Crash Bandicoot (USA).chd"
pic "$T/MyGames/psx/media/crash.png" 400x400 "#e70" "Crash (gamelist image)"
# files with a psx extension in its art folders: art, never games
rom "$T/MyGames/psx/media/Crash Bandicoot (USA).zip"
mkdir -p "$T/MyGames/psx/skraper/box2d"
rom "$T/MyGames/psx/skraper/box2d/Crash Bandicoot (USA).zip"
cat > "$T/MyGames/psx/gamelist.xml" <<'XML'
<?xml version="1.0"?>
<gameList>
  <game>
    <path>./Crash Bandicoot (USA).chd</path>
    <name>Crash Bandicoot</name>
    <desc>From the folder's own gamelist.xml.</desc>
    <genre>platform</genre>
    <image>./media/crash.png</image>
  </game>
</gameList>
XML

# -- a folder with Pegasus metadata ---------------------------------------------------------
rom "$T/Pegasus/gamecube/Metroid Prime (USA).iso"
rom "$T/Pegasus/gamecube/Wind Waker (USA).iso"
cat > "$T/Pegasus/gamecube/metadata.pegasus.txt" <<'TXT'
collection: GameCube
shortname: gc
extensions: iso
launch: dolphin-emu -b -e "{file.path}"

game: Metroid Prime
file: Metroid Prime (USA).iso
description: Written in a Pegasus metadata file.
genre: Shoot'em Up

game: Wind Waker (USA)
file: Wind Waker (USA).iso
genre: Shoot’em Up
TXT

# -- your own file and an import both list a game --------------------------------------------
# (Chrono Trigger is in ES-DE's gamelist too): your own file has to win. Its
# path sorts after the Pegasus X folder's imports, which used to make the
# import win
cat > "$S/ROMs/metadata.pegasus.txt" <<'TXT'
collection: My SNES picks
files: snes/Chrono Trigger (USA).sfc

game: Chrono Trigger (my own file)
file: snes/Chrono Trigger (USA).sfc
description: Written in my own metadata file: it wins over the ES-DE import.
TXT

printf '%s\n%s\n' "$T/Pegasus/gamecube" "$S/ROMs" > "$T/home/.config/pegasus-frontend/game_dirs.txt"

# -- a second storage (an SD card), for Settings > Game directory > a system > Folders ---------
#   sdcard/ROMs/snes ......... one more SNES folder (Super Mario World has the same file name
#                              as the one in storage/ROMs/snes)
#   sdcard/Mixed/snes, gba ... a folder with two systems' folders in it
#   sdcard/Others/gba, psx ... a folder with only other systems' folders
#   storage/ROMs/snes/extras . a folder inside a listed one
SD="$T/sdcard"
mkdir -p "$SD/ROMs/snes" "$SD/Mixed/snes" "$SD/Mixed/gba" "$SD/Others/gba" "$SD/Others/psx" "$S/ROMs/snes/extras"
rom "$SD/ROMs/snes/Super Metroid (USA).sfc"
rom "$SD/ROMs/snes/Super Mario World (USA).sfc"
rom "$SD/Mixed/snes/Donkey Kong Country (USA).sfc"
rom "$SD/Mixed/gba/Golden Sun (USA).gba"
rom "$SD/Others/gba/Advance Wars (USA).gba"
rom "$SD/Others/psx/Spyro the Dragon (USA).chd"
echo "Fixture ready in $T"
