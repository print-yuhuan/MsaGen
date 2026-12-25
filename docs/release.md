# MsaGen v1.0

MsaGen 首次正式发布。面向交叉量具 R&R 研究，支持生成模拟数据、导入已有读数，并在同一组数据上对照 Xbar-R 和 ANOVA。

## 下载与启动

| 文件 | 用途 |
| --- | --- |
| [MsaGen-v1.0-Windows-x64.zip](https://github.com/print-yuhuan/MsaGen/releases/download/v1.0/MsaGen-v1.0-Windows-x64.zip) | Windows x64 免安装包，含桌面程序、命令行工具、使用说明与许可 |
| [SHA256SUMS.txt](https://github.com/print-yuhuan/MsaGen/releases/download/v1.0/SHA256SUMS.txt) | 核对下载文件的 SHA-256 |

将 ZIP 全部解压，打开 `MsaGen` 文件夹，双击 **MsaGen.exe**。在「数据」页选择「载入示例 → 生成数据」体验完整流程。也可直接选择「导入数据」。

## 主要功能

- **模拟与复核**　按规格限、测量精度和目标指标生成读数，查看约束满足情况、数据预览及分析详情。
- **文件与批量处理**　读写 CSV、XLSX，支持宽表、长表、随机运行顺序、字段映射和多文件分组复核。
- **图表与对比**　七类图表、默认和 Origin 两套风格。可从方法对比表定位到控制图子组，导出 HTML 或 PDF 报告。
- **留存与复算**　保存 JSON 研究记录，使用命令行批处理。带导出清单的模拟研究可还原测量文件并核对摘要。

## 使用条件

- 支持 2～3 名操作员、5～10 个部件、每人每件 2～3 次测量，要求完整的平衡交叉设计。
- 桌面界面需要 OpenGL 3.3 Core。方法对比 PDF 导出需要本机的 Microsoft Edge 或 Google Chrome，也可选择离线 HTML。
- 公共配置保存在 `C:\Users\Public\Documents\MsaGen\settings.json`。本机用户共享设置，保存配置时需要该目录的写入权限。
- 模拟数据用于培训、演示和方法比较。实际测量系统的判定应以真实测量记录为准。

[使用指南](https://github.com/print-yuhuan/MsaGen/blob/v1.0/docs/guide.md) · [字段对照表](https://github.com/print-yuhuan/MsaGen/blob/v1.0/docs/fields.md) · [命令行示例](https://github.com/print-yuhuan/MsaGen/blob/v1.0/docs/cli.md) · [MIT 许可证](https://github.com/print-yuhuan/MsaGen/blob/v1.0/LICENSE)
