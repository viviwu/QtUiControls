# addressbook —— 配置驱动的表格 / 表单 / 持久化示例

一个**完全独立**的 Qt 6 Widgets 工程：以通讯录的增删改查为例，演示 `QTableView` 展示数据、弹窗表单录入、搜索与多后端持久化。  
它同时把**所有非业务能力**提炼成可复用的通用框架 `recordframework`：业务侧只需要一份 JSON 配置、一份示例数据和一个极简 `main.cpp`。

![addressbook 主界面](docs/screenshot.png)

| 编辑弹窗（双击表格行） | 新建弹窗（点击「新建联系人」） |
| --- | --- |
| ![编辑弹窗](docs/dialog_edit.png) | ![新建弹窗](docs/dialog_create.png) |

校验失败时字段标红、底部出现汇总提示，弹窗保持打开不丢失输入：

![校验失败状态](docs/dialog_error.png)

## 特点

- **配置驱动**：表格列、表单字段、控件类型、校验规则、默认值、只读 / 自动填充、列宽、单元格样式全部来自 `config/addressbook.json`。新增字段只改配置，不改 C++。
- **列表 + 弹窗式编辑**：主窗口只负责表格与搜索；点击「新建」弹出空白表单，**双击任意行**弹出回填后的编辑弹窗（也可按 Enter），保存 / 取消 / 删除都在弹窗内完成，弹窗为无边框圆角卡片、可拖动标题栏。
- **两种枚举字段**：
  - **数字枚举 `enum`**：`options` 为 `[{"value": 0, "label": "未知"}, ...]`，**存储数字**、**界面显示 label**（表单下拉框与表格列均显示文字，排序按数字）。通讯录的「性别」即 `0=未知 / 1=男 / 2=女 / 3=其他`。
  - **字符串枚举 `optionstr`**：`options` 为有限候选词数组，如 `["KCBP", "KDVIP", "ATP"]` 或 `["手动录入", "名片扫描", "批量导入", "接口同步"]`，原样存储字符串；表单为带占位项的下拉框，必填时拦截未选择。两种类型在表格中都可按选项序号着色为胶囊标签。
- **通用框架与业务分离**：
  - `framework/`：`Field` 元数据、`RecordSchema`、校验与生命周期、动态表单、编辑弹窗、通用表格模型 / Delegate、ViewModel、主窗口、三种存储后端、应用入口。代码中**没有任何 `Contact` / `联系人` 硬编码**。
  - `src/main.cpp`：仅 20 行，加载配置并启动 `RecordApp`。
  - `config/addressbook.json` + `config/addressbook.seed.json`：通讯录的全部业务定义与示例数据。
- **ViewModel / 数据模型 / 视图分离**：`RecordRepository`（存储）→ `RecordViewModel`（状态与 CRUD 编排）→ `RecordTableModel`（Qt 表格模型）→ `RecordManagerWindow` / `RecordEditDialog` / `RecordFormWidget`（视图）。
- **动态表单**：按字段类型自动映射控件；区分可编辑 / 只读字段；自动收集为扁平 `QJsonObject`；统一校验并标红错误字段。
- **多存储后端**：同一套配置可切换 SQLite、JSON 文件、CSV 文件；SQLite 使用 `Qt6::Sql` + `QSQLITE` 驱动。
- **配置加字段自动兼容旧数据**：SQLite 打开时自动 `ALTER TABLE` 补列；JSON / CSV 读取旧数据时补默认值，下次保存写入新字段。
- **完整交互**：实时搜索（180ms 防抖、多关键词 AND）、表头排序、删除确认、空状态页、Toast 提示、弹窗未保存修改确认、快捷键（`Ctrl+N` 新建弹窗、弹窗内 `Ctrl+S` 保存、`Ctrl+F` 搜索、`Esc` 取消）。

## 目录结构

