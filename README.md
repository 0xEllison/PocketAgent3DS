# Pocket Agent for New 3DS — 文字聊天 MVP 0.1.0

原生 C++17 / libctru 双屏 AI 客户端，目标设备为 **New Nintendo 3DS + Luma3DS 13.3.3**。模型在远端运行，掌机发送 OpenAI-compatible Chat Completions 请求。无需专用中转服务。

**已实际交叉编译生成 `PocketAgent.3dsx`；未做真机、模拟器或真实付费 API 测试。** 主机端逻辑与本地 HTTPS 测试通过，详见 [验证记录](docs/VALIDATION.md)。Luma 版本是目标环境，不代表已经验证该版本上的实际行为。

## 双屏界面预览

下图由桌面端使用客户端的绘图代码和内置中文字库生成。点击图片可查看大图。

| 文字聊天 | 接口设置 |
| :---: | :---: |
| [<img src="docs/preview-chat.png" width="360" alt="上屏显示中文对话，下屏显示草稿和发送按钮">](docs/preview-chat.png) | [<img src="docs/preview-settings.png" width="360" alt="上屏提示密钥已隐藏，下屏列出地址、密钥和模型等设置">](docs/preview-settings.png) |

## 安装与第一次聊天

1. 关闭掌机后取出 SD 卡。若下载 **SD 安装包**，将解压得到的 `3ds/` 文件夹复制到 SD 卡根目录；若使用完整源码项目，将 `sdmc/` **里面的内容**复制到 SD 卡根目录。得到：

   ```text
   SD:/3ds/PocketAgent/PocketAgent.3dsx
   SD:/3ds/PocketAgent/PocketAgent.smdh
   SD:/3ds/PocketAgent/inbox.txt          # 中文示例，可自行替换
   ```

   字体与公共 CA 已打包进 `.3dsx`，不用另外复制 `romfs/`。也可自行创建上述目录，把项目根目录的 `.3dsx`、`.smdh` 放入其中。

2. 确认系统已连接 Wi-Fi，日期与时间正确。通过已有的 **Homebrew Launcher** 启动 Pocket Agent。这是用户态自制程序，不修改 Luma、固件或系统文件。本版不提供 `.cia`。
3. 按 **Y** 进入设置，逐项设置 HTTPS URL、API Key 和模型名。A 编辑，方向键移动；触摸某行也可编辑。选择 **保存并返回**。
4. 按 **A** 输入消息并确认；按 **X** 发送。成功后，上屏显示回复与当前会话，下屏保留输入和操作按钮。
5. 需要中文输入时，可先在电脑把 `inbox.txt` 改成 UTF-8 文本，再在掌机触摸 **SD 导入**。导入只生成草稿，按 X 才会发送。

首次没有配置时使用示例 URL/模型，Key 为空，不能发送；必须换成服务商实际可用的模型与凭据。不要把真实 Key 填进源码或公开的示例文件。

## 操作

| 按键/触摸 | 操作 |
| --- | --- |
| A / 写消息 / 草稿区域 | 打开系统键盘编辑草稿 |
| X / 发送 | 发送草稿，非流式等待完整回复 |
| Y / 设置 | 编辑连接配置 |
| 上/下 | 聊天时逐行滚动，设置时选择项目 |
| L / R | 上屏历史向前/向后翻 10 行 |
| B | 请求中取消；设置中放弃未保存修改 |
| SELECT 两次 | 清空本次会话和草稿；其他操作取消确认 |
| START | 取消请求，等待线程清理后退出 |
| SD 导入 | 读取 `SD:/3ds/PocketAgent/inbox.txt`，不删除原文件 |

请求中可滚动已有回复、取消和退出。编辑、设置、新建和再次发送在请求结束后恢复。失败或取消后草稿保留，服务端可能已收到请求或计费；程序不会自动重试。

## URL、认证和模型

所有设置都能在设备上完成。配置保存在 `SD:/3ds/PocketAgent/config.json`。也可以从 `config.example.json` 复制一份到该位置，关机后在电脑编辑。

| URL 模式 | 输入示例 | 最终请求地址 |
| --- | --- | --- |
| `auto`（默认） | `https://example.com/v1` | `https://example.com/v1/chat/completions` |
| `auto` | `https://example.com/v1/chat/completions` | 原样使用，不重复追加 |
| `base` | `https://example.com/custom` | `https://example.com/custom/chat/completions` |
| `endpoint` | `https://example.com/custom/inference` | 原样使用 |

