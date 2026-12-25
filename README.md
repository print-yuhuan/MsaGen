# MsaGen v1.0

**交叉量具 R&R 研究工具** · Windows x64 · 免安装 · 中文桌面与命令行

MsaGen 可以按规格限和目标指标生成模拟测量数据，也能从 CSV 或 XLSX 导入读数。用同一组读数对照均值极差法（Xbar-R）和方差分析法（ANOVA），从指标差异定位到控制图上的具体子组。

[**下载 Windows x64 免安装包**](https://github.com/print-yuhuan/MsaGen/releases/download/v1.0/MsaGen-v1.0-Windows-x64.zip)　[校验值](https://github.com/print-yuhuan/MsaGen/releases/download/v1.0/SHA256SUMS.txt)　[发布说明](docs/release.md)　[使用指南](docs/guide.md)　[命令行](docs/cli.md)

![MsaGen 数据页。示例的 GRR/TV 为 10.00%，P/T 为 11.59%，ndc 为 14。](docs/images/review.png)

## 开始一次研究

1. 下载 ZIP，**解压全部文件**。打开 `MsaGen` 文件夹，双击 **`MsaGen.exe`**。桌面界面需要支持 OpenGL 3.3 Core 的显卡驱动，中文字体与图标已内嵌。
2. **生成模拟数据**时，在「数据」页点「载入示例」，再点「生成数据」。**复核已有读数**时，直接点「导入数据」，核对工作表、字段、研究设计和预览后确认。
3. 在「图表 → 方法对比」查看差值和模型依据。需要分享时可导出 HTML 或 PDF，需要复算时在「研究记录」保存 JSON。

每项研究需要 **2～3 名操作员、5～10 个部件、每人每件 2～3 次测量**。所有操作员都应测量全部部件，重复次数一致。模拟数据适合培训、演示和方法比较。实际测量系统的判定应以真实测量记录为准。

## 按任务查找

| 任务 | 入口 | 结果 |
| --- | --- | --- |
| 指定范围和目标 | 数据 → 生成设置、指标约束 | 按输入精度复核 EV、AV、GRR、P/T 和 ndc |
| 整理测量文件 | 选项 → 文件 | 宽表或长表，支持随机运行顺序和标准序号 |
| 查找异常读数 | 图表 → 图表浏览 | 七类图表，支持悬停、固定、复制和组合导出 |
| 解释两种算法的差异 | 图表 → 方法对比 | 同一矩阵的估计值、交互项、控制图和统计附录 |
| 保留复核依据 | 图表 → 研究记录 | 只读复核，带导出清单的模拟记录可还原数据文件 |
| 对照多个文件 | 图表 → 批量分析 | 逐项结果、可比组、失败清单和重试 |

![部件读数图。不同形状代表操作员，菱形和连线表示各部件均值。](docs/images/measurements.png)

## 使用与配置

- **本机设置**　桌面程序首次启动时创建 `C:\Users\Public\Documents\MsaGen\settings.json`，与命令行工具共享。更改后在「选项」按 **Ctrl+S** 保存。移动程序目录不会改变配置位置。
- **离线报告**　HTML 可直接在浏览器中打开。生成方法对比 PDF 需要本机的 Microsoft Edge 或 Google Chrome。单张图表和组合图的 PDF 导出使用内置绘图功能。
- **命令行**　在解压目录中打开 PowerShell。用下列命令确认版本并查看参数，完整示例见[命令行指南](docs/cli.md)。

```powershell
.\MsaGen-cli.exe --version
.\MsaGen-cli.exe --help
```

## 文档

[使用与故障排查](docs/guide.md) · [字段、默认值与跨软件复核](docs/fields.md) · [构建与测试](docs/build.md) · [首版发布说明](docs/release.md)

作者 [欤歡](https://github.com/print-yuhuan) · [项目仓库](https://github.com/print-yuhuan/MsaGen) · [MIT 许可证](LICENSE) · [第三方声明](THIRD_PARTY_NOTICES.md)
