# Changelog

All notable changes to the `apollo-ps4` project will be documented in this file. This project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]()

---

## [v2.5.0](https://github.com/bucanero/apollo-ps4/releases/tag/v2.5.0) - 2026-12-25

### Added

* LAN Save Sharing (Network Tools): copy saves between Apollo apps on the same network (PS2, PS3, PS4, PSP, Vita and Dreamcast)
  - "LAN Save Sharing: Start host mode" shares this system's PS4 saves (HDD and USB), and the PS2, PS1 and DC saves in its virtual memory cards, with the other Apollo apps, and shows the host's IP address
  - "LAN Save Sharing: Connect to a host" finds the hosts on the network, and lists the host's PS4, PS2, PS1 and DC saves to download, like the Online Database
* Apply cheat codes to saves inside Virtual Memory Cards (PS1, PS2, Dreamcast)
  - New `Apply Changes` option on VMC saves
  - Codes that target a different save file of the same game are disabled
  - Dreamcast saves are matched to their patches by file name (`dctitleid.txt`)
* Hex Edit saves inside Virtual Memory Cards (PS1, PS2, Dreamcast)
  - Dreamcast VMS CRC is updated when it was valid before the edit
* Dreamcast saves on the Online Database (`.VMI/.VMS`), downloaded to `DC/SAVEDATA/`
* Online Database and FTP backups: press the touchpad to filter the list by platform (All, PS4, PS2, PS1, DC). The filter is remembered.
* Footer help shows the touchpad on save lists
  - The touchpad selects saves on the Trophies, USB, HDD and Virtual Memory Card lists, and filters the Online Database
* USB Saves source picker, with "USB Saves Source" set to `Auto-detect` (the default)
  - When several USB drives (or Fake USB) are found, USB Saves asks which one to open; with one, it opens directly
  - Refresh (`SQUARE`) asks again, and the source in use is shown next to the save count (e.g. `12 Saves (USB 1)`)
* Localization:
  - Add Turkish translation
* Apollo Patch Engine v3.0.2
  - Fix BSD `xor()` and `set [var]:` writing values with their bytes reversed
  - Python: `int.from_bytes()` and `int.to_bytes()` support the `'big'` byte order, and `from_bytes()` reads values larger than 64 bits
  - Fix MicroPython slices with very large bounds, `int.to_bytes()` with length `0`, and `zlib` running out of memory on large data
  - Files that fail to write (e.g. a full drive) are reported as an error, instead of a success

### Fixed

* Dreamcast VMU cards on the HDD didn't open
* Crash when listing a PS2 VMC with a save whose `icon.sys` has an invalid title line break (e.g. No One Lives Forever)
* PS1 and Dreamcast VMC changes that fail to save are reported, and kept to retry, instead of being lost
* PS2 VMC read errors during PSV/PSU export or save delete are reported as failures, instead of an incomplete export or a reported success
* Title IDs using `P` as separator (e.g. `SCPSP10052`) on PS1 and PS2 VMCs
* Hex Editor no longer opens empty files
* Centered text with button icons, such as the footer help, was shifted to the right
* Older HDD saves without the `sdimg_` prefix couldn't be mounted
* FTP and Online Database URLs are shown on screen without the user name and password

### Misc

* Text is drawn from a single font texture (atlas), for faster screen updates
* Add missing translation strings (`Open`, `Filter`, `Apply Changes`, `Error! Couldn't save changes to:`, LAN Save Sharing)

---

## [v2.4.0](https://github.com/bucanero/apollo-ps4/releases/tag/v2.4.0) - 2026-10-17

### Added

* Manage Dreamcast Virtual Memory Card images (VMU)
  - Supports `.BIN` and external formats (`.DCM`, `.VMU`)
  - List, import, export, and delete DC saves inside VMU images
  - Import/Export - Supported formats: `.VMI/VMS`, `.DCI`
* Render PS2 3D icons properly (PS2 VMCs)
* Apollo Patch Engine v3.0.0
  - MGS Peace Walker decryption support for PSP saves.
  - Fletcher-16 and Fletcher-32 checksums.
  - New `[SW:]`, `[BSD:]`, `[LE:]` and `[BE:]` title prefixes, which can be combined.
  - Save Wizard lines inside BSD scripts.
  - Fix Several BSD byte-order bugs.
  - Fix MicroPython `struct.pack_into` bug on 32-bit targets.
  - Parser fixes for tabs and for unreadable `set pointer` arguments.

