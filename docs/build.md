# MsaGen v1.0 构建与测试

[返回首页](../README.md) · [运行指南](guide.md) · [发布说明](release.md)

下载免安装包的用户可直接解压运行。以下步骤面向从源码构建 Windows x64 桌面程序和命令行工具的开发者。

## 准备环境

| 组件 | 用途 |
| --- | --- |
| Visual Studio 2022 或 2026 | 选择「使用 C++ 的桌面开发」工作负载，包含 MSVC x64 工具链和 Windows SDK |
| CMake 3.24 或更高版本 | 需要支持已安装的 Visual Studio 生成器 |
| Python 3.9 或更高版本 | 执行命令行端到端测试和文档示例，仅用标准库 |
| OpenGL 3.3 Core | 启动桌面程序和执行隐藏窗口渲染测试 |

随源码提供 EUI-NEO、字体、图标与 JSON 依赖。Windows 构建无需在线下载依赖。使用 C++17 和静态 MSVC 运行库。版本定义见根目录 `CMakeLists.txt`，第三方组件来源见 `dependencies.lock.json`。

## 构建和验证

在仓库根目录打开 Visual Studio 开发人员 PowerShell。使用空的构建目录可单独验证依赖和资源生成过程。

```powershell
cmake -S . -B build -A x64 -DMSA_BUILD_GUI=ON -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --no-tests=error --output-on-failure
```

检测到 Python 时，Windows 桌面构建会注册 15 组测试。执行 `ctest --test-dir build -C Release -N` 检查列表，确认包含 `cli_workflows`。测试使用独立临时目录，桌面文件选择通过测试夹具提供路径。`desktop_render` 在隐藏的 OpenGL 窗口中读取实际帧缓冲区。

| 检查范围 | 测试组 |
| --- | --- |
| 数值、约束、精度和文件读写 | `statistics`、`precision`、`config`、`files`、`io_boundaries` |
| 命令行和文档示例 | `cli_help`、`cli_version`、`cli_workflows` |
| 数据、空状态和交互 | `desktop_workflow`、`desktop_empty`、`desktop_interaction` |
| 布局、动效和资源复用 | `desktop_layout`、`desktop_motion`、`desktop_render`、`desktop_reuse` |

如需单独复核显示与动效，可执行以下命令。

```powershell
ctest --test-dir build -C Release -R '^desktop_(layout|motion|render)$' --output-on-failure
```

## 生成免安装包

测试通过后执行打包目标。它会汇集运行文件、离线文档和许可，校验版本，并根据安装清单创建 ZIP。

```powershell
cmake --build build --config Release --target portable
Get-FileHash -Algorithm SHA256 -LiteralPath .\outputs\v1.0\MsaGen-v1.0-Windows-x64.zip
python -X utf8 tests/portable.py .\outputs\v1.0\MsaGen-v1.0-Windows-x64.zip
```

| 路径 | 内容 |
| --- | --- |
| `outputs/v1.0/MsaGen/` | 可直接运行的文件夹 |
| `outputs/v1.0/MsaGen-v1.0-Windows-x64.zip` | 分发包，解压后顶层为 `MsaGen/` |
| `outputs/v1.0/SHA256SUMS.txt` | ZIP 的 SHA-256 校验值 |

`tests/portable.py` 校验同目录的摘要、包内文件清单、文档和许可，检查两个可执行文件的版本与架构。在带中文和空格的临时路径中解压并移动程序后，脚本会限制搜索路径并执行[命令行示例](cli.md)及异常输入测试。桌面程序还需实际打开，检查图标、生成、导入、导出和正常退出。

在 CMake 配置阶段可用 `-DMSA_PACKAGE_OUTPUT="D:/Build Output"` 指定产物根目录。打包目录与程序的公共设置目录相互独立。

## 单独构建命令行

在独立构建目录配置 `-DMSA_BUILD_GUI=OFF` 可以只构建命令行工具。非 Windows 平台需要 LibArchive、LibXml2、Iconv 和 OpenSSL 开发库，配置文件位于 `$HOME/MsaGen/settings.json`。免安装包面向 Windows x64。