```text
addressbook/
├── CMakeLists.txt
├── config/
│   ├── addressbook.json          # 业务字段、界面文案、存储默认值
│   └── addressbook.seed.json     # 10 条示例联系人
├── framework/                    # 通用框架 recordframework（静态库）
│   ├── model/
│   │   ├── field.h/.cpp               # Field 元数据（类型 / 校验 / 自动填充 / 展示样式）
│   │   ├── record_schema.h/.cpp       # RecordSchema：由配置生成，描述表 / 表单 / 搜索
│   │   ├── record_validator.h/.cpp    # 归一化 + 校验（表单与存储共用）
│   │   ├── record_lifecycle.h/.cpp    # 新增 / 更新时的主键、时间戳、只读字段处理
│   │   ├── record_search.h/.cpp       # 内存多关键词搜索
│   │   └── record_table_model.h/.cpp  # 通用 QAbstractTableModel
│   ├── storage/
│   │   ├── record_repository.h/.cpp   # 仓储基类（模板方法）+ 存储后端工厂
│   │   ├── sqlite_record_repository.h/.cpp
│   │   ├── json_record_repository.h/.cpp
│   │   ├── csv_record_repository.h/.cpp
│   │   └── csv_codec.h/.cpp           # RFC 4180 风格 CSV 编解码
│   ├── viewmodel/
│   │   └── record_view_model.h/.cpp   # 搜索、选中、增删改、信号
│   ├── view/
│   │   ├── record_form_widget.h/.cpp      # 动态表单
│   │   ├── record_edit_dialog.h/.cpp      # 新建 / 编辑模态弹窗（表单 + 校验 + 删除入口）
│   │   ├── record_table_delegate.h/.cpp   # 布尔 / 枚举 / 候选词胶囊、星级评分
│   │   ├── record_theme.h/.cpp            # 通用 QSS
│   │   └── record_manager_window.h/.cpp   # 通用主窗口（表格 + 搜索 + 弹窗调度）
│   └── app/
│       ├── record_config.h/.cpp           # 加载配置文件
│       ├── record_app.h/.cpp              # 命令行、存储选择、截图
│       └── record_app_autotest.cpp        # 通用端到端自测
├── src/main.cpp
├── tests/
│   ├── CMakeLists.txt
│   ├── tst_recordframework.cpp   # 框架单元测试（三种后端、表单、弹窗、模型、ViewModel）
│   └── tst_addressbook.cpp       # 通讯录集成测试 + 只改配置新增字段测试
└── docs/                         # screenshot.png、dialog_edit.png、dialog_create.png、dialog_error.png
```

## 快速开始

依赖：Qt 6（Widgets、Sql、Test；SQLite 需要 `QSQLITE` 驱动）、CMake ≥ 3.16、C++17。

```bash
cd addressbook
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
ctest --test-dir build --output-on-failure
```

运行（默认使用 SQLite，首次为空时自动写入示例数据）：

```bash
./build/addressbook
```

默认数据库写入系统应用数据目录（`QStandardPaths::AppDataLocation`，macOS 通常为 `~/Library/Application Support/RecordFramework/addressbook/addressbook.db`）。也可以用 `--data` 指定路径。

### 命令行选项

| 选项 | 说明 |
| --- | --- |
| `--config <path>` | 指定配置文件，默认 `config/addressbook.json` |
| `--storage sqlite\|json\|csv` | 覆盖配置中的存储后端 |
| `--data <path>` | 数据文件 / 数据库路径；不指定时写入应用数据目录（文件名为配置中的 `storage.file`） |
| `--memory` | 使用 SQLite 内存数据库，退出后不保留数据（适合演示 / 截图） |
| `--no-seed` | 存储为空时不写入示例数据 |
| `--shot <png>` | 渲染主窗口并保存截图后退出 |
| `--shot-dialog <png>` | 打开新建 / 编辑弹窗并保存截图后退出 |
| `--dialog-mode create\|edit` | 配合 `--shot-dialog`：截取新建弹窗或编辑弹窗（默认 `edit`） |
| `--autotest` | 运行内置端到端自测（使用内存 SQLite + 示例数据）后退出 |
| `-h / --help`、`-v / --version` | 帮助与版本 |

