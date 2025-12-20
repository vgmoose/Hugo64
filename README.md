# Hugo64
Hugo64 is an N64 homebrew port of a TurboGrafx-16/PC Engine emulator named Hu-Go! (WIP)

The code in this repo is a stiching-together of the PSP port of Hugo64 (PSP-Hugo) and the original Hu-Go! linux codebase.

## Building
To compile:

1. Setup a [libdragon](https://libdragon.dev) dev environment
2. (Optional) Place your .pce rom in `./filesystem/target.pce`
3. Run `make -f Makefile.n64`

If successful, you should have a `hugo64.n64` file in the root directory. This can be booted in [ares](https://ares-emu.net) or on hardware via [SummerCart64](https://summercart64.dev).

**TODO:** Add support for choosing .pce roms from the filesystem directly.

## Performance
HuCard ROMs are supported, but CD support is not yet implemented. Most games currently lag due likely due to inefficiencies in the N64 drawing logic, or the main emulation loop.

The emulator currently runs at about ~25% of full speed in Galaga '90. I'm new to N64 development, so please feel free to build on this repo and add new features or improve performance!

## Download
There is no stable release yet, but you can download the latest WIP builds from this [nightly link](https://nightly.link/vgmoose/Hugo64/workflows/build/main).

Also included is a build of N64FlashcartMenu with `.pce` launching support added in, if the `hugo64.z64` file is copied to `/menu/emulators` on SD.

## Credits
Hugo64 is licensed under the GPLv2. See each individual credits of the original ports below for more details.

### PSP-Hugo Credits
Upstream repo: https://github.com/TheMrIron2/PSP-Hugo

PSP-Hugo was ported by Ludovic Jacomme - zx81.zx81@gmail.com

<details>
<summary>Original README Thanks</summary>

```
Hu-Go is a multi-platform PC Engine/TurboGrafx-16 emulator. PSP-HUGO is a port of the then-latest HUGO version.

PSP-Hugo was ported by Ludovic Jacomme - zx81.zx81@gmail.com
Homepage: http://zx81.zx81.free.fr

IRDA-Joystick: Buzz - http://buzz.computer.free.fr (Source code to IRDA is available in contrib/)

Special thanks to Nicholas C. for "his support and kindness" (as per PSP-HUGO README.txt).
```
</details>

### Original Hugo Credits
Upstream repo: https://github.com/rofl0r/hugo

Hu-Go! PC Engine emulator 2.12, fixed for modern linux, updated by Zeograd.

<details>
<summary>Original README Intro</summary>

```
Hi everyone, Welcome to the Hu-Go! documentation.
I (Zeograd) am not really the author of this program. I discovered
sources of a PC Engine emulator at Bero's Homepage
(http://www.geocities.co.jp/Playtown/2004/)

Plus improvements at Hmmx's Homepage
(formerly, http://www.geocities.co.jp/SiliconValley/7052/).

Hmmx made XPCE (for DirectX) but I've been interested in continuing
their work under DOS and voila, you've got another emulator available
to burn your keyboard playing all night with great PCE games ;)

This one is free and you've got access to sources as Bero did with his
work. I'd like people interested in making a good emulator for free to
contact me to talk about what is missing in Hu-Go!. Don't hesitate
answering the poll on my webpage or filling the forum you can find there.
```
</details>

<details>
<summary>Original Special thanks</summary>

```
-- Bacon boy 99 (Ex-Planet Rom webmaster, the former logo,
    having sent me some Cds and in fact, lots of things)
-- Ixion for the lots of bugs/improvements he worked on recently
-- Blake- for the bugs he fixed while doing his pce emu on gp32
-- ]pit[ for all his help (among all the new logo and banners)
-- Nyef for all the infos he gave me on CD emulation
-- Lester Barrows for his help on the linux code (notably, pad support from
            his work)
-- Bt Garner (ideas, lots of stuff including hosting my site now, ...)
-- Ishan (ex Vlendr'it) for the mailing list, tweak mode tests, finding
    nice code resources on the web and scanline mode
-- TOZTWO for the nice HTML doc
-- Tormod Tjaberg for the MP3 length detection code
-- fixo, cools, sALTY, codemaster, Raoh, MrF, dus, Yuu and all the #emu
    dudes on IrcNet ;)
-- ElmerYud coz' he's Hu-Go! publicity manager ^_^
-- tAGGY for two nice pictures
-- SirJaguar, Nico, Ded, ZePoulpe, Leto_II, Ziller, Readiosys and guys on
    #utopiasoft or #nec4ever
-- Dirk Steven (EAGLE is really very nice)
-- Dave Shadoff (TGSIM and TGSIMGPP, longs mails and lots of ideas,
    author of the little rom included, very nice guy)
-- Marat Fayzullin (BASE SOURCE for 6502)
-- Bero (Additional SOURCE)
-- Hmmx (More additional SOURCE)
-- DJ Delorie (DJGPP, what a great thing!)
-- Shawn Hargreaves (ALLEGRO is great)
-- David Michel (MAGIC ENGINE is still the best emu!!!, futhermore he's
    very friendly and fair-play. Also the Author of the Magic Kit which
    allow you to create your own PC Engine games)
-- The info-zip group for making unzipping easy (sometimes ^_^)

-- Zophar domain (www.zophar.net)
-- Jens Christian Restemeier (DOCS)
-- Joe LoCicero (DOCS)
-- David Woodford (DOCS)
-- Videoman (DOCS)
-- Charles W Sandmann (CWSDPMI, this program is under GPL license and you
    can get the source at http://www.delorie.com/djgpp/ )
-- Markus F.X.J. Oberhumer & Laszlo Molnar (contribution to UPX, an
    excellent EXE-packer used in this release)

Diverse thanks:
-- Bouli (www.multimania.com/booemu/
            arcades.le-village.com/megrom/)
    for using Hu-Go! for his screenshots ;)
-- Michael Sheldows (www.homestead.com/sheldows)
    for trying to port Hu-Go! to a new OS of his own
-- Mr Iceberg (www.multimania.com/pceaudit)
    for offering a PCE ROM manager based on FPCEID

      .  ___   ____                _________           ___
       .|  `|_|   `| ___ ___  __ .|    ____/ _______ .|  `|
     .:|     _     ||  `|  `|(__)|    (_  `|/   _  `\|____/:.
...:::||____|:|____||_______/::::\_________/\_______/(____)::::...
      `-*-- -  -   -    -      -            -              ^cls

```
</details>