### Fixed

* Fixed bulk save export on PS1 memcards.
* PS2 single save format fixes. (AR Max, CodeBreaker, PSU, XPS)
* Fixed minor PS1 memcard issues.
* Fixed a bug when reloading a virtual memcard after an update.

### Misc

* Add missing translation strings.

---

## [v2.3.2](https://github.com/bucanero/apollo-ps4/releases/tag/v2.3.2) - 2026-04-26

### Added

* Bulk FTP upload support for PS4 saves
  - Upload multiple saves to FTP server in a single operation
* Improve `param.sfo` resigning process for PS4 saves
  - Update PSID HMAC signature
* Localization support
  - New languages: Chinese (Simplified), Chinese (Traditional), Korean
* New cheat codes
  - Crisis Core: Final Fantasy VII: Reunion
  - Tales of Berseria Remastered
* Custom save decryption support
  - Castle Crashers Remastered
  - Crisis Core: Final Fantasy VII: Reunion
  - Final Fantasy Pixel Remaster
  - Tales of Berseria Remastered
* Custom save decompression support
  - Dying Light 2
  - Final Fantasy Pixel Remaster
* Custom checksum support
  - Castle Crashers Remastered
  - Crisis Core: Final Fantasy VII: Reunion
  - Death Stranding
  - Dying Light 2
  - Far Cry 5
  - Resident Evil 5 (PS4)
  - Tales of Berseria Remastered
  - Tales of Symphonia Remastered

### Misc

* Apollo Patch Engine v2.0.4
  - Add `des3_ecb`, `hmac_sha256` support
  - Fix `offzip` decompression bug
* Use mbedTLS library for cryptographic operations (AES, HMAC, SHA1, SHA256)
  - Remove polarSSL dependency

---

## [v2.3.0](https://github.com/bucanero/apollo-ps4/releases/tag/v2.3.0) - 2026-02-22

### Added

* Apollo Patch Engine v2.0.2
* Add Python scripting support
  - Run custom Python scripts on the console (for save-game editing)
  - Add `apollo` module for Python scripts to interact with Apollo's features
* Add Hex Search option to Hex Editor
* Localization:
  - Add German translation
  - Add Korean font
* New cheat codes
  - Like a Dragon: Pirate Yakuza in Hawaii
  - Prince of Persia The Lost Crown
* Custom save decryption support
  - L.A. Noire
  - Monster Hunter World
  - Nioh 2
* Custom save decompression support
  - Like a Dragon: Pirate Yakuza in Hawaii
  - Prince of Persia The Lost Crown
  - The Legend of Heroes: Trails of Cold Steel IV
* Custom checksum support
  - The Legend of Heroes: Trails beyond the Horizon
  - The Legend of Heroes: Trails from Zero
  - The Legend of Heroes: Trails of Cold Steel IV
  - The Legend of Heroes: Trails through Daybreak
  - The Legend of Heroes: Trails through Daybreak II
  - The Legend of Heroes: Trails to Azure

---

## [v2.2.4](https://github.com/bucanero/apollo-ps4/releases/tag/v2.2.4) - 2025-11-02

### Added

* Localization support
  - Auto-detect system language setting
  - Languages: English, Greek, Italian, Japanese, Portuguese, Russian, Spanish
* Show save details window for items in Online DB (`Triangle` button)
* Improved ARMax PS2 save-game conversion to `.PSV`
* New cheat codes
  - Bleach Rebirth of Souls
* Custom encryption support
  - Dark Souls Remastered (AES CBC)
  - Dragon Ball Z Xenoverse 2 (AES CTR)
  - Resident Evil 4: Remake (Blowfish CBC)
* Custom checksum support
  - Dark Souls Remastered
  - Dragon Ball Z Xenoverse 2
  - Resident Evil 4: Remake

### Misc

* Updated Apollo Patch Engine to v1.4.0
  - Update custom mod tags
  - Support multiple mod options per line
  - Add AES CTR, Blowfish CBC encryption
  - Add DBZ Xenoverse 2 custom checksum