末尾 `/` 会被移除。不自动补 `/v1`；提供商要求 `/v1` 时请自己填写。仅接受 HTTPS、ASCII 域名或 IPv4，可含端口；国际域名请使用 Punycode。不支持 IPv6、URL 用户凭据、查询参数、片段、HTTP、代理及重定向。自建服务也需要有效 HTTPS，或使用下述自定义 CA。

请求为 `POST`，使用 `Authorization: Bearer <设备配置的 Key>`，JSON 包含 `model`、`messages`、`stream:false`，默认附带 `max_tokens:512`。返回格式必须是 `choices[0].message.content` 字符串。对只接受 `max_completion_tokens` 或不接受 `max_tokens` 的模型，将设置里的 `max_tokens` 设为 **0**，客户端会省略此参数，由服务端决定上限。服务端仍可能返回超出客户端容量的文本。

本版不支持 Responses API、Azure 的 `api-key` 认证方式、Anthropic 原生接口、工具调用、图片输入或流式 SSE。所谓 compatible 指上述文本 Chat Completions 子集，并不保证所有服务商或模型均可直接使用。

## 中文显示与输入

- `.3dsx` 内置从 Noto Sans Mono CJK SC 2.004 生成的 42,220 个 BMP 位图字形，不依赖机器地区字体。常用简繁中文、日文及拉丁字符可显示；缺失生僻字、扩展区汉字和 emoji 显示为 `?`。
- 使用 libctru 系统键盘，客户端没有自带拼音输入法。**多数海外地区系统不能直接输入完整中文；Luma3DS 本身不会给系统键盘增加中文输入法。** 日版通常有日文输入，能否输入某个汉字不等同于支持中文拼音。具体键盘以设备固件/地区为准，本项目未真机验证。
- 键盘上限 1,024 个 UTF-16 单元；发送文本最多 4,096 UTF-8 字节。较长的 SD 草稿会先阻止打开键盘，避免被系统静默截断；可在电脑编辑后重新导入。
- `inbox.txt` 接受 UTF-8（可带 BOM），最多 4,096 字节。不接受 UTF-16、GBK 或内嵌 NUL。草稿只显示前三行预览；长文请在电脑确认全文。
- 聊天按 8px ASCII / 16px 其他字符换行；没有 Markdown 排版、文本选择、复杂脚本塑形、RTL 排版或自动标点禁则。

## HTTPS、超时与数据处理