```bash
# 三种存储后端体验
./build/addressbook --storage sqlite --data ./data/addressbook.db
./build/addressbook --storage json   --data ./data/addressbook.json
./build/addressbook --storage csv    --data ./data/addressbook.csv

# 离屏截图与自测
QT_QPA_PLATFORM=offscreen ./build/addressbook --memory --shot docs/screenshot.png
QT_QPA_PLATFORM=offscreen ./build/addressbook --memory --shot-dialog docs/dialog_edit.png
QT_QPA_PLATFORM=offscreen ./build/addressbook --memory --dialog-mode create --shot-dialog docs/dialog_create.png
QT_QPA_PLATFORM=offscreen ./build/addressbook --autotest
```

## 配置说明

`config/addressbook.json` 顶层字段：

| 键 | 说明 |
| --- | --- |
| `name` | 存储标识 / SQLite 表名，必须是合法标识符（字母或下划线开头） |
| `title` / `windowTitle` / `subtitle` | 界面主标题、窗口标题、副标题 |
| `recordLabel` | 单条记录称呼，用于「新建联系人」「联系人详情」「未选择联系人」等通用文案 |
| `displayField` | 用于提示语、删除确认、标题展示的 `string` 字段 |
| `searchPlaceholder` | 搜索框占位提示 |
| `searchFields` | 参与关键词搜索的字段；缺省为全部 `string` 与 `optionstr` 字段 |
| `storage.backend` | 默认存储后端：`sqlite`（默认）/ `json` / `csv` |
| `storage.file` | 默认数据文件名（位于应用数据目录） |
| `storage.seedFile` | 空库时导入的示例数据 JSON（相对配置文件目录） |
| `fields` | 字段定义数组，**顺序即表单顺序，也是表格列顺序（`inTable=true` 的字段）** |

### 字段（`Field`）配置项

| 键 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `key` | string | 必填 | 字段标识，也是 JSON / CSV 列名 / SQLite 列名 / 表单 JSON 键 |
| `name` | string | 同 `key` | 显示名称（表单标签、表头） |
| `type` | string | `string` | `string` / `int` / `double` / `bool` / `date` / `datetime` / `enum`（数字枚举）/ `optionstr`（字符串候选词，全小写；也兼容 `option_str` / `option-str` / `option` / `options` / `select` / `stringenum`） |
| `default` | 任意 | 类型零值 | 默认值；日期用 `YYYY-MM-DD`，日期时间用 ISO 8601；`enum` 为选项 `value`（或 label）；`optionstr` 为空串或 `options` 中的某一项 |
| `editable` | bool | `true` | `false` 为只读字段；`autoFill` 非空时强制只读 |
| `required` | bool | `false` | 必填（仅对可编辑字段生效）；`optionstr` 必填时不能停留在占位项；数字枚举始终有合法值，`required` 不适用 |
| `inTable` | bool | `true` | 是否作为表格列显示 |
| `width` | int | 按类型估算 | 表格列宽（像素） |
| `placeholder` | string | 空 | 输入占位 / 说明；`bool` 类型作为复选框文案；日期类作为「未填写」时的展示文本；`optionstr` 作为下拉框首项（未选择）文案，缺省「请选择」；`enum` 不使用 |
| `options` | array | 空 | **`enum` / `optionstr` 必填**：`enum` 为 `[{"value": 0, "label": "未知"}, ...]`（`value` 唯一、`label` 唯一）；`optionstr` 为字符串数组（非空且不重复），如 `["KCBP", "KDVIP", "ATP"]` |
| `multiline` | bool | `false` | `string` 字段使用多行文本框（`QPlainTextEdit`） |
| `min` / `max` | number | 无 | `int` / `double` 的取值范围，超出自动裁剪 |
| `step` | number | `1.0` | `double` 步进 |
| `decimals` | int | `2` | `double` 小数位（表单、表格显示、归一化共用） |
| `suffix` | string | 空 | 数字控件后缀，如 ` 级`、` 分` |
| `pattern` / `patternHint` | string | 空 | 非空字符串的正则校验及失败提示 |
| `autoFill` | string | `none` | `primaryKey`（整型自增主键，必须且只能有一个）/ `createdAt` / `updatedAt` |
| `tableStyle` | string | `default` | `badge`（布尔 / 枚举胶囊）/ `stars`（`double` 星级评分） |
| `trueText` / `falseText` | string | `是` / `否` | 布尔字段在表格 / 胶囊中的文案 |