---

## [v2.2.0](https://github.com/bucanero/apollo-ps4/releases/tag/v2.2.0) - 2025-04-30

### Added

* FTP Server support (Saves Cloud Backup)
  - Zip, Upload, and backup saves to a user-defined FTP server
  - List, Download, and restore saves from a user-defined FTP server
  - Backup PS1, PS2, and PS4 saves
* Bulk management support for encrypted saves (USB)
* Improved `Copy save to HDD` option
* Settings Menu:
  - Added `FTP Server URL` option
  - Added selector option (`FTP/Online DB`) for save-game downloads
* Improved `.zip` filename generation for save exporting
* New cheat codes
  - Lunar 1 Remastered
  - Lunar 2 Remastered
  - Metaphor: ReFantazio
  - Resident Evil 7: Biohazard
* Custom checksum support
  - Lunar 1 Remastered
  - Lunar 2 Remastered
  - Resident Evil 7: Biohazard

### Fixed

* Fixed `app.db` rebuild process on 11.00+ FW

### Misc

* Updated SSL library to mbedTLS v2.16.12
* Updated Apollo Patch Engine to v1.3.0
  - Add `djb2` hash function
  - Add tag support for user-selected options on `.savepatch` files
    - E.g., `{ZZ}val=name;03E7=999 gold;...;270F=9999 gold{/ZZ}`
    - Support for SaveWizard and BSD codes with multiple options
* Updated save data mount process

---

## [v2.0.0](https://github.com/bucanero/apollo-ps4/releases/tag/v2.0.0) - 2024-12-22

### Added

* Complete PS4 firmware support (works on all FWs) - thanks to @hzhreal / @Team-Alua
  - Firmware agnostic
  - No need for GoldHEN or ps4debug payload
* Trophy management
  - List, mount, and export trophies
  - Fake XMB trophies lock/unlock
  - Trophy set export and backup
  - Remove trophy sets
* Delete PS4 save-games
* Show date/time of last save-game modification

---

## [v1.7.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.7.0) - 2024-11-16

### Added

* Manage PS1 Virtual Memory Card images (VMC)
  - Supports `.VM1` and external formats (`.MCR`, `.VMP`, `.BIN`, `.VMC`, `.GME`, `.VGS`, `.SRM`, `.MCD`)
  - List, import, export, and delete PS1 saves inside VMC images
  - Import - Supported formats: `.MCS`, `.PSV`, `.PSX`, `.PS1`, `.MCB`, `.PDA`
  - Export - Supported formats: `.MCS`, `.PSV`, `.PSX`
* Online DB: added PS1 saves listing

### Fixed

* Updated Apollo Patch Engine to v1.1.2
  - Fixed SW Code search bug when bytes are not found

---

## [v1.6.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.6.0) - 2024-11-02

### Added

* 7.0x/8.0x/8.5x/9.0x/9.5x/10.50/10.7x firmware support (thanks to @BestPig)
  - GoldHEN or ps4debug payload is required
* Manage PS2 Virtual Memory Card images (VMC)
  - Supports PS2 MemCard images, ECC and non-ECC (`.PS2`, `.VM2`, `.CARD`, `.VMC`)
  - List, import, export, and delete PS2 saves inside VMC images
  - Import - Supported formats: `.PSU`, `.PSV`, `.XPS`, `.MAX`, `.CBS`, `.SPS`
  - Export - Supported formats: `.PSU`, `.PSV`
* Online DB: added PS2 saves listing
* Save sorting option by Type (PS4/PS2/VMC)
* Add Debug Log option in Settings (on/off)

### Misc

* Updated Apollo Patch Engine to v1.1.0
  - Improve code parsing
  - Improve SW Code Type 3 (Subtype 3/7/B/F)
  - Improve SW Code Type 4 (Subtype 4/5/6/C/D/E)
  - Add AES CBC encryption command (`aes_cbc(key, iv)`)

---

## [v1.4.5](https://github.com/bucanero/apollo-ps4/releases/tag/v1.4.5) - 2024-06-29

### Added

* 9.60/10.00/10.01 firmware support (thanks to @BestPig)
  - GoldHEN payload is required
* New cheat codes
  - Shin Megami Tensei V
* Custom save decryption support
  - Shin Megami Tensei V (AES-ECB)
