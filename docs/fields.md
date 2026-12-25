# MsaGen v1.0 字段对照表

[返回首页](../README.md) · [使用指南](guide.md) · [命令行](cli.md)

字段路径以 `settings.json` 的根对象为起点。表中的「空」表示 JSON 的 `null`，「留空」表示空字符串。测量值、规格、中心和标准差使用同一单位，下文以毫米为例。百分比目标直接填 10 表示 10%，容许偏差 0.1 个百分点对应 9.9%～10.1%。

## 研究设计和生成

| 界面与字段 | 单位或范围 | 默认值 | 填写示例 | 不符合条件时 |
| --- | --- | --- | --- | --- |
| 格式标识 `schema` | 固定字符串 | `MsaGen.config/1` | `MsaGen.config/1` | 核对文件类型，未知字段、缺项及重复键均会被拒绝 |
| 操作员数 `design.operators` | 人 | 3 | 2 | 只支持 2 或 3 人 |
| 重复测量次数 `design.replicates` | 每人每件的轮数 | 3 | 2 | 只支持 2 或 3 轮，各子组须相同 |
| 部件数 `design.parts` | 件 | 10 | 8 | 填 5～10 的整数 |
| 默认操作员 `design.operator_names` | 3 个名称 | 均留空，依次用 A/B/C | 张工、李工、王工 | 启用的名称须唯一，不含换行或控制字符 |
| 规格下限 `specification.lsl` | mm | 空 | 9 | 双侧时必须小于上限 |
| 规格上限 `specification.usl` | mm | 空 | 11 | 双侧时必须大于下限 |
| 规格内生成 `specification.compliance` | `strict` / `relaxed` | `strict` | `relaxed` | 严格模式至少需要一侧规格 |
| 数据中心 `generation.center` | mm | 空 | 10 | 核对中心、规格和可用测量刻度 |
| 生成优先级 `generation.priority` | `center` / `indicators` | `center` | `indicators` | 优先级不放宽约束 |
| 要求近似正态 `generation.require_normality` | 开关 | 关 | 开 | 查看被正态筛选淘汰的次数 |
| 部件分布 `generation.part_sampling` | 取样方式 | `default` | `even` | 可选项见命令行 `--help` |
| 测量值波动 `generation.residual_model` | 标准 / 子组波动不等 | `standard` | `varied` | 核对波动模式和生成精度 |
| 生成尺度 `generation.scale_mode` | 自动 / 参考总变异 | `auto` | `reference_tv_sd` | 单侧或无规格时须提供参考尺度 |
| 参考总变异标准差 `generation.reference_tv_sd` | mm | 空 | 0.25 | 填正数，未填时可使用历史标准差 |
| 最低部件跨度 `generation.minimum_part_span_pct` | 规格宽度的百分比 | 空 | 60 | 须有双侧规格，取值大于 0 且不超过 100 |
| 小数位数 `generation.decimal_places` | 位 | 4 | 6 | 填 0～10 的整数，刻度过粗可能无法满足目标 |
| 数据生成种子 `generation.seed` | 有符号 64 位整数 | 空 | 123 | 留空时自动选取，提前超时可能改变最终选择 |
| 候选数据集上限 `generation.max_attempts` | 次 | 5000 | 20000 | 填 1～1000000 的整数 |
| 搜索时限 `generation.timeout_seconds` | 秒 | 30 | 60 | 填 0.01～3600，耗尽预算仅说明本次未找到结果 |

## 指标约束和分析