### 字段类型 → 控件 / 存储映射

| `type` | 表单控件 | 只读时 | 表格显示 | JSON / CSV 值 | SQLite 列类型 |
| --- | --- | --- | --- | --- | --- |
| `string` | `QLineEdit`；`multiline=true` 时 `QPlainTextEdit` | `setReadOnly(true)` + 灰底 | 文本，左对齐；`displayField` 加粗 | 字符串 | `TEXT` |
| `int` | `QSpinBox`（无按钮，支持键入 / 滚轮 / ↑↓） | `setReadOnly(true)` | 居中数字；`autoFill=primaryKey` 时列宽默认 56 | 数字 | `INTEGER` |
| `double` | `QDoubleSpinBox`（小数位 / 范围 / 步进 / 后缀） | `setReadOnly(true)` | `tableStyle=stars` 时星级 + 数值；否则数值居中 | 数字 | `REAL` |
| `bool` | `QCheckBox`（文案取 `placeholder`） | `setEnabled(false)` + 灰字 | `badge` 胶囊（`trueText` / `falseText`） | `true` / `false` | `INTEGER`（0/1） |
| `date` | `QDateEdit`（日历弹窗，格式 `yyyy-MM-dd`） | `setReadOnly(true)`、无按钮 | `yyyy-MM-dd` | ISO 日期字符串，空为 `""` | `TEXT` |
| `datetime` | `QDateTimeEdit`（格式 `yyyy-MM-dd HH:mm`） | `setReadOnly(true)`、无按钮 | `yyyy-MM-dd HH:mm` | ISO 日期时间字符串 | `TEXT` |
| `enum`（数字枚举） | `QComboBox`（显示 `label`，item data 为 `int value`；无占位项） | `setEnabled(false)` + 灰底 | 显示 `label`；`tableStyle=badge` 时按选项下标着色为胶囊 | 数字（JSON number / CSV 数字文本） | `INTEGER` |
| `optionstr`（字符串候选词） | `QComboBox`（首项为占位项，值为 `""`；其余项为 `options` 候选词） | `setEnabled(false)` + 灰底 | 显示候选词；`tableStyle=badge` 时按候选词下标着色为胶囊，空值灰色「—」 | 字符串（空串表示未选择） | `TEXT` |

说明：日期 / 日期时间控件用「最小值 = 1900-01-01 00:00」作为空值哨兵，此时显示 `placeholder`（如「未填写」「保存后自动生成」）；`values()` 收集到的是 `""`。

### 数字枚举（`enum`）—— 存储数字，界面显示文字

以通讯录的「性别」为例（`0=未知 / 1=男 / 2=女 / 3=其他`）：

```json
{
  "key": "gender",
  "name": "性别",
  "type": "enum",
  "default": 0,
  "inTable": true,
  "width": 68,
  "options": [
    { "value": 0, "label": "未知" },
    { "value": 1, "label": "男" },
    { "value": 2, "label": "女" },
    { "value": 3, "label": "其他" }
  ],
  "tableStyle": "badge"
}
```

