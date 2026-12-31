# Third-party notices

## Phone application

[ViceGarage v0.6.0, src/app.luau](https://github.com/vicegarage/vicegarage/blob/v0.6.0/src/app.luau)
by ViceGarage (2026), [MIT](https://github.com/vicegarage/vicegarage/blob/v0.6.0/LICENSE).
`src/scripts/BirdID.luau` retains the license and adapts the two-hand
phone display, render target lifecycle, button suppression, keyboard bindings,
text fitting, app tile and launch polling. The app uses the runner's VISE
UI kit, [phone_app.screen_pixels](https://github.com/letilav0/VISE/blob/v1.1.0/scripts/lib/phone_app.luau)
for the clipped view, and the snapshot loop adapted from [VISE 1.1.0 world_helpers](https://github.com/letilav0/VISE/blob/v1.1.0/scripts/lib/world_helpers.luau).
The model identifiers come from [VISE ped_catalog_data.hpp](https://github.com/letilav0/VISE/blob/v0.9.5/plugins/vise-menu/src/ped_catalog_data.hpp),
derived from [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) under the MIT license below.

## Phone fonts

The supplemental Bird ID glyph atlas uses subsets of Noto Sans Medium
and Noto Sans CJK SC Medium under the [SIL Open Font License 1.1](assets/fonts/GBW-Glyphs-OFL.txt).
Keep that notice with copies of the atlas. [Font sources and versions](assets/fonts/FontSources.md)
identify both typefaces. The game supplies the native HUD and menu fonts.

## VISE

The Bird ID Home companion in `src/phone/GBWHome15.cpp` adapts the phone binding lookup and UI lock protocol from [VISE 1.1.0 game_ui.cpp](https://github.com/letilav0/VISE/blob/v1.1.0/core/src/game_ui.cpp). The [VISE MIT license](src/progress/LICENSE-VISE.txt) covers this code.

The native Progress companion in `src/progress` uses the [VISE 1.1.0 SDK](https://github.com/letilav0/VISE/tree/v1.1.0/sdk/include) and selected [VISE 1.2.0 stream helpers](https://github.com/letilav0/VISE/tree/v1.2.0/plugins/vise-vfs/src). The original license is in `src/progress/LICENSE-VISE.txt`.

The VISE interfaces and TLS mapping in src/common/BirdTls.h reference [VISE 0.9.5](https://github.com/letilav0/VISE/tree/v0.9.5) and [ViceHook](https://github.com/ACDevkit/ViceHook).

MIT License

Copyright (c) 2026 letilav0

Copyright (c) 2026 Ethan Aldrich

Copyright (c) 2026 ACDevkit and the Kerosene contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Native signatures

The typed subset in src/common/Bindings.h adapts ScriptHook VI NativeDB signatures
from [modpapi/scripthook-vi](https://github.com/modpapi/scripthook-vi) via the
0.13 SDK under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The wrappers use VISE native catalog identifiers.

## Field recordings

[XC476785](assets/audio/kingfisher/XC476785.md) © Marie-Lan Taÿ Pamart and
[XC758306](assets/audio/kingfisher/XC758306.md) © Jairam Vijayan. The WAV excerpts
and embedded edits remain under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
The linked notes document sources, edits, dates and original checksums. Retain
these notes with the recordings. No endorsement is implied.

## Local inputs

The local name list used with vicerpf includes entries from
[GTA6-StringsDatabase](https://github.com/OpenVI-CE-Team/GTA6-StringsDatabase)
by OpenVI-CE. The name list is a separate build input.

The game, VODKA, VISE, vicerpf, Python dependencies and Zig have separate
terms. This source distribution contains no extracted game models, textures,
animation clips, map tables or reference photographs. Locally generated game
content is outside the project's software license. Keep local builds private.

## Grey Nightjar

[XC815589 by Tiantian Zhao 赵天天](https://xeno-canto.org/815589), Nanjing, 2023. [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). Noncommercial use only. [Edits and credit](assets/audio/nightjar/XC815589.md).

## Chinese Blackbird field recordings

Chinese Blackbird recordings © Bo Shunqi 薄顺奇. Songs include [Shanghai Zoo XC1180530](assets/audio/blackbird/XC1180530.md), [Kunming XC1172794](assets/audio/blackbird/XC1172794.md), [Songjiang XC1174967](assets/audio/blackbird/XC1174967.md) and [Minhang XC1104727](assets/audio/blackbird/XC1104727.md). The three alarm excerpts come from [Haiwan Forest Park XC1136970](assets/audio/blackbird/XC1136970.md). Each credit links to the original recording and documents the cuts, fades and normalization. These excerpts and their audiovisual adaptations are licensed under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). Noncommercial use only.

## Windows player setup

Grand Bird Watch adapts the batch files, progress display, launcher search and session checks from [Enhanced Trucks](https://github.com/GrandBirdWatch/enhanced-trucks). Its setup UI derives from [Leonida Outfitters](https://github.com/SirReborn/leonida-outfitters/tree/597b7e9f407794fe20122b2c9b797ff09f474658), copyright 2026 SirReborn, under [separate terms](https://github.com/SirReborn/leonida-outfitters/blob/597b7e9f407794fe20122b2c9b797ff09f474658/TERMS.md). The Enhanced Trucks attribution records the author's permission for that project. The upstream files retain their own copyright.

The player archive uses the unmodified [CPython 3.12.10 embeddable Windows distribution](https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip) and [vicerpf 0.7.0](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0) by Ethan Aldrich. See `setup/python/LICENSE.txt`, `setup/vicerpf/LICENSE` and `setup/vicerpf/THIRD_PARTY_NOTICES.md` in the ZIP. The seven table deltas require the player's own game files.
