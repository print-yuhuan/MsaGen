# MsaGen v1.0 第三方组件与许可

[MsaGen](https://github.com/print-yuhuan/MsaGen) 的原创代码、图标和文档采用 [MIT 许可证](LICENSE)。下列组件保留各自的版权声明和许可条款。完整声明见 [licenses](licenses/) 和依赖源码中的许可文件。

| 组件 | 用途 | 许可文件 |
| --- | --- | --- |
| [EUI-NEO 0.6.7](https://github.com/sudoevolve/EUI-NEO) | 桌面界面、输入和渲染 | [Apache-2.0](licenses/EUI-NEO-Apache-2.0.txt) |
| GLFW 3.4 | 窗口与 OpenGL 上下文 | [zlib/libpng](licenses/GLFW.txt) |
| FreeType 2.13.3 | 字体解析和字形栅格化 | [FTL](licenses/FreeType-FTL.txt) 及相关声明 |
| libpng 1.6.43 | PNG 图像解码 | [libpng](licenses/libpng.txt) |
| zlib 1.3.1 | 字体资源压缩与解压、图像解码 | [zlib](licenses/zlib.txt) |
| glad 0.1.34 | OpenGL 函数加载 | [MIT](licenses/GLAD-MIT.txt) 和 [Khronos](licenses/Khronos-header.txt) |
| NanoSVG | SVG 解析和栅格化 | [zlib](licenses/NanoSVG.txt) |
| stb_image 2.30 | 图像解码 | [MIT](licenses/stb_image.txt) |
| nlohmann/json 3.12.0 | 配置、研究记录和批量结果的 JSON 读写 | [MIT](licenses/nlohmann-json-MIT.txt) |
| Noto Sans CJK SC Regular 2.004 | 内嵌中文字体 | [SIL OFL 1.1](licenses/Noto-OFL.txt) |

## 界面框架

EUI-NEO 的源码来自上游提交 `6daac649d875806b28d636699d221f7f5717a08b`。MsaGen 使用 Windows、GLFW 和 OpenGL 所需的源码，并提供专用 CMake 构建文件。针对窗口与 DPI、卡片布局、字体与图集、本地图像加载与渲染、输入、滚动和动画计时的本地修改已在相应源文件中标注。GLFW 的 Windows 窗口实现包含本地调整。

## 字体

Portions of this software are copyright © 2024 The FreeType Project (www.freetype.org). All rights reserved.

FreeType 采用 FreeType License。随附 [许可说明](licenses/FreeType-LICENSE.txt)、[BDF](licenses/FreeType-BDF.txt)、[PCF](licenses/FreeType-PCF.txt)、[HarfBuzz](licenses/FreeType-ft-hb-source.txt) 与 [哈希表](licenses/FreeType-fthash-source.txt) 的相关声明。

Noto Sans CJK SC Regular 的版权声明为 © 2014-2021 Adobe (http://www.adobe.com/)。MsaGen 通过无损压缩将完整字体嵌入桌面程序，保留字体数据与版权信息。
