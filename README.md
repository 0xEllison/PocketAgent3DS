# Pocket Agent for New 3DS · v0.2.0

在 New Nintendo 3DS 上与云端 AI 聊天。用下屏输入或导入问题，在上屏阅读回复。客户端通过 HTTPS 直连你选择的 OpenAI-compatible Chat Completions 服务，支持中文显示、多轮对话和网络测试。

**[下载 SD 安装包](https://github.com/0xEllison/PocketAgent3DS/releases/download/v0.2.0/PocketAgent3DS-v0.2.0-SD.zip)** · [单独下载 .3dsx](https://github.com/0xEllison/PocketAgent3DS/releases/download/v0.2.0/PocketAgent.3dsx) · [版本说明与完整项目包](https://github.com/0xEllison/PocketAgent3DS/releases/tag/v0.2.0)

## 真机运行

在 New 3DS / Luma3DS 13.3.3 上，测试者发送 `hello` 并收到 “Hello! How can I help you today?”。实拍来自发布前的 TLS TEST 构建，正式版使用相同的聊天和 TLS 实现，更新了界面版本号和 HTTP 客户端标识。验证范围见[测试记录](docs/VALIDATION.md)。

| 真机收到模型回复 | 在掌机上选择模型 |
| :---: | :---: |
| [<img src="docs/hardware-chat.jpg" width="300" alt="New 3DS 上屏显示 hello 和助手的完整回复">](docs/hardware-chat.jpg) | [<img src="docs/hardware-settings.jpg" width="300" alt="New 3DS 下屏选中模型名称，上屏显示当前配置值">](docs/hardware-settings.jpg) |

查看桌面端渲染的界面细节：[中文对话](docs/preview-chat.png) · [接口设置](docs/preview-settings.png)

## 安装与升级

1. 首次安装时，关机取出 SD 卡，解压安装包，把里面的 `3ds/` 合并到 SD 卡根目录。启动文件应位于 `SD:/3ds/PocketAgent/PocketAgent.3dsx`。程序已内置中文字库和公共 CA。
2. **从旧版升级**时，只需覆盖上述 `PocketAgent.3dsx`。保留自己的 `config.json`、`inbox.txt` 和自定义 CA。
3. 在电脑上按下一节填写配置，或将卡插回主机，在 Homebrew Launcher 中打开 **Pocket Agent**，按 **Y** 设置 URL、Key 和模型名，选择 **保存并返回**。主机需要连接 Wi-Fi，系统日期应正确。

## 在电脑上填写 URL、Key 和模型

关机取卡后，用纯文本编辑器打开 **`SD:/3ds/PocketAgent/config.json`**。如果还没有这个文件，把同目录的 `config.example.json` 复制一份并命名为 `config.json`。从源码安装时可使用[仓库中的模板](config.example.json)。文件名应以 `.json` 结尾。

以下示例使用占位域名。把 `url` 换成服务商的 HTTPS 地址，将自己的 Key 粘贴在 `api_key` 的双引号之间，将 `model` 换成账号可用的模型 ID。保存为 UTF-8（无 BOM），安全弹出 SD 卡，插回掌机并重新启动客户端。

```json
{
  "url": "https://your-provider.example/v1",
  "url_mode": "auto",
  "api_key": "",
  "model": "your-model-id",
  "timeout_seconds": 90,
  "max_tokens": 512,
  "custom_ca": false
}
```

| 你拿到的地址 | 模式 | 客户端如何使用 |
| --- | --- | --- |
| `https://your-provider.example/v1` | `auto` | 追加 `/chat/completions` |
| `https://your-provider.example/v1/chat/completions` | `auto` | 直接使用完整端点 |
| 自定义完整路径，如 `https://your-provider.example/inference` | `endpoint` | 直接使用该路径 |
| 自定义前缀，如 `https://your-provider.example/gateway/v1` | `base` | 在前缀后追加 `/chat/completions` |

`/v1` 是否需要由服务商决定。Key 只填令牌本身，客户端会添加 `Bearer ` 前缀。Key 以明文保存在 SD 卡；请勿分享实际配置、其 `.tmp` 或 `.bak` 文件。**`inbox.txt` 是待发送的聊天草稿，请勿把 Key 放进去。**

## 发送第一条消息

1. 按 **A** 打开系统键盘，输入 `hello` 并确认。按 **X** 发送，上屏会显示问题和回复。后续提问会带上最近的成功问答。
2. 要发送中文，可在电脑上编辑 `SD:/3ds/PocketAgent/inbox.txt`，保存为 UTF-8。回到掌机点 **SD 导入**，预览草稿后按 **X**。系统键盘能输入的语言取决于主机地区，当前版本没有自带拼音输入法。
3. 用 **↑ / ↓** 逐行浏览，**L / R** 翻页。请求中按 **B** 取消，失败或取消后会保留草稿。连续按两次 **SELECT** 清空会话，**START** 退出。

## 连通性与超时

在聊天待机界面按 **B** 开始网络测试。屏幕依次显示本机 IPv4、系统 DNS、连接 `223.5.5.5:443` 的 TCP Ping 耗时，以及百度首页和当前 API 的解析地址与 HTTPS 结果。上下键滚动，测试中按 B 取消，完成后按 A 重测或 B 返回。

诊断对站点发出无凭据的 HEAD 请求。**诊断里的 HTTP 405 表示服务器有回应**，接口可以仅接受聊天所用的 POST。实际发送时，401/403 提示检查凭据和权限，404 提示检查地址，429 提示检查额度或限流。超时会显示耗时、设定时限和最后观测到的阶段，例如 TCP 已连接或正文已发出。

聊天使用 `timeout_seconds` 作为总时限，默认 60 秒，可设 10～180 秒；上面的示例使用 90 秒。TCP 连接、TLS 握手和等待完整回复共享这段时间。单次诊断探测使用独立的 12 秒连接、20 秒总时限。系统 DNS 是同步调用，解析期间取消或退出可能需要等待系统返回。

## 接口与设备限制

- 使用 IPv4 和 HTTPS，校验证书链及主机名。自建服务可将可信 PEM 根 CA 放入 `SD:/3ds/PocketAgent/cacert.pem` 并设 `custom_ca: true`。此文件会替代内置 CA 库。服务端需支持 TLS 1.2。
- 请求采用 Bearer 认证的 Chat Completions POST，发送 `model`、`messages`、`stream:false`。客户端读取 `choices[0].message.content`。如果模型拒绝 `max_tokens`，设为 0 可省略该字段。URL 不支持查询串、片段、内嵌凭据或重定向。
- 草稿最多 4,096 UTF-8 字节，单条回复最多 16 KiB，响应正文最多 128 KiB，上下文保留最近最多 6 轮、32 KiB 文本。会话和草稿仅在内存中保存。系统键盘最多编辑 1,024 个 UTF-16 单元。
- 字库内置 42,220 个 BMP 字形，支持常用简繁中文，缺失字形显示为 `?`。区域输入法、休眠恢复和更多设备组合的测试进度见[真机验收表](docs/HARDWARE_CHECKLIST.md)。

## 路线图

| 下一步 | 计划中的交互 |
| --- | --- |
| 语音 | 用麦克风录一段话，转成可编辑的草稿，确认后发送。 |
| 手写 | 在下屏用触控笔写字，识别后校对文字，再加入对话。 |
| 拍照 | 用掌机摄像头拍照并预览，附上问题，发送给支持图像输入的模型。 |

以上为后续计划。本版发布的是文字聊天。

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

项目自有代码采用 MIT，字体、CA 和第三方库的许可见[第三方清单](licenses/THIRD_PARTY.md)。