- **存储**：JSON 中为数字（`"gender": 2`），SQLite 列为 `INTEGER`，CSV 写入数字文本（`2`），读回统一归一化为 `int`。
- **表单**：`QComboBox` 只包含 `options`（无占位项），显示 `label`、item data 为 `value`；`default` 合法时默认选中它，未配置 `default` 时取第一个选项；`values()` 收集到的是 `int`。
- **表格**：`DisplayRole` 返回 `label`（如「女」），`RawValueRole` / `SortRole` 返回 `int value`，排序按数字而不是按文字；`tableStyle=badge` 按选项下标从 5 色板取色画胶囊。
- **校验与归一化**：数字、数字字符串或 `label` 都可解析为合法枚举值（方便手写示例数据 / 旧数据）；不在 `options` 中的数字（如 `9`）或无法识别的文本会被校验拒绝并提示「9不是有效的性别选项（可选：0=未知 / 1=男 / 2=女 / 3=其他）」，不会被静默改成默认值。
- **搜索**：数字枚举按存储的数字参与搜索（SQLite 列为 `INTEGER`），不按 `label` 搜索，因此默认不加入 `searchFields`；需要按数字搜索时可显式加入。

### 字符串枚举（`optionstr`）—— 有限候选词数组

以「来源」为例（也适用于「交易柜台类型：KCBP / KDVIP / ATP」这类候选词）：

```json
{
  "key": "source",
  "name": "来源",
  "type": "optionstr",
  "default": "",
  "required": true,
  "inTable": true,
  "width": 96,
  "placeholder": "请选择来源",
  "options": ["手动录入", "名片扫描", "批量导入", "接口同步"],
  "tableStyle": "badge"
}
```

- **存储**：候选词原文，JSON / CSV / SQLite 均为字符串，SQLite 列为 `TEXT`。
- **表单**：`QComboBox` 第 0 项为占位项（文本取 `placeholder`，值 `""`），之后依次是 `options`；`default` 为合法候选词时默认选中它，否则停在占位项；只读字段禁用并显示灰底。
- **校验与归一化**：必填且停留在占位项时提示「请选择来源」；非空值不在 `options` 中（程序化写入 / 旧数据）时提示「陌生拜访不是有效的来源选项（可选：手动录入 / 名片扫描 / 批量导入 / 接口同步）」，不会被静默回退；空值回退到 `default`（默认值也非法则为空串）。
- **表格**：默认显示候选词；`tableStyle: "badge"` 时按候选词下标着色画胶囊，空值显示灰色「—」。
- **搜索**：`optionstr` 默认参与关键词搜索（与 `string` 相同），SQLite 中该列为 `TEXT`，`LIKE` 直接生效。
- **配置校验**：`options` 为空、包含空串、存在重复值，或 `default` 不在 `options` 内，都会在加载配置时报错；`enum` 的 `options` 若写成字符串数组、或 `optionstr` 写成对象数组，也会在解析阶段报错。

### 自动填充字段

- `autoFill: "primaryKey"`：整型自增主键。新增时由存储层生成，更新时保持不变。
- `autoFill: "createdAt"`：新增时写入当前时间，更新时保留原值（即使表单 / 入参试图覆盖）。
- `autoFill: "updatedAt"`：新增与每次更新时写入当前时间。
- 非自动的只读字段（`editable: false` 且 `autoFill` 为空）在更新时保留原值。

## 只改配置新增字段

例如给通讯录加一个「微信号」：

1. 在 `config/addressbook.json` 的 `fields` 数组中追加（位置决定表单顺序）：

```json
{
  "key": "wechat",
  "name": "微信号",
  "type": "string",
  "default": "",
  "inTable": true,
  "width": 110,
  "placeholder": "微信号"
}
```

2. 重启 `addressbook`。无需改 C++、无需手工迁移：
   - 表单自动多出「微信号」输入框，`values()` / `setValues()` 自动包含 `wechat`；
   - 表格自动多出一列（`inTable: true`），排序、列宽自动生效；
   - SQLite：打开时检查 `PRAGMA table_info`，自动 `ALTER TABLE contacts ADD COLUMN "wechat" TEXT`，旧记录读出时补默认值 `""`；
   - JSON / CSV：旧文件读取时自动补默认值，下一次写入时落盘新字段（CSV 表头同步更新）；
   - 如果希望参与搜索，把 `wechat` 加进 `searchFields` 即可；如果是必填，加 `"required": true` 即可；如果希望出现在示例数据里，在 `addressbook.seed.json` 中补上对应键（旧示例数据不补也会用默认值）。

