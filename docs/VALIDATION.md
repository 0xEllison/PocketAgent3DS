# 实际验证记录

日期：2026-12-03（Asia/Shanghai），版本 0.2.0。

## 真机文字聊天

用户在 New 3DS / Luma3DS 13.3.3 上发出 hello，收到英文回复。照片记录了模型设置和完整首轮问答。[真机聊天](hardware-chat.jpg) · [真机设置](hardware-settings.jpg)

真机使用 TLS TEST 构建；正式构建的运行时代码仅更新了界面版本号和 HTTP User-Agent。正式附件经过下列交叉编译、资源和主机检查。

## 交叉编译

通过：Apple Silicon macOS 宿主 + Docker 官方 arm64 devkitPro 镜像；完整 clean build 返回 0，无编译警告。没有改动宿主系统的全局编译环境。

镜像：

```text
devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5
```

| 组件 | 实际版本 |
| --- | --- |
| devkitARM | r68-1 |
| GCC | 16.1.0-1 |
| libctru | 2.7.0-1 |
| 3ds-curl | 8.4.0-1 |
| 3ds-mbedtls | 2.28.8-1 |
| 3ds-zlib | 1.3.1-1 |
| 3dstools | 1.3.1-3 |

执行：`./tools/build_docker.sh clean`，然后 `./tools/build_docker.sh`。完整输出见 [build.log](build.log)。生成 `.3dsx`、`.smdh` 与带符号 `.elf`；没有生成 `.cia`。

交付 `.3dsx` 为 **2,785,584 字节**，SHA-256：

```text
1740e5fcd8a4a812eca2f6a2334cc5d470169472fc9f6047cdda4f50949a67f2
```

## 二进制与资源检查

通过：ELF 为 32-bit little-endian ARM、EABI5 hard-float、静态链接、入口 `0x100000`。系统 `file` 能识别 3DSX 为 Nintendo 3DS Homebrew Application。

`tools/inspect_3dsx.py` 检查了 3DSX 头、分段大小、扩展 SMDH 头和 raw level-3 RomFS 结构，并从实际二进制里读取字体/证书，逐字节与项目源资源比对。字体 **1,519,928 字节 / 42,220 字形**，CA **200,116 字节**，均一致。见 [3dsx-check.txt](3dsx-check.txt) 和 [binary-check.txt](binary-check.txt)。这些是结构检查，不执行 ARM 程序。

## 主机端功能与 HTTPS

通过：`./tools/test_host.sh`，使用宿主编译器、宿主 libcurl 和 **UBSan**。详见 [host-tests.log](host-tests.log)。

- 57 项核心检查：URL 模式和注入拒绝、HTTPS-only、字段约束、UTF-8/UTF-16 长度、中文与 emoji 解码、JSON 格式/类型/嵌套限制、无内容/超限回复、上下文裁剪、配置写入替换与备份恢复。
- 临时本地 HTTPS 服务核验实际 POST 的 Bearer header、模型、非流式标志与 3 条中文上下文消息。
- HTTP 400、401、403、404、429、500 映射；错误响应含随机测试凭据但客户端不输出正文。
- 302 重定向被拒绝，未跟随；无效 JSON、128 KiB 响应上限均触发错误。
- 不受信任 CA、证书主机名不符都拒绝连接。
- 活动请求取消通过；10 秒总超时触发 curl 28。
- TLS 握手延迟 18 秒、非流式服务静默 23 秒两种情况均成功完成 POST 并读取回复；设置的总超时仍生效。
- 未发现 UBSan 诊断。测试凭据与证书临时生成并清理，未使用真实 API Key。

主机 HTTPS 自动化测试使用本地服务和临时凭据。真机联网结果见本页开头。macOS 27 自带 ASan 在运行时初始化阶段挂起，本次改用 UBSan；**没有宣称 ASan 通过**。

## 界面检查

通过：用应用共用的 `source/ui.cpp`、字库、framebuffer 地址转换函数，在主机生成两屏像素预览，人工检查中文、换行、隐藏 Key 提示、按钮、状态栏与底部边界。可见 [聊天预览](preview-chat.png) 与 [设置预览](preview-settings.png)。图上明确标注 HOST RENDER，**不是掌机截图**。这不验证显示硬件、触摸坐标或系统键盘 applet。

## 网络测试（0.1.1）

主机执行了与 3DS 共用的诊断请求代码。TCP Ping 返回 15 ms，百度首页 HEAD 返回 HTTP 200，已配置的兼容接口 HEAD 返回 HTTP 405。单独向无效域名和本机关闭的端口测试，分别显示 DNS 解析失败和 TCP 连接失败。以上耗时仅代表本次桌面网络环境。设备 IP、DNS 表读取、设备按钮和取消/休眠行为需要真机验证。

## 未验证与边界

真机已观察到启动、中文界面、TCP / DNS / HTTPS 诊断以及一次文字问答。多轮对话、不同地区键盘、断网、休眠和 SD 卡异常恢复的设备验收仍待补充，见[真机验收表](HARDWARE_CHECKLIST.md)。

安装包和完整源码包由 `tools/package_release.py` 生成，仅收录明确列出的发布文件，不包含设备 `config.json`、临时配置、备份配置或主机测试中间文件。`SHA256SUMS.txt` 提供逐文件校验。
