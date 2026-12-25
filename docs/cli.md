# MsaGen v1.0 命令行指南

[返回首页](../README.md) · [桌面使用](guide.md) · [字段与单位](fields.md)

在解压目录打开 PowerShell。以下示例使用内置默认值，不读取或更改公共配置。请先确认当前目录可写，且没有同名文件。

## 生成、复算与还原

生成一份带标准序号的长表，用 ANOVA 复核同一批读数并导出 HTML 报告。打开分析记录后，从生成记录还原文件，再把两份 CSV 放在同一批中比较。

```powershell
.\MsaGen-cli.exe --no-config --lsl 9 --usl 11 --seed 123 --csv-format long --run-order all --run-seed 456 --store-standard-order true --output data.csv --report generated.json
.\MsaGen-cli.exe --no-config --input data.csv --lsl 9 --usl 11 --method crossed_anova --confidence true --misclassification true --report analysis.json --comparison-report comparison.html --appendix
.\MsaGen-cli.exe --open-study analysis.json
.\MsaGen-cli.exe --replay-report generated.json --output restored.csv
.\MsaGen-cli.exe --no-config --batch data.csv --batch restored.csv --unit mm --report batch.json
```

## 选择文件与列

`--output` 按扩展名选择 CSV 或 XLSX。`--csv-format default` 生成宽表，`--csv-format long` 生成长表。`--encoding` 控制 CSV 导出，`--input-encoding auto|utf-8|ansi` 只控制 CSV 读取。`--columns 3,1,2,4,5` 表示操作员在第 3 列、部件在第 1 列、轮次在第 2 列、读数在第 4 列，标准序号在第 5 列，最后一项可省略。工作簿可加 `--sheet "复测 数据"`。六行无标签宽表使用 `--replicates 2` 或 `--replicates 3`。

`--comparison-report` 只接受 `.html`、`.htm`、`.pdf`。显式路径从当前工作目录计算，默认保留同名文件。确需替换时才使用 `--overwrite`。多项导出中途失败时，请查看错误输出列出的已保存文件。

## 种子与文件还原

`--seed` 决定生成候选顺序，提前超时可能影响最终选择。`--run-seed` 独立控制长表顺序。包含导出清单的模拟研究记录可直接用矩阵、文件设置和排序种子重建文件，通过 SHA-256 核对后写入。导入数据的研究记录标为 `analysis_only=true`，可只读复核。`--open-study` 只读核对记录的版本、摘要及复算结果。记录隐去首选目录，仍含测量值、操作员姓名和文件基本名，分享前请检查。

## 批量清单

每批 1～256 个文件。将下例保存为 `list.json`。相对路径从清单所在目录计算。每项可另填 `sheet`、`replicates`、`columns`、`encoding`。

```json
[
  {"file": "data.csv", "unit": "mm", "encoding": "utf-8"},
  {"file": "restored.csv", "unit": "mm", "columns": "2,3,4,5,1"}
]
```

```powershell
.\MsaGen-cli.exe --no-config --batch-manifest list.json --report grouped.json
```

单位、研究设计、操作员、规格和分析口径相同的项目才会分组比较。未声明单位时逐项列示。趋势按清单顺序排列。复核趋势时请另行确认采集时间和判定标准。取消或部分失败时保留已完成项目和未处理清单，命令返回非零状态。批量报告始终另存为新文件。

## 脚本调用

成功时从标准输出读取 JSON，失败原因写入标准错误流。帮助、版本、许可和初始化命令只输出文本。PowerShell 可用 `$LASTEXITCODE` 检查退出码。

| 退出码 | 含义 | 建议 |
| --- | --- | --- |
| `0` | 操作成功 | 核对输出文件和研究标识 |
| `1` | 配置、计算或文件操作失败，任务取消或批量部分失败 | 查看错误信息，核对已写入的文件和批量失败清单 |
| `2` | 参数或文件预检失败 | 检查路径、扩展名、参数组合与取值范围 |

常规命令只读公共配置，命令行参数优先。单独运行 `.\MsaGen-cli.exe --init` 可以创建缺失的配置文件。需要仅使用命令行参数和默认值时加 `--no-config`。打开或还原研究记录时使用记录中保存的设定。
