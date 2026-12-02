# 实际验证记录

日期：2026-12-02（Asia/Shanghai）。以下记录来自本次实际执行，不代表真机或模拟器运行成功。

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

交付 `.3dsx` 为 **2,766,388 字节**，SHA-256：

```text
5fb2b67bdec2eba510d00d36b7e3165aa4a13150dd5daac78b0987527eed498d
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
- 未发现 UBSan 诊断。测试凭据与证书临时生成并清理，未使用真实 API Key。

主机的 TLS 后端与 3DS 的 mbedTLS 不同；上述结果不能推导为 3DS TLS 已成功。没有向真实商业模型发起请求。macOS 27 自带 ASan 在运行时初始化阶段挂起，本次改用 UBSan；**没有宣称 ASan 通过**。

## 界面检查

通过：用应用共用的 `source/ui.cpp`、字库、framebuffer 地址转换函数，在主机生成两屏像素预览，人工检查中文、换行、隐藏 Key 提示、按钮、状态栏与底部边界。可见 [聊天预览](preview-chat.png) 与 [设置预览](preview-settings.png)。图上明确标注 HOST RENDER，**不是掌机截图**。这不验证显示硬件、触摸坐标或系统键盘 applet。

## 未验证与边界

没有 New 3DS / Luma3DS 13.3.3 真机或模拟器执行记录。实际启动、HBL/RomFS 挂载、地区键盘能力、SD FAT 行为、目标服务 TLS/证书兼容、断网恢复、休眠/HOME 和退出都待 [真机验收](HARDWARE_CHECKLIST.md)。官方 3ds-curl 同步 DNS 可能延迟取消与超时，已在 README 明确说明。

安装包和完整源码包由 `tools/package_release.py` 生成，仅收录明确列出的发布文件，不包含设备 `config.json`、临时配置、备份配置或主机测试中间文件。`SHA256SUMS.txt` 提供逐文件校验。