自动化测试 `tst_addressbook::configDrivenNewField` 正是对 SQLite / JSON / CSV 三种后端执行上述流程：旧配置写入数据 → 新配置重新打开 → 旧记录补默认值 → 新字段更新与新增 → 重新打开校验持久化。

## 架构与职责

```text
配置文件 (addressbook.json)
        │  RecordConfig::loadFromFile
        ▼
RecordSchema ──► RecordValidator / RecordLifecycle（归一化、校验、自动填充）
        │
        ├──► RecordFormWidget        （Field → 控件；values() / setValues() / validate()）
        │        ▲
        │        └── RecordEditDialog（模态弹窗：新建 / 编辑、校验汇总、删除入口、未保存确认）
        ├──► RecordTableModel        （schema.tableFields() → 列；Display / Sort / Raw 角色）
        └──► RecordRepository        （抽象基类，公共流程在基类）
                ├── SqliteRecordRepository
                ├── JsonRecordRepository
                └── CsvRecordRepository
                        │
                        ▼
                RecordViewModel（列表、关键词、当前记录、CRUD、信号）
                        │
                        ▼
                RecordManagerWindow（搜索、表格、新建按钮、双击编辑、表头删除、Toast）
                        │  exec() 弹窗
                        ▼
                RecordEditDialog ── Accepted ──► ViewModel.createRecord / updateRecord
```

### 数据层

