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

构建环境为 Python、Pillow 11.0.0、FreeType 2.13.3、fontTools 4.53.1、vicerpf 0.7.0。把上述两个字体放在 `$out` 中，`$game` 指向只读游戏根目录，`$vr` 指向 vicerpf 可执行文件。`check_legacy.py` 可用 `--luau` 和 `--lib` 指定 Luau CLI 与 0.9.5 的 `scripts/lib`。

```powershell
$tools = 'kingfisher/phone'
$out = 'build/birdid/language18/research'
New-Item -ItemType Directory -Path $out -Force | Out-Null
python -I -B -X utf8 "$tools/audit_keys.py" --game "$game" --tool "$vr" --out "$out/key_counts.json"
python -I -B -X utf8 "$tools/make_legacy.py" --game "$game" --tool "$vr" --labels "$out/key_counts.json" --out "$out" --fonts "$out"
python -I -B -X utf8 "$tools/check_legacy.py" --game "$game" --tool "$vr" --labels "$out/key_counts.json" --out "$out" --embedded
```

`audit_keys.py` 只保留标签键、计数和长度。`make_legacy.py` 从各语言所需的字符生成图片与 `legacy.luau`。两者经校验后一起纳入标准版。`--embedded` 会检查完整嵌入片段是否与脚本相符。初版数据在 13 种语言中每种均有 60 条进度鸟名、7 条进度外原生鸟名和 4 条通用提示。最长文本为 71 个 UTF-8 字节。墨西哥西语键 `0xE992EE83` 带零宽空格，手机绘制时略过。离线测试对 2181 个样本分别检查三种对齐与宽度，核对 UV、透明边缘、原生贴图调用、图集加载失败、三次提供者更换及新版绕过。实机字形、流畅度和绑定状态需独立验收。
