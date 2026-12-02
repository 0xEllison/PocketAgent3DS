# Third-party notices

The application code is MIT-licensed. These components retain their own terms:

| Component | Version/source | License/notice |
| --- | --- | --- |
| cJSON, vendored source | [v1.7.19](https://github.com/DaveGamble/cJSON/tree/v1.7.19) | `cJSON-MIT.txt`; compiled with `CJSON_NESTING_LIMIT=32` |
| Pocket bitmap font, derived from Noto Sans Mono CJK SC | [Noto Sans CJK 2.004](https://github.com/notofonts/noto-cjk/tree/Sans2.004) | SIL OFL 1.1, `Noto-OFL.txt`; source attribution below |
| Mozilla root CA bundle | [curl CA Extract](https://curl.se/docs/caextract.html), cert data 2026-11-05 | MPL 2.0, `Mozilla-MPL-2.0.txt`; provenance also in `romfs/cacert.pem` |
| libcurl (static 3DS library) | devkitPro 3ds-curl 8.4.0-1 | curl license, `curl.txt` |
| mbedTLS (static TLS backend) | devkitPro 3ds-mbedtls 2.28.8-1 | Apache 2.0, `mbedTLS.txt` |
| zlib (static library) | devkitPro 3ds-zlib 1.3.1-1 | zlib license, `zlib.txt` |
| libctru, startup/runtime and default SMDH icon | devkitPro libctru 2.7.0-1 | zlib license, `libctru.txt` |
| GCC/libstdc++ runtime | devkitARM r68 / GCC 16.1.0 | [GPLv3 with GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.html), `GCC-Runtime-Exception.txt`; GCC files in build image |
| newlib runtime | devkitarm-newlib 4.6.0.20260123-5 | [Newlib notices](https://sourceware.org/newlib/COPYING.NEWLIB), `newlib.txt` |

Noto source font copyright (from its name table): © 2014–2021 Adobe (http://www.adobe.com/). The bitmap derivative is called **Pocket bitmap font**. The OFL applies to `romfs/font.paf`; it does not change the license of application code. See the upstream source/name table and `Noto-OFL.txt` for complete terms.

The public certificate bundle is unmodified. Font generation and build scripts are in this project; other external libraries can be obtained from the pinned official devkitPro image or the linked upstream repositories. No private credentials, commercial model data or proprietary Nintendo system fonts are included.
