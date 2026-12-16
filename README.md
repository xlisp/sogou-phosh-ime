# sogou-phosh-ime (Ubuntu Phosh 原生 C++ 中文拼音触屏输入法)

专为运行 **Ubuntu 26.04 (ARM64) + Phosh (Wayland)** 的 Linux 手机编写的 C++17 原生触屏中文拼音输入法，直接替代或配合系统 `phosh-osk-stevia` 使用，原生支持 **搜狗 `.scel` 细胞词库** 与 `libpinyin` 完整中文词库。

## 核心特性
- **原生 Wayland 协议**：使用 `gtk-layer-shell`（底部停靠 + 自动留空 + 绝不抢焦点）+ `zwp_input_method_v2`（原生中文上屏与实时预编辑）+ `zwp_virtual_keyboard_v1`（终端/快捷键与兼容回退）+ `sm.puri.OSK0` DBus（完美联动 Phosh 左下角键盘开关）。
- **双引擎拼音与搜狗词库支持**：
  - 内置 `libpinyin` 全套词库（含科技/生活/经济/历史/地理等全部扩展词库），支持整句智能组词、多步选词、模糊纠错与**联想词预测**。
  - 原生 C++ `.scel` 二进制解析器，直接加载搜狗官网下载的 `.scel` 细胞词库及 `.txt` 文本词库，支持全拼/简拼（首字母缩写）与本地词频自学习。
- **手机端四层触屏布局**：
  - **中文 26 键**：顶部实时分词拼音条 + 候选词翻页/展开大网格（15 词/页）+ 空格选首选 + 回车直出英文 + 标点自动上屏首选 + 长按连删。
  - **英文 26 键**：支持 Shift / 大写锁定。
  - **数字与中/英文标点层**：一键切换中/英符号。
  - **终端快捷层（Term）**：内置 `Esc / Tab / Ctrl / Alt / 方向键 / Home / End / ^C / ^V / ^Z / ^D` 等常用开发快捷键。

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
