# sogou-phosh-ime (Ubuntu Phosh 原生 C++ 中文拼音触屏输入法)

专为运行 **Ubuntu 26.04 (ARM64) + Phosh (Wayland)** 的 Linux 手机编写的 C++17 原生触屏中文拼音输入法，直接替代或配合系统 `phosh-osk-stevia` 使用，原生支持 **搜狗 `.scel` 细胞词库** 与 `libpinyin` 完整中文词库。

## 核心特性
- **原生 Wayland 协议**：使用 `gtk-layer-shell`（底部停靠 + 自动留空 + 绝不抢焦点）+ `zwp_input_method_v2`（原生中文上屏与实时预编辑）+ `zwp_virtual_keyboard_v1`（终端/快捷键与兼容回退）+ `sm.puri.OSK0` DBus（完美联动 Phosh 左下角键盘开关）。
- **双引擎拼音与搜狗词库支持**：
  - 内置 `libpinyin` 全套词库（含科技/生活/经济/历史/地理等全部扩展词库），支持整句智能组词、多步选词、模糊纠错与**联想词预测**。
  - 原生 C++ `.scel` 二进制解析器，直接加载搜狗官网下载的 `.scel` 细胞词库及 `.txt` 文本词库，支持全拼/简拼（首字母缩写）与本地词频自学习。
- **手机端四层触屏布局与触觉振动**：
  - **全键盘按键振动提示**：通过 Phosh 原生 `feedbackd`（`org.sigxcpu.Feedback`）提供低延迟按键振动反馈（支持长按二级符号/连发轻微脉冲，顶部状态栏可一键开关 `振:开 / 振:关`）。
  - **中文 26 键**：顶部实时分词拼音条 + 候选词翻页/展开大网格（15 词/页）+ 空闲栏内置 `← → ↑ ↓` 方向键 + 空格选首选 + 回车直出英文 + 标点自动上屏首选 + 长按连删。
  - **英文 26 键（TWRP + Vim/Emacs 增强设计）**：采用 TWRP 深色高对比度扁平按键与青蓝高亮主题；顶部集成 `Esc / Tab / Ctrl / Alt / ← / → / ↑ / ↓` 控制与方向键栏（方向键支持长按连发，支持 `Ctrl/Alt` 与字母/符号/`Space`/`Backspace`/`Enter`/方向键组合，适配 Vim 与 Emacs 的 `C-x`、`M-x`、`C-SPC`、`M-DEL` 等快捷键）；底栏提供**单点直出 `:`（长按 `;`）与 `/`（长按 `?`）**；字母键右上角带副字符提示，**长按字母直接输入数字 `1-0` 与常用符号**（`q¹..p⁰`、`a@..l)`、`z_..m"`），支持 Shift / 大写锁定。
  - **数字与中/英文标点层**：一键切换中/英符号（英文符号层采用 TWRP 双功能按键完整覆盖全部 32 个 ASCII 符号，均支持 `Ctrl`/`Alt` 组合）。
  - **终端快捷层（Term）**：内置 `Esc / Tab / Ctrl / Alt / 方向键（支持长按连发）/ Home / End / ^C / ^V / ^Z / ^D` 等常用开发快捷键。

## 常用命令

```bash
# 切换到本 C++ 中文输入法
sogou-phosh-switch sogou

# 一键切回系统自带 Phosh Stevia 键盘
sogou-phosh-switch stevia

# 查看当前键盘服务状态
sogou-phosh-switch status

# 导入搜狗细胞词库 (.scel) 或文本词库 (.txt) 并立即热重载
sogou-phosh-ime --import ~/Downloads/计算机词汇大全.scel

# 查看已加载词库信息
sogou-phosh-ime --info

# 命令行测试拼音分词与候选词
sogou-phosh-ime --test nihaoshijie
```

词库存放目录：`~/.local/share/sogou-phosh-ime/scel/`（直接把 `.scel` 文件放进去也可以，运行 `pkill -USR1 -x sogou-phosh-ime` 或重启键盘即可生效）。

## 协议实现说明与已知修复

- **修复终端/Vim 输入后光标消失问题（`zwp_input_method_v2` 空 preedit）**：
  - 在 `wlroots` / `phoc` + GTK3/GTK4 + VTE 环境下，若在 `commit` 前调用 `zwp_input_method_v2_set_preedit_string(im, "", 0, 0)`，合成器会向下游发送非空的 `preedit_string("", 0, 0)`，导致 GTK 触发 `preedit-start` 且永不触发 `preedit-end`，从而使 VTE 终端（`phosh-terminal`、`kgx`、`terminator` 等）以及其中的 Vim 一直隐藏光标。
  - 正确做法是在 `commitText()` 与 `clearPreedit()` 时**不调用** `set_preedit_string`，直接提交 `zwp_input_method_v2_commit()`（由合成器将 preedit 重置为 `NULL`，使 GTK 正常发出 `preedit-end` 或不进入 preedit 状态）。