- 使用 devkitPro `3ds-curl` + mbedTLS，要求至少 TLS 1.2。证书链验证和主机名验证始终开启，设置中没有跳过验证开关。[curl 证书验证说明](https://curl.se/libcurl/c/CURLOPT_SSL_VERIFYPEER.html)、[主机名验证说明](https://curl.se/libcurl/c/CURLOPT_SSL_VERIFYHOST.html)。
- 内置 Mozilla CA bundle 来自 [curl CA Extract](https://curl.se/docs/caextract.html)，证书数据日期 **2026-11-05**。CA 会过时，后续可替换 bundle 后重编译。
- 自建私有 CA：把 PEM 根 CA/所需信任链放到 `SD:/3ds/PocketAgent/cacert.pem`，设置中将 CA 切为 **SD** 并保存。此文件替代内置信任库，应包含要使用的全部 CA。验证仍然开启，缺失、过期、不受信任或主机名不符均失败。
- 连接超时 15 秒；总超时默认 60 秒，可设 10～180 秒；传输速率连续 20 秒低于 1 字节/秒也会失败。总超时更短时优先触发。官方 3ds-curl 使用**同步 DNS**，DNS 系统调用中无法及时中断，因此这些时间不是硬性墙钟上限；取消/退出/休眠时的响应可能延迟到 DNS 返回。UI 与网络线程分开。
- 接口非 2xx、认证/额度/端点错误、DNS/TLS/连接失败、无文本 JSON、超时、取消和超限均有提示。状态栏仅附 HTTP/curl 数字码；**不显示服务端原始错误正文、请求头或 Key，不启用 curl 调试日志**。
- Key 输入隐藏，SD 配置**明文保存**。使用临时文件和备份替换以减少损坏风险；断电可能残留 `.tmp`/`.bak`，恢复、删除或分享 SD 备份时一并处理。FAT 不提供可靠的文件权限或加密。本版不提供内存取证防护。
- 会话/草稿只在内存，不自动写聊天日志。成功后才将问答加入上下文；失败重试不会重复加入用户消息。保留最近最多 6 轮、32 KiB 文本，超出时按完整问答对丢弃最旧内容。修改并保存配置会清空上下文，避免发给另一服务。
- 每条回复最多 16 KiB；HTTP 响应正文最多 128 KiB；序列化请求最多 64 KiB。超过上限明确报错，不默默截断。极端转义使请求超过 64 KiB 时请新建对话。

## 构建

### 推荐：Docker

已在 Apple Silicon macOS 上使用官方 **arm64** 镜像完成构建，不需要在宿主系统安装编译器：

```sh
cd PocketAgent3DS
./tools/build_docker.sh
```

脚本固定本次实际使用的官方镜像 digest（见脚本及验证记录）；首次使用会下载镜像。产物在项目根目录：`PocketAgent.3dsx`、`PocketAgent.smdh`、带调试符号的 `PocketAgent.elf`。字体和 CA 已随源码交付，无需下载才能编译。镜像是 multi-arch manifest；其他架构仍需自己的编译验证。

### 本机 devkitPro

按 [devkitPro pacman 官方说明](https://devkitpro.org/wiki/devkitPro_pacman) 安装平台适用的包管理器，然后：

```sh
sudo dkp-pacman -Syu
sudo dkp-pacman -S --needed 3ds-dev 3ds-curl 3ds-mbedtls 3ds-zlib
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
make -j2
```

部分平台命令名为 `pacman`。不要混用系统 ARM 编译器；本项目依赖 devkitARM 的 3DS specs/startup。Makefile 采用 [官方模板](https://github.com/devkitPro/3ds-examples/tree/master/templates/application)，UI 使用 libctru 软件 framebuffer，不依赖 Citro2D。

### 重新生成字体（普通构建不需要）

从 [Noto CJK Sans2.004](https://github.com/notofonts/noto-cjk/tree/Sans2.004/Sans/Mono) 下载 `NotoSansMonoCJKsc-Regular.otf`。安装 Pillow 和 fonttools 后：

```sh
python3 -m venv .font-venv
.font-venv/bin/pip install Pillow fonttools
.font-venv/bin/python tools/build_font.py NotoSansMonoCJKsc-Regular.otf romfs/font.paf
```

源 OTF SHA-256：`ec04cc376b34887cedbdf84074e2e226ed2761eeabdcb9173fc1dd7bfd153ef7`。派生字体文件保留 OFL 许可，见 `licenses/`。Python/Pillow 版本变化可能影响栅格化结果。

## 测试与工程结构

宿主机器需 C/C++ 编译器、libcurl 开发文件（>=7.85）、Python 3、OpenSSL 命令行：

```sh
./tools/test_host.sh
```

macOS 可使用系统 libcurl；Linux 可安装 `g++ libcurl4-openssl-dev python3 openssl`。脚本默认开启 UBSan；支持的环境可用 `SANITIZERS=address,undefined ./tools/test_host.sh`。macOS 27 自带 ASan 在本环境启动前挂起，因此没有宣称 ASan 通过。

测试包括 URL 与配置校验、JSON/UTF-8、多轮裁剪、SD 文件替换/恢复，以及临时本地 HTTPS 服务上的证书链/主机名拒绝、认证头、中文消息、HTTP 错误、重定向拒绝、超限、取消与超时。测试只用随机临时凭据，不连接商业模型。共用绘图代码生成 `docs/preview-*.ppm`；交付的 PNG 为主机渲染预览，**不是掌机截图**。

```text
source/main.cpp       3DS 生命周期、输入、后台网络线程
source/core.cpp       配置、URL、JSON、UTF-8、上下文
source/network.cpp    libcurl HTTPS / 有限缓冲 / 错误映射
source/ui.cpp         双屏 framebuffer 绘制与位图字体
include/              模块接口
vendor/cjson/         锁定 cJSON 1.7.19，限制 JSON 嵌套 32 层
romfs/                内置字库和 Mozilla CA bundle
sdmc/                 可复制到 SD 根目录的安装文件
tools/ tests/         构建、字体生成、主机验证
docs/                 验证记录、预览、真机验收步骤
```

## 已知限制与后续

没有真实 New 3DS/Luma 13.3.3、模拟器或商业 API 验证。首次必须按 [真机验收表](docs/HARDWARE_CHECKLIST.md) 检查启动、系统键盘、SD、TLS、断网和休眠。主机测试不能证明 3DS mbedTLS 与实际服务的证书算法/密码套件兼容。只支持 TLS 1.3 的服务不会连接；服务端需保留兼容的 TLS 1.2 配置。休眠/切换应用会请求取消正在执行的请求，恢复后可手动重试，未实现网络服务自动重建。

会话无持久化、没有 API tool/Agent 执行循环。语音、手写识别、流式接收、自带拼音键盘、历史管理和 `.cia` 打包留作后续扩展。Old 3DS 不在本版验证目标内。

项目自有代码采用 MIT，字体、CA、第三方源码和链接库各自保留其许可，见 [第三方清单](licenses/THIRD_PARTY.md)。