- **记录表示**：统一使用扁平 `QJsonObject`（如 `{"id": 1, "name": "林晓雯", "gender": 2, "source": "手动录入", "rating": 4.8, "favorite": true, "birthday": "1990-05-18", ...}`），字段值类型由 `Field.type` 约束；`RecordValidator::normalizeRecord()` 负责把任意输入归一化为规范值。
- **`RecordRepository` 基类**：`open / list / findById / insert / update / remove / count / seedIfEmpty / seedFromJsonFile` 为公共非虚接口，统一完成 schema 校验、归一化、字段校验、主键 / 时间戳自动填充、按主键回读与错误文案。新增后端只需继承并实现受保护的 `openStorage / closeStorage / query / fetch / insertRecord / updateRecord / deleteRecord / countRecords`。
- **SQLite**：表名与列名来自 schema，列类型按字段类型映射；`PRAGMA table_info` 检测缺列并 `ALTER TABLE`；搜索使用 `CAST(col AS TEXT) LIKE :k ESCAPE '\'`，按 token 拆分并以 `AND` 组合，`%` / `_` / `\` 已转义。
- **JSON**：整个文件是记录对象数组，使用 `QSaveFile` 原子写入；读取时归一化并补齐缺失主键。
- **CSV**：UTF-8（带 BOM，便于 Excel 打开），首行为字段 `key`；`CsvCodec` 支持逗号、引号、换行与转义引号；写入时使用 `QSaveFile` 原子保存。
- **搜索**：`RecordSearch::matches` 与 SQLite 查询语义一致——关键词按空白拆分，全部命中才算匹配；每个关键词在 `searchFields` 任一字段中包含即可（ASCII 大小写不敏感）。

### ViewModel

`RecordViewModel` 不依赖任何 `QWidget`：

- 状态：`keyword()`、`currentId()`、`visibleCount()`、`totalCount()`、`currentRecord()`、`recordById(id)`。
- 操作：`reload()`、`setKeyword()`、`setCurrentRecord()`、`createRecord()`、`updateRecord()`、`deleteRecord()`。
- 信号：`modelReloaded()`、`currentChanged(id)`、`keywordChanged(keyword)`、`operationSucceeded(message)`、`operationFailed(message)`。
- 约定：新建成功后自动清空搜索条件并选中新记录；删除当前记录后选中原位置的下一条（没有则回到空状态）；更新时保留 `createdAt`、刷新 `updatedAt`；若当前记录被搜索条件过滤掉，`currentId` 归零并发出 `currentChanged(0)`。

### 视图层

- **`RecordTableModel`**：`QAbstractTableModel`，列来自 `schema.tableFields()`；自定义角色 `SortRole`、`RecordIdRole`、`FieldKeyRole`、`FieldTypeRole`、`RawValueRole`；`displayField` 加粗；数值 / 布尔 / 枚举 / 字符串候选词 / 日期居中；日期排序使用 ISO 字符串，布尔排序使用 1/0，数字枚举排序使用 `int value`，避免按显示文本排序。
- **`RecordTableDelegate`**：仅根据字段元数据绘制——布尔字段画胶囊，`tableStyle=badge` 的 `enum`（按 `value` 对应的选项下标取色）与 `optionstr`（按候选词下标取色）画胶囊（选中态变体，空值灰色「—」），`tableStyle=stars` 的 `double` 字段画 5 星（按 `min` / `max` 比例裁剪填充）并显示数值，其他字段交回默认 Delegate。
- **`RecordFormWidget`**：`setFields` / `setSchema` 重建表单；`setValues`、`resetToDefaults` 不触发 `valueChanged`；用户编辑时触发 `valueChanged(key)` 并清除该字段错误；`validate()` 标红并聚焦首个错误字段，同时发出 `validationFailed(messages)`。`enum` 与 `optionstr` 都使用带自绘箭头的 `QComboBox`：前者显示 label、data 为 int，后者带占位项、data 为字符串；只读字段禁用。
- **`RecordEditDialog`**：无边框圆角模态弹窗（标题栏可拖动，`Esc` 取消，`Ctrl+S` / 默认按钮保存），新建与编辑共用：
  - `Mode::Create`：空白表单（带默认值），保存按钮始终可用，不显示删除按钮；`Mode::Edit`：`setRecord()` 回填，仅修改后才启用保存，左下角显示「删除」。
  - `accept()` 先调用表单校验；失败时滚动到首个错误字段、底部显示「请先修正表单中标红的字段」，弹窗不关闭；通过后 `exec()` 返回 `Accepted`，调用方用 `values()` 取结果写入 ViewModel。
  - 删除按钮只发出 `deleteRequested()`，由主窗口确认并调用 `deleteRecord()`，成功后关闭弹窗。
  - 关闭（取消 / `Esc` / 窗口关闭）时若有未保存修改会弹出确认框；`setConfirmationsEnabled(false)` 可关闭确认，供自动化测试使用。
  - 弹窗打开时聚焦首个可编辑字段；字段过多时表单区域固定最大高度并出现滚动条。
- **`RecordManagerWindow`**：只读取 `RecordSchema` 中的文案与字段，不含任何业务硬编码。主窗口只有顶部栏（图标、标题、搜索、`＋ 新建联系人`）与表格卡片；表格用 `QSortFilterProxyModel` 按 `SortRole` 排序；`doubleClicked` 或选中行按 Enter 打开编辑弹窗；表头「删除」按钮删除当前行；搜索 180ms 防抖；空结果显示空状态页；操作结果以 Toast 提示。主窗口自身不再持有表单，也不存在「窗口级未保存状态」。

## 复用框架做新业务

1. 新建自己的 `config/<biz>.json`（可参考 `config/addressbook.json`，至少包含 `name`、`fields` 与一个 `autoFill: "primaryKey"` 的 `int` 字段），准备可选的种子数据 JSON。
2. 新建极简 `main.cpp`：

```cpp
#include "app/record_app.h"
#include <QApplication>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("RecordFramework");
    QCoreApplication::setApplicationName("myapp");   // 影响默认数据目录
    RecordApp recordApp;
    return recordApp.run(app, QStringLiteral("/path/to/config/mybiz.json"));
}
```

3. 在 CMake 中 `add_subdirectory(addressbook)` 后链接 `RecordFramework::RecordFramework`（或直接把 `framework/` 拷入工程并加入源文件）。
4. 如需新存储后端（如 HTTP API、Excel）：继承 `RecordRepository`，实现受保护虚函数，并在 `createRecordRepository()` 中注册。

## 测试与自测

```bash
ctest --test-dir build --output-on-failure
# 或直接运行
./build/tests/tst_recordframework
./build/tests/tst_addressbook
QT_QPA_PLATFORM=offscreen ./build/addressbook --autotest
```

- `tst_recordframework`：字段 / schema 配置解析与非法配置拦截（数字枚举与字符串枚举各自的 `options` 结构、缺 `options`、重复值 / 重复 label、默认值不在选项内、类型与 `options` 结构不匹配）；归一化与校验（必填、正则、数值四舍五入与裁剪、布尔文本、日期、数字枚举的数字 / label / 非法值、字符串枚举合法 / 空 / 未知值）；自动填充；动态表单映射（数字枚举无占位项、显示 label / data 为 int；字符串枚举占位项 + 候选词）、回填、收集、错误清除与字段重建；**SQLite / JSON / CSV 三种后端**的增删改查、搜索、持久化重开、两种枚举值落盘与非法枚举拒绝、并发数据字符（CSV 中的逗号 / 引号 / 换行）；**三种后端的 schema 加字段迁移**；表格模型角色与代理排序（数字枚举显示 label、按 value 排序）；ViewModel 全流程。
- `tst_addressbook`：真实配置与 10 条示例数据校验（15 个字段、11 个表格列、7 个搜索字段；性别为数字枚举 4 个选项、来源为 `optionstr` 4 个候选词；示例数据性别为数字、来源为字符串；按「名片扫描」搜索命中 3 条，非法数字枚举与非法候选词写入均被拒）；字段到控件映射（数字枚举 / 字符串枚举下拉框、只读、必填、校验错误清除）；主窗口端到端——**真实双击表格行**弹出编辑弹窗并保存、点击新建按钮弹出新建弹窗（必填拦截 → 邮箱格式拦截 → 填写保存）、搜索、表头连续删除进入空状态、清空搜索、新建弹窗取消、弹窗内删除、弹窗独立使用（修改后关闭不保存）；**只改配置追加 `wechat` 字段后三种后端的迁移与持久化**。
- `--autotest`：55 项通用端到端检查（不依赖 `name` / `phone` 等业务字段名，按 `displayField`、首个必填字段、首个数字枚举字段与首个 `optionstr` 字段自动定位），覆盖弹窗新建 / 编辑 / 删除 / 取消、必填与汇总提示、搜索、空状态、两种枚举下拉框修改与持久化。

## 当前限制

- 主键限定为单个整型自增字段（`type: int` + `autoFill: primaryKey`）；复合主键 / 字符串主键暂未支持。
- 记录为扁平结构，暂不支持嵌套对象 / 数组字段；`searchFields` 之外的字段不参与关键词搜索（SQLite 查询也只匹配配置的搜索字段）。
- 枚举均为单选：数字枚举 `enum` 的 `value` 限定为 `int` 且不支持多选；字符串枚举 `optionstr` 的候选词即存储值（没有独立 value / label）；数字枚举的 `label` 不参与关键词搜索（按存储数字搜索）。
- 弹窗表单为单列布局，字段很多时靠滚动查看；暂不支持字段分栏或分组折叠。
- 数据全部加载到内存后展示，未做分页 / 虚拟滚动，面向本地轻量数据管理场景。
- SQLite 配置迁移只增列不删列；删除配置字段后数据库旧列会保留但不再读写。修改字段类型不会自动迁移旧列数据，需自行处理。
- CSV / JSON 写入使用整文件原子替换，适合单进程桌面场景，未做并发写锁。
- 未做多语言国际化，界面文案为中文；`--memory` 仅对 SQLite 生效。