| 界面与字段 | 单位或范围 | 默认值 | 填写示例 | 不符合条件时 |
| --- | --- | --- | --- | --- |
| 重复性 `targets.EV_pct` | % | 空 | `--ev target:6:0.1` | 检查测量刻度和重复性变异 |
| 再现性 `targets.AV_pct` | % | 空 | `--av at_most:10` | 检查操作员差异和交互项 |
| 量具 R&R `targets.GRR_pct` | % | 空 | `--grr between:8:12` | 三项研究变异百分比范围均为 0～100，须同时可达 |
| 容差占比 P/T `targets.PT_pct` | % | 空 | `--pt target:12` | 须有正的有效容差，结果可超过 100% |
| 可区分类别数 ndc `targets.ndc` | 类 | 空 | `--ndc at_least:5` | 目标为正整数，GRR 为零时不可计算 |
| 百分比默认允许误差 `target_defaults.percentage_tolerance_pp` | 百分点 | 0.1 | 0.2 | 填 0～1000，单项误差优先 |
| ndc 默认允许误差 `target_defaults.ndc_tolerance` | 整数 | 0 | 1 | 填 0～1000000 的整数 |
| 分析方法 `analysis.method` | 均值极差法 / 方差分析法 | `crossed_xbarr` | `crossed_anova` | 置信区间及误分类推断用 ANOVA |
| 研究变异百分比 `analysis.percentage_basis` | 各项标准差 / TV | `sd_over_tv` | `sd_over_tv` | TV 为零时不计算百分比 |
| 标准差倍数 `analysis.study_multiplier` | 倍 | 6 | 5.15 | 填 0.000001～100，并与对照软件保持一致 |
| 交互项 `analysis.interaction` | 自动 / 保留 / 合并 | `auto` | `include` | 自动时 P 小于 α 才保留，P 等于 α 时合并 |
| 显著性水平 `analysis.interaction_alpha` | 概率 | 0.05 | 0.01 | 大于 0 且小于 1 |
| 独立分析容差 `analysis.tolerance` | mm | 空 | 2 | 填正数，优先于规格宽度，不改变生成边界 |
| 历史标准差 `analysis.historical_sd` | mm | 空 | 0.2 | 若小于 GRR，过程变异采用研究估计，检查生效说明 |
| 历史均值 `analysis.historical_mean` | mm | 空 | 10 | 核对单侧容差和误分类所用均值 |
| 过程变异来源 `analysis.process_variation` | 历史参考 / 研究数据 | `historical` | `study` | 无可用历史标准差时采用研究估计 |
| 误分类概率 `analysis.misclassification` | 开关 | 关 | 开 | 须有规格，条件概率分母为零时不能计算 |
| 置信区间 `analysis.confidence.enabled` | 开关 | 关 | 开 | 先选 ANOVA，再检查推断结果 |
| 置信水平 `analysis.confidence.level` | % | 95 | 90 | 范围 0.01～99.99，MLS 另受操作员人数和置信限类型限制 |
| 置信限类型 `analysis.confidence.bound` | 双侧 / 下限 / 上限 | `both` | `upper` | 单侧未请求的一端不作零值解释 |
| 区间算法 `analysis.confidence.method` | MLS / Satterthwaite | `mls` | `satterthwaite` | 对比区间前先核对算法、置信水平和置信限类型 |

## 文件和图表

配置中的目录留空或使用相对路径时以系统桌面为起点。显式命令行文件路径相对当前工作目录。名称不含扩展名，可用 `[DATETIME]` 等变量。测量文件名与记录文件名必须不同。

| 界面与字段 | 取值 | 默认值 | 填写示例 | 不符合条件时 |
| --- | --- | --- | --- | --- |
| 导入目录 `input.directory` | 路径 | 留空 | `测量资料` | 选择可读目录 |
| 导入名称 `input.filename` | 文件基本名 | `MsaGen_Data` | `测量值` | 可留空直接浏览文件，名称中无需附扩展名 |
| 导出目录 `output.directory` | 路径 | 留空 | `研究结果` | 检查目录和写权限 |
| 导出名称 `output.filename` | 文件基本名 | `MsaGen_Data` | `测量_[DATETIME]` | 避免保留字符和无效变量 |
| 文件类型 `output.file_type` | CSV / XLSX | `csv` | `xlsx` | 显式输出路径使用对应扩展名 |
| CSV 编码 `output.encoding` | 五种编码 | `utf-8` | `utf-8-sig` | ANSI 无法表达名称时改用 UTF-8 BOM |
| 同名处理 `output.existing_file` | 追加序号 / 覆盖 | `number` | `number` | 命令行显式指定路径时，覆盖还需 `--overwrite` |
| 数据布局 `output.format` | 宽表 / 长表 | `default` | `long` | 需要随机运行顺序时选择长表 |
| 运行顺序 `output.run_order.mode` | 标准 / 全部随机 / 操作员内随机 | `standard` | `within_operator` | 宽表按固定行序排列 |
| 随机化操作员 `output.run_order.randomize_operators` | 开关 | 关 | 开 | 仅在操作员内随机时生效 |
| 排序种子 `output.run_order.seed` | 正整数 | 空 | 456 | 不得超过 9223372036854775807 |
| 标准序号 `output.run_order.store_standard_order` | 开关 | 关 | 开 | 长表的 StdOrder 应与三项身份相符 |
| 数据静默保存 `output.silent.csv` | 开关 | 关 | 开 | 同时适用于 CSV 和 XLSX，先核对目录 |
| 图表静默保存 `output.silent.charts` | 开关 | 关 | 开 | 保存失败时检查目录及文件名 |
| 报告静默保存 `output.silent.comparison_report` | 开关 | 关 | 开 | PDF 打印不可用时改为 HTML |
| 图表目录 `output.charts.directory` | 路径 | 留空 | `分析图` | 检查目录和写权限 |
| 图表名称 `output.charts.filename` | 文件基本名 | `MsaGen_Charts` | `图表_[DATETIME]` | 检查变量 |
| 风格 `output.charts.style` | 默认 / Origin | `default` | `origin` | 编辑和重置只影响所选风格 |
| 图表格式 `output.charts.format` | PNG、JPEG、PDF、SVG | `png` | `svg` | 扩展名与格式须一致 |
| 导出范围 `output.charts.scope` | 单图 / 组合 | `current` | `combined` | 组合至少选择一张图 |
| 组合列数 `output.charts.columns` | 列 | 2 | 1 | 仅支持 1、2 列 |
| 单图宽度 `output.charts.panel_width` | 像素 | 1800 | 2400 | 选择 1200、1800 或 2400 |
| 组合内容 `output.charts.included` | 图表名数组 | 除直方图外的六张图 | `["histogram"]` | 不可包含重复或未知图名 |
| 方法对比报告目录 `output.comparison_report.directory` | 路径 | 留空 | `研究报告` | 检查目录和写权限 |
| 方法对比报告名称 `output.comparison_report.filename` | 文件基本名 | `MsaGen_Comparison` | `方法_[DATETIME]` | 检查名称变量 |
| 方法对比报告格式 `output.comparison_report.format` | PDF / HTML | `pdf` | `html` | 未识别的报告扩展名会在写入前被拒绝 |

