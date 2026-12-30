# Bird ID 旧版手机字形

游戏通过 `LOCALIZATION::GET_CURRENT_LANGUAGE` 选择文字归档。原版鸟名通过 `VISE::_GET_TEXT_LABEL` 获取。手机屏幕沿用原来的脚本渲染目标和 `GRAPHICS::_DRAW_SCRIPT_SPRITE_WITH_UV`。原生操作提示、桌面图标标题、地图名称和进度卡片均由游戏负责绘制，不读本图集。

## 何时需要

VISE 0.9.5 的 `core/src/kit_atlas.cpp` 从游戏字体选取 ASCII 和 27 个额外字符。未命中的字符会在 `scripts/lib/ui_kit_draw.luau` 转成问号。`legacy.template.luau` 仅在 `Draw.need_text` 缺失时启用，ASCII 和原生图集包含的字符继续走 `Draw.text`。缺字通过 `gameui.picture_load` 和 `Draw.image` 在手机内绘制。加载器每个脚本只持有一份图片引用，卸载脚本或更换提供者时由 VISE 释放。图片申请失败时允许再次申请。新版 UI Kit 使用 `Draw.need_text` 与 `Draw.text_ready`。

初版增补图集 `gbw_glyphs_18_f7539447.png` 为 2048 × 1024 的白色 RGBA8 图，字形覆盖率写入 alpha。每格 42 × 48 像素，48 列，透明边界至少 1 像素，初版 905 格。原生字体由 VISE 在运行时读取。补充图集只收录开源字体的字形子集。标识由像素、码位和字宽共同决定。更新图集时应保持旧文件可用，同时更换新脚本的文件名和字形表。

## 来源与授权

以 [SIL Open Font License 1.1](GBW-Glyphs-OFL.txt) 发布字形图集。字库源文件仅用于构建。分发含补充字形的版本时一并提供 `GBW-Glyphs-OFL.txt`。

| 文件 | 版本及作者 | SHA-256 |
| --- | --- | --- |
| [NotoSans-Medium.ttf](https://raw.githubusercontent.com/notofonts/noto-fonts/main/hinted/ttf/NotoSans/NotoSans-Medium.ttf) | 2.008 · Google LLC 2015–2021 · [许可证](https://github.com/notofonts/noto-fonts/blob/main/LICENSE) | `7bbe267354704c6ad18bde24b1dbc756c8e4380ca1c3f3c25c45ec5c4471510b` |
| [NotoSansCJKsc-Medium.otf](https://raw.githubusercontent.com/notofonts/noto-cjk/Sans2.004/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Medium.otf) | 2.004 · Adobe 2014–2021 · [许可证](https://github.com/notofonts/noto-cjk/blob/Sans2.004/LICENSE) | `ca094f6b0001fb048ca39ddd797a0cdb0179e1e55c6561e111c49c3e6a61d7b7` |

## 从项目根目录验证

标准构建直接使用仓库中的图集。仅在重新生成或核对字形时，才需要两个字体文件和 fontTools。复现环境为 Python 3.12、Pillow 11.0.0、FreeType 2.13.3、zlib 1.2.13、fontTools 4.53.1、vicerpf 0.7.0。

把上述字体放在 `build/birdid/fonts`，将 `$game` 设为只读游戏根目录，`$vr` 和 `$luau` 分别设为 vicerpf、Luau CLI 的可执行文件路径。默认使用 `build/deps/VISE-0.9.5/scripts/lib`，也可通过 `--lib` 指定。

```powershell
$tools = 'kingfisher/phone'
$out = 'build/birdid/glyph-check'
New-Item -ItemType Directory -Path $out -Force | Out-Null
python -I -B -X utf8 "$tools/audit_keys.py" --game "$game" --tool "$vr" --out "$out/key_counts.json"
python -I -B -X utf8 "$tools/make_legacy.py" --game "$game" --tool "$vr" --labels "$out/key_counts.json" --out "$out" --fonts 'build/birdid/fonts'
python -I -B -X utf8 "$tools/check_legacy.py" --game "$game" --tool "$vr" --labels "$out/key_counts.json" --out "$out" --luau "$luau" --embedded
```

`audit_keys.py` 只保留标签键、计数和长度，覆盖 13 种语言各 60 条进度鸟名、7 条进度外原生鸟名和 4 条通用提示。墨西哥西语键 `0xE992EE83` 带零宽空格，手机绘制时略过。

`make_legacy.py` 合并脚本内嵌字表和当前用字。Bird ID 20 的 2142 个测试样本需要 900 个补充字形。工具保留已移至原生提示的 5 个旧字形，以复现全部 905 个槽位。`--embedded` 对照手机脚本中的完整代码片段和仓库中的 PNG。预期 SHA-256 为 `f7a5933382edd2c0860078246129b08bd5cb2f5d522edcfe7585d45aac27763b`。

离线测试还核对三种对齐和宽度、UV、透明边缘、原生贴图调用、图集加载失败、三次提供者更换及新版绕过。实机字形、流畅度和绑定状态需独立验收。