* Custom checksum support
  - Shin Megami Tensei V (SHA1)

---

## [v1.4.4](https://github.com/bucanero/apollo-ps4/releases/tag/v1.4.4) - 2024-05-25

### Added

* 11.00 firmware support (thanks to @LightningMods @SocraticBliss)
* New cheat codes
  - Like a Dragon: Ishin!
  - Unicorn Overlord
* Custom save decryption support
  - Like a Dragon: Ishin!
  - Metal Gear Solid 5: Ground Zeroes
  - The Last of Us: Part II
  - Uncharted: Drake's Fortune Remastered
  - Uncharted 2: Among Thieves Remastered
  - Uncharted 3: Drake's Deception Remastered
  - Uncharted 4: A Thief's End
  - Uncharted: The Lost Legacy
* Custom checksum support
  - Dead Rising
  - Like a Dragon: Ishin!
  - Strider
  - The Last of Us: Part II
  - Uncharted: Drake's Fortune Remastered
  - Uncharted 2: Among Thieves Remastered
  - Uncharted 3: Drake's Deception Remastered
  - Uncharted 4: A Thief's End
  - Uncharted: The Lost Legacy

### Fixes

* Patch Code fixes
  - Metal Gear Solid 5: The Phantom Pain

### Misc

* Updated Apollo Patch Engine to v1.0.0
  - Add `jenkins_oaat`, `lookup3_little2` hash functions
  - Add `camellia_ecb` encryption
  - Add RGG Studio decryption (PS4)
  - Add Dead Rising checksum
  - Fix SaveWizard Code Type D issue with `CRLF` line breaks
  - Changed BSD command syntax for `decompress(offset, wbits)` and `compress(offset)`

---

## [v1.4.2](https://github.com/bucanero/apollo-ps4/releases/tag/v1.4.2) - 2023-12-10

### Added

* Auto-detect `X`/`O` button settings
* Network HTTP proxy settings support
* New cheat codes
  - Grand Theft Auto V
  - Metal Gear Solid 5: The Phantom Pain
* Custom decryption support
  - Metal Gear Solid 5: The Phantom Pain
* Custom checksum support
  - Grand Theft Auto V
  - Metal Gear Solid 5: The Phantom Pain
  - Shantae and the Pirate's Curse
  - Shantae: Risky's Revenge

### Misc