## 跨软件复核

### 因子与响应

`Operator` 表示操作员，`Part` 表示部件，`Trial` 表示重复轮次，`Measurement` 是响应值。保留 `Trial` 检查重复是否齐全，`StdOrder` 用于核对标准顺序。两者均不作为独立分析因子。

| 工具 | 因子和响应 | 复核重点 |
| --- | --- | --- |
| Minitab | 零件号用 Part，操作员用 Operator，测量数据用 Measurement | 交叉量具研究，核对两种方法、交互项与研究变异倍数 |
| SPSS | Part、Operator 作为随机因子，Measurement 为因变量 | 区分完整和合并模型，核对平方和、自由度与方差分量 |
| JMP | Part、Operator 设为名义型，Measurement 设为连续型 | 核对交叉设计、负分量处理及容差定义 |
| Origin | 每行一次读数，操作员与部件作分类因子 | 导入后先检查行序和精度，再核对交叉模型 |
| MATLAB | `{T.Part,T.Operator}` 为因子，`T.Measurement` 为读数 | 对照 `anovan` 与 `gagerr` 时统一随机效应、模型和倍数 |

不同工具提供的统计量不同。先核对原始读数和模型，再区分软件直接给出的值与根据分量换算的结果。缺少的统计量留空。

### 读数、模型与显示精度

使用同一份读数，先校验操作员、部件和轮次的对应关系，再统一随机效应模型、交互项策略、研究变异倍数和容差。分析用的均值、方差及交互项判定均在显示舍入前计算。

- **模型选择**　在自动模式下，交互项 P 值小于 α 时自动保留。P 值达到阈值或无法计算时合并入重复性误差。分母均方为零而分子为正时，F 超出有限范围，P 取 0。分子分母都为零时，F 和 P 均不可计算。界面以「—」表示空值，JSON 使用 `null`。
- **ndc**　按 `max(1, floor(1.41 × PV / GRR))` 计算，GRR 为零时不可计算。可从方法对比或 JSON 的 `metrics.study.ndc_unrounded` 核对取整前的值。若其他工具使用 √2、四舍五入或不同下限，请同时对照 PV 和 GRR。
- **P/T 与误分类**　优先使用独立分析容差，其次取双侧规格宽度。单侧规格使用参考均值到限值距离的两倍，宽度为零时不可计算。历史均值与历史标准差会影响误分类概率，核对时还需确认双方采用的过程分布。
- **读数与控制限**　能往返为同一读数的十进制值在可用刻度上计算差值。图表遇到大基准、小量差时会标出基准，明细中的均值偏差与控制图共用同一坐标。等于控制限的点计入界内。直方图在分界点处归入右侧箱，最大值计入最后一箱。

输入读数以双精度数保存。如果不同文本在读入时已映射为同一个数，无法恢复原始差异。处理高精度仪器数据时，可在导出测量文件前先减去统一基准，并同样平移规格限和参考均值。