* Include original keystones for 116 games
* Updated audio library to `libs3m`
* Updated [`apollo-lib`](https://github.com/bucanero/apollo-lib) Patch Engine to v0.6.0
  - Add host callbacks (username, wlan mac, psid, account id)
  - Add `murmu3_32`, `jhash` hash functions
  - Add Patapon 3 PSP decryption
  - Add MGS5 decryption (PS3/PS4)
  - Add Monster Hunter 2G/3rd PSP decryption
  - Add Castlevania:LoS checksum
  - Add Rockstar checksum
  - Fix SaveWizard Code Type C
  - Fix `right()` on little-endian platforms

---

## [v1.4.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.4.0) - 2023-04-16

### Added

* Network Tools
  * URL downloader tool (download http/https/ftp/ftps links)
  * Simple local Web Server (full access to console drives)
  * Disable Web Browser history
* Hex Editor for save-data files
* On-screen Keyboard (for text input)
* Activate offline accounts with user-defined account IDs (on-screen keyboard)
* Improved internal Web Server (Online DB support)
* User-defined Online DB URL (`Settings`)
* Improved DLC rebuild (read content details from `.pkg` file)
* Explicit firmware check when importing encrypted saves

### Misc

* Updated Apollo patch engine v0.4.1
  * Skip search if the pattern was not found
  * Improve code types 9, B, D
  * Add value subtraction support (BSD)

---

## [v1.3.1](https://github.com/bucanero/apollo-ps4/releases/tag/v1.3.1) - 2023-01-08

### Added

* Show PS4 IP address when running Apollo's Web Server

### Fixed

* Copy `SAVEDATA_LIST_PARAM` value when resigning `param.sfo`
  * This fixes an issue when importing save-games from Horizon Zero Dawn, Gran Turismo Sport, Patapon, LocoRoco Remastered, and others.

### Misc

* Download application data updates from `apollo-patches` repository

---

## [v1.3.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.3.0) - 2022-12-14

### Added

* New Save Wizard codes
* Add save-game sorting options
* Add database rebuild tools
  * Rebuild `app.db`
  * Rebuild DLC database `addcont.db`
  * Fix missing "Delete" option in XMB
* Add database backup/restore
* Download Online DB save-games to HDD
* Load external saves from HDD (`/data/fakeusb/`)

### Changes

* Updated networking code to `libcurl`+`polarssl` (TLS 1.2)
* Improved Pad control handling

---

## [v1.2.2](https://github.com/bucanero/apollo-ps4/releases/tag/v1.2.2) - 2022-11-05

### Changes

* New Save Wizard codes
* Custom decryption support
  * Diablo 3
* Changed background music
* Removed unused screen settings

### Patch Engine

* Updated Apollo patch engine v0.3.0
* Improve patch error handling
* Save Wizard / Game Genie
  * Improve SW code types 9, A
  * Add SW code types 3, 7, B, C, D
* BSD scripts
  * New commands: `copy`, `endian_swap`, `msgbox`
  * New custom hash: `force_crc32`, `mgspw_checksum`
  * Support initial value for `add/wadd/dwadd/wsub`
  * Fix `md5_xor`, `sha1_xor64` custom hashing
  * Fix little-endian support for decrypters/hashes

---

## [v1.2.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.2.0) - 2022-05-05

### Added

* Local Web server (Download saves as .Zip)
* RAR, Zip, 7-Zip archive extraction (place files on `/data/`)
* 50+ Save Wizard cheat-code files (collected by @OfficialAhmed)
* Custom decryption support
  * Borderlands 3
  * Grand Theft Auto 5 (AES)
  * Resident Evil Revelations 2 (Blowfish)
* Custom checksum support
  * Alien: Isolation
  * Resident Evil Revelations 2 (SHA1)

### Fixed

* Fixed issue when cheat patch couldn't be applied

---

## [v1.1.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.1.0) - 2022-04-17

### Added

* New firmware support: 5.07, 7.51
* Improved save-game listing (game name, saves count)
* Save-game selection (`Touchpad` to select)
  * Copy/Resign selected saves (Bulk Management)
* Detect if a save couldn't be unmounted

### Fixed

* Fixed Trophy-set listing bug
* Avoid issue when removing mount patches on exit

---

## [v1.0.1](https://github.com/bucanero/apollo-ps4/releases/tag/v1.0.1) - 2022-02-02

### Fixed

* Fixed Bulk resign and copy from USB

---

## [v1.0.0](https://github.com/bucanero/apollo-ps4/releases/tag/v1.0.0) - 2022-01-30

### Added

* Encrypted save-games support
* Offline Activation with user-defined account IDs (`owners.xml`)
* Export ownership data to `.xml`

### Fixed

* Fixed inner file handling when save has sub-folders
* Fixed SaveWizard write codes

---

## [v0.8.0](https://github.com/bucanero/apollo-ps4/releases/tag/v0.8.0) - 2022-01-15

### Added

* Full-HD 1920x1080 UI rendering
* Enabled animations and screen transitions
* Import/export Keystone files

### Fixed

* Fixed file attributes when creating .Zips
* Fixed Online DB links

### Misc

* Project updated to Open Orbis SDK v0.5.2

---

## [v0.7.0](https://github.com/bucanero/apollo-ps4/releases/tag/v0.7.0) - 2022-01-05

### Added

* 9.00 firmware support
* New Save Wizard codes
* Improved graphics library (SDL2 lib by cpasjuste)

### Fixed

* Fixed save-mount patches for 9.00 (thanks to GRModSave_Username)

---

## [v0.6.0](https://github.com/bucanero/apollo-ps4/releases/tag/v0.6.0) - 2022-01-01

### Added

* Automatic Save-mounting patches (GoldHEN or ps4debug required)
  * Supported FWs 5.05, 6.72, 7.02, 7.5x
* Offline Account activation
* Show Parental security passcode
* Save Keystone fingerprint dump

### Fixed

* Fixed font rendering issue

---

## [v0.5.0](https://github.com/bucanero/apollo-ps4/releases/tag/v0.5.0) - 2021-12-22

First public beta release.
