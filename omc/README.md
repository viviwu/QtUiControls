# OMC —— 配置驱动的 CSP-OMC 运营运维管理端

基于 [`addressbook/framework`](../addressbook/README.md) 的通用记录框架 `recordframework` 重新实现的 **CSP-OMC 运营运维管理端**（Qt 6 Widgets）。
22 个菜单模块（8 个分组，另含 1 个隐藏子模块 `product_acct`）、登录站点、角色权限与业务动作**全部由一份 `config/omc.json` 驱动**，C++ 侧只有一套通用页面 `OmcModulePage` 与一套主窗口骨架；不接入任何行情 API（`quote_api` / `quote_spi`），也不含行情监测、状态栏行情组件。

模块字段、枚举与权限清单已对齐旧工程 OMC 的真实 OMS HTTP 接口响应（`/data/account`、`/data/order` 等）与旧视图模型的枚举字典；正常构建只有在线模式：登录窗口选择站点后经 `POST /login` 真实校验账号并建立会话，各模块的查询（服务端过滤 / 分页 / 日期范围）与增删改、业务动作全部直连接口，登录页不再提供演示入口。

需要离线演示或大规模 UI 测试时，使用编译期 `FAKE_DATA_MODE`（`-DOMC_FAKE_DATA_MODE=ON`）构建：`OmcApiClient` 在响应处注入由本地 `RecordRepository` 生成的 OMS 信封，不访问网络，但登录、接口参数构造、响应解析、`OmcRemoteRepository`、RBAC 与绑定/写接口全部走与在线相同的链路。`config/omc.seed.json` 由 `tools/fetch_seed.py` 从测试环境接口抓取，并追加旧工程大宗委托 / 成交 / 持仓样例，共 **11659 条**。

![OMC 登录窗口](docs/login.png)

| 工作台 | 资金账号（列表 + 筛选 + 业务动作） |
| --- | --- |
| ![工作台](docs/dashboard.png) | ![资金账号](docs/module_accounts.png) |

| 下单委托（只读交易数据） | 编辑弹窗（框架 `RecordEditDialog`） |
| --- | --- |
| ![下单委托](docs/module_orders.png) | ![编辑弹窗](docs/dialog_edit.png) |

| 角色权限配置（`QUDialog` 派生） | 重置密码（`QUInputDialog`） | 站点管理（`QUDialog` 派生） |
| --- | --- | --- |
| ![角色权限](docs/dialog_permissions.png) | ![重置密码](docs/dialog_password.png) | ![站点管理](docs/dialog_site.png) |

## 站在上帝视角的重构

旧工程 `/Users/viviwu/WorkSpace/csp/code/omc` 的需求是分期叠加的：每个模块一套 `*_view_model.cpp`、每个业务动作一段 if/else 胶水、弹窗与提示样式各写各的、主窗口菜单硬编码。本次重构把"重复出现的模式"一次性抽象掉，而不是把旧代码搬过来修修补补：

| 旧实现的重复/修补 | 重构后的做法 |
| --- | --- |
| 22 个模块各自实现 ViewModel / 表格 / 表单 | 全部由 `recordframework` 的 `RecordSchema` + `RecordViewModel` + `RecordTableModel` + `RecordFormWidget` 承载，**新增模块只写 JSON** |
| 菜单、标题、图标硬编码在 `main_window.cpp` | `omc.json` 的 `groups[].modules` 描述分组与顺序，`OmcMainWindow` 据此生成侧边栏 |
| 业务操作散落在各模块代码里 | 配置里声明 `actions`（`reset_password` / `permissions` / `roles` / `export` / 条件动作等），由 `OmcModulePage::runAction` 统一调度；右键菜单的动作与「刷新表单」顺序、按字段前缀条件显示（`when`）均在配置中声明；每个动作的接口方法、路径、`special_update` 与请求体模板（`$id` / `${field}` 占位）写在模块的 `api.actions` 中 |
| 模块间关联（管理人→产品/交易员、交易员→绑定账号/大V、产品→产品资金账号） | 配置 `links[]` 声明关联模块、外键、计数列、可绑定字段与在线接口；右键「新增绑定 / 解除绑定」、数量列双击只读查看均由通用页面驱动 |
| 状态文字/盈亏用 QSS 或单元格手工上色 | 框架 `EnumOption.tone` 七色胶囊、`TableStyle::Money` / `Pnl` / `Masked` 声明式渲染 |
| 每个模块各自拼接 HTTP 请求与解析响应 | `OmcApiClient` 统一处理 Cookie 会话、同步请求与 `{code,data,item_cnt,all_cnt,err_msg}` 信封；`OmcRemoteRepository` 把接口适配为通用 `RecordRepository`（`queryPage` 服务端分页 / 字段过滤 / 日期范围、增删改、动作模板） |
| 每个模块各自管理数据文件与初始化 | 在线模式由 `OmcRemoteRepository` 直连接口；`FAKE_DATA_MODE` 下由 `OmcApiClient` 将 OMS 信封交给统一解析，底层 `OmcFakeBackend` 通过 `OmcStore` + `JsonRecordRepository` 读写本地示例数据 |
| 登录/提示/输入弹窗样式不统一 | 复用 `QtUiControls/QUControl` 的 `QUDialog`、`QUNoticeDialog`、`QUInputDialog`、`QUSwitch`，全应用一套 `omcStyleSheet()` |
| 行情网关与行情监测混在业务里 | 只保留网关**会话监控**（`trade_gateway` / `market_gateway`，只读），不引入 `quote_api` / `quote_spi` 与行情状态栏 |
| 字段命名、枚举、权限编号靠翻旧代码 | 字段 key / 枚举值 / 权限清单与接口响应、旧 `*_view_model.cpp` 的 `enums_dict`、`PermissionID` 常量逐一对齐，并固化在配置中 |

### 对 `recordframework` 的扩展

框架代码位于 `omc/framework/`，在 addressbook 版本基础上做了向后兼容的增强（均通过 JSON 配置启用，不改旧行为）：

- **`EnumOption.tone`**：`options[].tone` 取 `green / red / amber / blue / gray / purple / pink`，表格与详情按色调绘制胶囊标签。
- **`TableStyle::Money`**：千分位、固定两位小数、右对齐（`QLocale(Chinese, China)`）。
- **`TableStyle::Pnl`**：带正负号，红涨绿跌（`#D92D20` / `#067647`）。
- **`TableStyle::Masked`**：表格中显示 `••••••`，表单中对应 `QLineEdit` 为密码模式。
- **`RecordQuery` / `RecordPage` / `RecordRepository::queryPage`**：统一分页查询抽象（关键字 / 字段过滤 / 日期范围 / `offset` / `limit`）。本地仓储在内存中过滤 + 分页，远程仓储映射为接口参数由服务端处理；约定**带字段条件时忽略分页、一次返回全部匹配记录**（与 OMS 接口实测行为一致），`limit <= 0` 取全部。
- **`RecordSchema.filterFields`**：声明本地仓储模式下的下拉筛选字段（如账号状态、账号类型、柜台类型），页面据此生成筛选下拉框。
- **`RecordEditDialog::setReadOnlyView(bool)` / `setDeleteVisible(bool)`**：只读模块（委托、撤单、持仓、成交、登录日志、网关会话）打开弹窗时标题为"查看 xx"并带"只读"标签、隐藏删除；可编辑模块按配置显示删除按钮。

## 在线接口模式与 FAKE_DATA_MODE

### 在线模式（默认）

- **登录**：登录窗口默认「在线校验」，选中站点后调用 `POST http://<ip>:9999/login`（`{username, password, auth_mac, auth_ip}`），服务端以 `Set-Cookie` 下发会话；成功后解析 `user_permissions` 映射角色名称（`10000` 系统管理员 / `10001` 业务运营人员）。登录失败直接展示接口 `err_msg`（如「账号或密码错误」）。也可用 `--host <ip> --user <账号> --password <密码>` 直接在线登录。
- **查询（服务端分页 + 日期范围 + 条件字段）**：
  - 每个模块在 `omc.json` 的 `api` 块中声明接口路径与查询能力：`list`、`queryFields`、`fixedQuery`、`dateRange` / `dateField`。
  - 列表请求按 `fixedQuery` + 条件字段 + （`dateRange` 模块）`begin_date` / `end_date` 组装查询参数；**无条件字段时携带 `offset` / `limit`**，用返回的 `all_cnt` 作为总条数；**带条件字段时不带 `offset` / `limit`**，一次返回全部匹配记录。
  - `order` / `cancel_order` / `execution` / `signlog` 必须携带 `begin_date` / `end_date`，页面提供日期范围选择（默认 `2023-01-01` ~ 今天）。
  - 页面分页条支持每页 `20 / 50 / 100 / 200 / 500 / 1000 / 2000 / 5000 / 10000` 条、上一页 / 下一页 / 跳页 / 刷新，并显示「当前查询第 x-y 条，共 N 条（本页 M 条）」。
  - **翻页即在线请求**：上一页 / 下一页 / 跳页 / 改每页条数都会以新的 `offset` / `limit` 重新调用列表接口（与旧客户端 `BaseManageView` 的 `offset_` / `limit_` / `page_no_` 逻辑一致），表格只渲染当页返回的数据，不在本地切片；写操作与工作台概览也走接口（`limit=1` 取总数、工作台日志/网关按小页 `limit` 查询），不会整表拉取。
  - 接口原始记录按 Schema 归一化：17 位数字时间戳（`yyyyMMddHHmmsszzz`）→ ISO 8601 并按 `yyyy-MM-dd HH:mm:ss` 显示、数组 → 逗号拼接、枚举 / 布尔 / 浮点类型对齐、密码字段不回填置空。
- **表格列与旧客户端对齐**：各模块表格列覆盖旧 `*_view_model` 的 `fields_for_table`（订单含更新日期时间 / 撤单时间 / 策略编号 / 子账号 / 系统单号 / 拒单说明 / 终端单号，撤单、成交、持仓、登录日志、资金账号、证券信息、网关等同样补全）；网关接口字段 `username` 与配置一致。
- **新增 / 修改 / 删除**：按 `api.create` / `api.update` / `api.delete`（默认回退 `list`）与对应方法调用；新增时合并 `createDefaults`（支持 `S${cust_code}` 等占位，如个人交易员 `username = "S" + cust_code`、初始密码 `123123`）；修改时带 `id` 且不回传 `is_init_pass`、空密码不覆盖。
- **表单输入校验**：沿用旧客户端 `FieldInfo.limit` 规则，由 `omc.json` 的 `schema.fields[].pattern` / `patternHint` / `required` / `min` / `max` 驱动；姓名（2-32 位非特殊字符）、客户代码 / 资金账号（8 位非零数字）、授权 IP（分号分隔多个 IPv4）、授权 MAC（分号分隔多个大写 MAC）在输入阶段挂接 `QRegularExpressionValidator`，提交及仓储层再做统一校验；IP / MAC 允许 `*` 表示不限。
- **业务动作**：`reset_password` / `permissions` / `roles` / 关联绑定等按 `api.actions` 模板发送请求，例如：
  - 个人交易员重置密码：确认后 `PUT /data/tradeuser {id, password:"123123", is_init_pass:1}`；机构交易员重置为 `123321`；
  - 资金账号与个人资金账号：与旧版一致，不提供新建 / 删除 / 作废，仅「修改信息 / 刷新表单 / 导出」；
  - 角色权限：先 `GET /data/role_permission?role_id=<id>` 回填已选权限，保存时 `PUT /data/role_permission?special_update=role_permission {role_id, permission_id_list:[...]}`；
  - 机构交易员绑定资金账号 / 大V：`/data/pro_tradeuser_account`、`/data/tradeuser_group`（`special_update=tradeuser_account`）；个人交易员解除绑定：`PUT /data/tradeuser_account?special_update=tradeuser_account {trader_id, account_id_list}`。
- **会话失效**：接口返回 `code=-2`（`no login`）时提示「登录会话已失效」并回到登录窗口。

### FAKE_DATA_MODE（编译期离线演示）

- 正常构建（默认 `OMC_FAKE_DATA_MODE=OFF`）不包含 `OmcFakeBackend`，登录页只有正常在线登录，**没有离线演示开关，也没有 `--offline` / `--skip-login`**。
- `cmake -S . -B build-fake -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt -DCMAKE_BUILD_TYPE=Release -DOMC_FAKE_DATA_MODE=ON` 构建后，启动即进入离线演示：应用仍创建 `OmcApiClient` 并设置站点/账号，但 `OmcApiClient::request()` 在发出网络请求前调用 `OmcFakeBackend` 生成 `{code,data,item_cnt,all_cnt,err_msg}`，再由统一响应解析流程处理。
- `OmcFakeBackend` 按 `method` / `path` / 查询参数匹配模块与接口：列表通过本地 JSON 仓储执行过滤、日期范围、分页和候选关联；新增、修改、删除、角色权限、用户角色绑定、交易员资金账号绑定/大V绑定均按 OMS 的 HTTP 方法和路径模拟，覆盖 `OmcRemoteRepository`、`RbacService`、`OmcModulePage` 的在线分支。
- 每个模块对应一个 `<dataDir>/<moduleKey>.json`（`JsonRecordRepository`），文件不存在时从 `omc.seed.json` 导入。`/data/account` 等共享路径按 `cust_id`、请求体和最近列表上下文区分模块；交易员角色与机构交易员分配独立主键号段，保证 `role_id` / `trader_id` 能唯一映射。
- 本地数据由仓储层批量写入（JSON 后端一次落盘），不依赖测试环境可用性。`--autotest` 直接构造本地仓储验证离线仓储语义；`FAKE_DATA_MODE` 构建额外提供 `tst_omc` 的 `fakeApiWorkflow` 用例验证模拟 API 链路。

## 接口数据来源（tools/fetch_seed.py）

旧工程 `rsc/data/` 里是一批后端接口响应样例（`{code, data, item_cnt, err_msg}` 信封，2025-06 导出，覆盖不全）。`tools/fetch_seed.py` 直接调用测试环境的 OMS HTTP 接口拉取完整数据并生成 `config/omc.seed.json`：

```bash
cd omc
python3 tools/fetch_seed.py \
  --host 172.16.106.53 --host 172.16.97.168 \
  --user admin --password '<接口登录密码>' \
  --samples-dir /Users/viviwu/WorkSpace/csp/code/omc/rsc/data
```

脚本行为（仅依赖 Python 3 标准库）：

- `POST /login`（`username` / `password` / `auth_mac` / `auth_ip`）登录并维护 Cookie；密码只用于当次请求，不写入任何文件。
- 查询参数与接口要求一致：列表统一带 `offset=0&limit=10000`；`/data/order`、`/data/cancel_order`、`/data/execution`、`/data/signlog` 携带 `begin_date=20230101&end_date=<今天>`；账号按固定条件分别拉取（`cust_id=0` → 资金账号、`cust_id=-1` → 个人资金账号 / 个人交易员）。
- 第一个 `--host` 为主站点（默认 QW），拉取全部模块；仍为空的模块依次用后续站点补齐。
- `/data/sec_info` 只能按证券代码查询，脚本按常见代码逐只查询合并。
- 网关接口（`/gateway/get_tradegateway_info`、`/gateway/get_marketgateway_info`）在测试环境返回 0 条，用 `--samples-dir` 下的 `tradegateway.json` / `marketgateway.json` 兜底；`sec_info.json` 同理。
- 按 `omc.json` 的 Schema 过滤字段并归一化：数字时间戳（`yyyyMMddHHmmss` / `yyyyMMddHHmmsszzz`）转 ISO 8601；数组字段（`subscribed_symbols`、`account_id`）以英文逗号拼接；密码字段统一置空；角色记录的 `permission_ids` 由 `/data/role_permission` 与角色 id 关联计算；枚举值不在配置中时打印 `[枚举不匹配]` 警告。
- 采样：`signlog` 按 `sign_time` 倒序保留最近 200 条，其余模块全量保留。
- 可选 `--augment-legacy`：配合 `--samples-dir` 追加旧工程 `rsc/data` 中数据量更大的委托 / 成交 / 持仓样例（保留实时抓取数据在前，旧样例追加在后），便于测试分页与 UI 性能。

当前种子（共 **11659** 条）：

| 模块 | 条数 | 模块 | 条数 | 模块 | 条数 |
| --- | --- | --- | --- | --- | --- |
| 资金账号 `legacy_acct` | 10 | 下单委托 `order` | 5305 | 系统管理人员 `operator` | 4 |
| 个人交易员 `indi_trader` | 6 | 撤单委托 `cancel_order` | 111 | 管理员角色 `adminuser_role` | 3 |
| 个人资金账号 `indi_acct` | 6 | 账户持仓 `position` | 495 | 交易员角色 `tradeuser_role` | 2 |
| 用户信创迁移 `trader_migration` | 4 | | | | |
| 管理人信息 `institution` | 3 | 成交回报 `execution` | 5298 | | |
| 产品信息 `product` | 5 | 协议管理 `agreement` | 1 | 证券板块交易规则 `sec_type_info` | 9 |
| 机构交易员 `inst_trader` | 10 | 系统配置 `config` | 151 | 证券交易规则 `sec_info` | 9 |
| 交易员绑定信息 `trader_acct_pair` | 11 | 登录日志 `signlog` | 200 | 交易网关 `trade_gateway` | 4 |
| | | | | 行情网关 `market_gateway` | 7 |

其中 `legacy_acct` 取 `cust_id = 0` 的存量账号，`indi_acct` 取 `cust_id = -1` 的个人账号（与接口 `/data/account?cust_id=0` / `cust_id=-1` 的返回一致）；`indi_trader` 同样取 `/data/tradeuser?cust_id=-1` 的个人交易员。

## 功能特性

- **登录**：无边框圆角卡片，左侧渐变品牌区自绘、右侧表单；站点下拉 + 站点管理弹窗；密码明文切换；`QUSwitch` 记住账号与站点（`QSettings` 持久化，含上次站点 IP 自动选中）；正常构建真实调用站点登录接口，失败展示接口错误；`FAKE_DATA_MODE` 构建由 `OmcApiClient` 返回本地模拟响应；退出登录或会话失效回到登录窗口。
- **主窗口**：侧边栏按分组导航并支持关键词过滤、当前项高亮；顶栏面包屑 + 站点/用户 Chip（`FAKE_DATA_MODE` 显示「模拟数据 · 本地」）+ 退出登录；多标签工作区（工作台固定不可关闭，模块首次打开懒加载、再次点击复用标签，标签可关闭）；状态栏只显示就绪信息，**无任何行情组件**。
- **工作台**：自绘磁贴快捷入口、统计卡（模块数 / 个人交易员 / 资金账号 / 在线网关）、最近登录（按 `sign_time` 倒序）、网关会话状态；业务操作后自动刷新。
- **模块页**：
  - 条件区：日期范围（`api.dateRange` 模块，默认 `2023-01-01` ~ 今天）、接口条件字段输入框（`api.queryFields`，回车或点击「查询」生效）、查询 / 重置；直接使用本地仓储时额外提供关键词搜索（180ms 防抖）与 `filterFields` 下拉筛选；
  - 表格：默认保持后端返回顺序（接口通常最新在前），点击表头排序、空状态、Toast、`Ctrl+C` 复制当前行、`Ctrl+F` 聚焦搜索；
  - 分页条：每页条数选择、上一页 / 下一页 / 跳页 / 刷新，显示「当前查询第 x-y 条，共 N 条（本页 M 条）」；带字段条件时一次返回全部匹配记录并禁用翻页；
  - 只读模块（交易数据 `order` / `cancel_order` / `position` / `execution`、`signlog`、证券信息、网关、绑定关系）双击或回车不弹出编辑表单，表头提示「只读数据，不支持编辑」；
  - 新建 / 编辑表单按字段级可见性 `inCreate` / `inEdit` 呈现当前模式允许输入或查看的字段（对齐旧版 `fieldsForNew()` / `fieldsForUpdate()`）：主键、时间戳等自动生成字段默认不进入任何表单，只读字段（如个人资金账号新建时的交易员信息）以只读控件展示，编辑时隐藏字段保留原值；
  - 新建 / 双击或 Enter 编辑 / 删除确认；导出当前页为 CSV（UTF-8 BOM、原子写入）。
- **业务动作**（在线走接口模板、离线走本地等价实现）：
  - `reset_password`：`QUInputDialog` 密码模式，最少 6 位；在线 / `FAKE_DATA_MODE` 调用 `api.actions.reset_password`（如 `PUT /data/tradeuser {id, password, is_init_pass:1}`），直接使用本地仓储时写入 `password` 并清除 `is_init_pass`；
  - `nullify`：`QUNoticeDialog::confirm` 确认后作废账号（个人资金账号 `state=0` 并备注"已作废"；交易员在线 `PUT /data/tradeuser {id, state:-1}`）；
  - `permissions`：`RolePermissionDialog`（委托 `RbacPermissionSelector`）按角色类别只展示对应分类的权限（管理员角色仅 24 项管理权限、交易员角色仅 3 项交易权限），支持搜索、仅看已选、分类全选/清空、高危权限二次确认与变更摘要；在线 / `FAKE_DATA_MODE` 先读取 `/data/role_permission?role_id=` 回填、保存时 `PUT /data/role_permission?special_update=role_permission`，直接使用本地仓储时写回 `permission_ids`；
  - `roles`：`RbacUserRoleEditor` 用户角色授权（仅 `operator` / `indi_trader` / `inst_trader` 三类登录用户），在线 / `FAKE_DATA_MODE` 读写 `/data/adminuser_role` 或 `/data/tradeuser_role`，直接使用本地仓储时写 `role_ids`；
  - `export`：导出当前页（含当前条件）为 CSV。
- **独立 RBAC UI 框架（`src/rbac/`）**：不再把授权关系硬塞进单记录 `RecordEditDialog`，而是提供两个专用组件与支撑层：
  - `RbacRoleEditor`：新建 / 编辑角色时同屏配置角色信息与对应类别权限，一次保存（在线先写角色信息再写 `/data/role_permission`，失败明确告知未生效部分；离线合并为一次写入）；
  - `RbacUserRoleEditor`：用户角色授权查看 / 编辑，按用户类型隔离候选角色，带授权变更预览、高危角色二次确认与清空角色确认；
  - `RbacPermissionSelector` / `RbacChangePreview` / `RbacService`：共用勾选交互、影响预览与在线/离线协调。
  - **双向类别隔离（安全边界）**：管理用户（只能登录 OMC）仅可授予管理员角色、仅可勾选管理类权限；交易用户（个人交易员 / 机构交易员，只能登录交易客户端）仅可授予交易员角色、仅可勾选交易类权限。隔离由配置 `rbacCategory` 声明，在 UI、Service 与保存校验三层同时强制，跨类别角色或权限一律拒绝。
- **明暗双主题**：「典雅白」与「时尚黑」，主要是黑白灰背景与文字层级变换，品牌橙（以世纪证券 Logo 橙色 `#EB5A17` 为基准）、状态色、徽章与红涨绿跌等彩色配置保持不变；登录窗口右上角与主窗口顶栏均可切换「典雅白 / 时尚黑 / 跟随系统」，选择写入 `QSettings`；`跟随系统`（默认）通过 `QStyleHints::colorScheme` 监听 macOS/Windows 系统外观并实时切换，也可用 `--theme` 临时指定。
- **数据存储**：在线模式全部数据来自站点接口；`FAKE_DATA_MODE` 下默认写入系统应用数据目录（`QStandardPaths::AppDataLocation`，macOS 为 `~/Library/Application Support/CSCO/omc`），可用 `--data-dir` 指定，每个模块一个 `<moduleKey>.json`，首次访问时若文件不存在则从 `config/omc.seed.json` 导入示例数据（`--no-seed` 可关闭）。正常构建不包含这套离线入口。

## 模块清单（21 个菜单模块 + 1 个隐藏子模块 `product_acct` / 6 个分组）

| 分组 | 模块 | key | 接口 | 增删改 | 业务动作 | 查询条件（在线参数 / 离线过滤） |
| --- | --- | --- | --- | --- | --- | --- |
| 客户管理 | 资金账号 | `legacy_acct` | `/data/account` | 可增改删 | 作废账号、导出 | `account_no` / `cust_code`、固定 `cust_id=0` |
| 客户管理 | 个人交易员 | `indi_trader` | `/data/tradeuser` | 可增改（状态在编辑表单中调整） | 重置密码、角色授权、导出 | `username` / `name` / `cust_code`、固定 `cust_id=-1` |
| 客户管理 | 个人资金账号 | `indi_acct` | `/data/account` | 可增改删 | 作废账号、导出 | `account_no` / `cust_code`、固定 `cust_id=-1` |
| 客户管理 | 管理人信息 | `institution` | `/data/institution` | 可增改删 | 导出 | — |
| 客户管理 | 产品信息 | `product` | `/data/cust` | 可增改删 | 导出；右键菜单：修改信息、刷新表单、新增 / 修改 / 删除产品资金账号 | `cust_code` |
| 客户管理 | 机构交易员 | `inst_trader` | `/data/pro_tradeuser` | 可增改（状态在编辑表单中调整） | 重置密码、角色授权、导出 | `username` / `name` / `institution_id` |
| 客户管理 | 交易员绑定信息 | `trader_acct_pair` | `/data/show_pro_tradeuser` | 只读 | 导出 | `username` / `name` |
| 交易数据 | 下单委托 | `order` | `/data/order` | 只读 | 导出 | 日期范围（`create_time`）、`account_no` / `symbol` |
| 交易数据 | 撤单委托 | `cancel_order` | `/data/cancel_order` | 只读 | 导出 | 日期范围（`create_time`）、`account_no` / `symbol` |
| 交易数据 | 账户持仓 | `position` | `/data/position` | 只读 | 导出 | `symbol` / `account_no` / `id` |
| 交易数据 | 成交回报 | `execution` | `/data/execution` | 只读 | 导出 | 日期范围（`exec_time`）、`account_no` / `symbol` |
| 运营管理 | 系统管理人员 | `operator` | `/data/adminuser` | 可增改删 | 重置密码、角色授权、导出 | `username` / `name` |
| 运营管理 | 管理员角色 | `adminuser_role` | `/data/admin_role` | 可增改删 | 权限配置、导出 | — |
| 运营管理 | 交易员角色 | `tradeuser_role` | `/data/trader_role` | 可增改删 | 权限配置、导出 | — |
| 合规风控 | 协议管理 | `agreement` | `/data/agreement` | 可增改删 | 导出 | `agreement_type` |
| 系统运维 | 证券板块交易规则 | `sec_type_info` | `/data/sec_type_info` | 只读 | 导出 | — |
| 系统运维 | 证券交易规则 | `sec_info` | `/data/sec_info` | 只读 | 导出 | `stock_code` |
| 系统运维 | 登录日志 | `signlog` | `/data/signlog` | 只读 | 导出 | 日期范围（`sign_time`）、`account_no` |
| 系统运维 | 系统配置 | `config` | `/data/config` | 可增改删 | — | `module_name` / `instance_name` |
| 网关监控 | 交易网关 | `trade_gateway` | `/gateway/get_tradegateway_info` | 只读 | 导出 | `username` |
| 网关监控 | 行情网关 | `market_gateway` | `/gateway/get_marketgateway_info` | 只读 | 导出 | `username` |

`FAKE_DATA_MODE` 默认账号：`admin / admin123`（超级管理员）、`ops / ops123`（运维人员）；默认站点：`QW 172.16.106.53`、`UAT 172.16.97.168`、`生产 10.20.30.41`。正常在线模式使用站点接口的真实管理员账号与密码登录。
角色权限清单按类别拆分：管理员角色仅 24 项管理权限，交易员角色仅 3 项交易权限（共 27 项），权限编号与旧工程 `PermissionID` 常量一致（`10000` 系统管理员、`10121` 资金账号、`10` 一键撤单、`8`/`100` 盘前条件撤单等）。

## 目录结构

```text
omc/
├── CMakeLists.txt                 # 引入父工程 QUControl，构建 omc_core 静态库与 omc 可执行程序
├── config/
│   ├── omc.json                   # 应用配置：分组、21 个模块 Schema、站点、账号、分类权限清单
│   └── omc.seed.json              # 示例数据（11659 条：测试环境抓取 + 旧工程大宗委托/成交/持仓样例）
├── tools/
│   └── fetch_seed.py              # OMS HTTP 接口数据抓取 → omc.seed.json（仅标准库）
├── resources/
│   ├── omc_resources.qrc          # 世纪证券 Logo 资源（Qt 资源，随程序编译内嵌）
│   ├── csco-logo4.png             # 世纪证券官方完整 Logo（登录页）
│   └── csco-logo-mark.png         # 从官方 Logo 裁切的圆形标识（侧边栏 / 窗口图标）
├── framework/                     # 通用记录框架 recordframework（从 addressbook 复用并扩展）
│   ├── model/                     # Field / RecordSchema / Validator / Lifecycle / Search / TableModel
│   ├── storage/                   # Repository 基类 + SQLite / JSON / CSV 后端
│   ├── viewmodel/                 # RecordViewModel
│   ├── view/                      # RecordFormWidget / RecordEditDialog / RecordTableDelegate / RecordTheme
│   └── app/                       # RecordConfig（配置加载，供框架独立使用）
├── src/
│   ├── main.cpp
│   ├── app/
│   │   ├── omc_config.h/.cpp      # OmcConfig：分组 / 站点 / 账号 / 权限 / 模块 Schema 与接口映射 OmcApiDef / 示例数据
│   │   ├── omc_store.h/.cpp       # OmcStore：在线走 OmcRemoteRepository，本地模式懒加载 JSON 仓储与示例数据
│   │   ├── omc_app.h/.cpp         # 命令行解析、正常/FAKE_DATA_MODE 登录→主窗口会话循环、截图
│   │   └── omc_autotest.cpp       # 内置端到端自测（107 项检查）
│   ├── net/
│   │   ├── omc_api_client.h/.cpp  # OMS HTTP 客户端：Cookie 会话、同步请求、登录与权限解析、会话失效信号；FAKE_DATA_MODE 注入模拟信封
│   │   ├── omc_fake_backend.h/.cpp # FAKE_DATA_MODE：用本地 RecordRepository 模拟 OMS 查询/写/动作/绑定接口
│   │   └── omc_remote_repository.h/.cpp # 接口记录仓储：服务端查询 / 分页 / 日期范围 / 增删改 / 动作模板
│   ├── rbac/                      # 独立 RBAC UI 框架：RbacService / RbacPermissionSelector / RbacChangePreview / RbacRoleEditor / RbacUserRoleEditor
│   └── view/
│       ├── omc_theme.h/.cpp       # 典雅白 / 时尚黑双主题样式表
│       ├── login_window.h/.cpp    # 登录窗口
│       ├── site_manager_dialog.h/.cpp    # 站点管理（QUDialog）
│       ├── role_permission_dialog.h/.cpp # 独立角色权限配置弹窗（委托 RbacPermissionSelector）
│       ├── omc_dashboard.h/.cpp   # 工作台
│       ├── omc_module_page.h/.cpp # 通用模块页：条件查询 / 日期范围 / 分页条 / 表格 / 编辑弹窗 / 业务动作 / 导出
│       └── omc_main_window.h/.cpp # 主窗口：侧边栏 / 顶栏 / 多标签 / 状态栏
├── tests/
│   ├── CMakeLists.txt
│   └── tst_omc.cpp                # Qt Test 单元测试
└── docs/                          # 离屏生成的界面截图
```

## 构建与运行

依赖 Qt 6（Widgets、Sql、Network，测试另需 Test）与 CMake ≥ 3.16，C++17。`omc/CMakeLists.txt` 会以子目录方式引入父工程 `QtUiControls` 并只构建 `QUControl` 库。

```bash
cd omc
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/omc
```

构建后 `config/` 会复制到可执行文件旁，直接运行 `./build/omc` 即可找到默认配置。

### FAKE_DATA_MODE 离线演示构建

```bash
cmake -S . -B build-fake -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
  -DCMAKE_BUILD_TYPE=Release -DOMC_FAKE_DATA_MODE=ON
cmake --build build-fake
QT_QPA_PLATFORM=offscreen ./build-fake/omc --online-check --host 127.0.0.1 \
  --user admin --password admin123 --data-dir /tmp/omc-fake-data
```

该构建默认不访问网络：普通启动时在登录页使用配置中的演示账号（`admin / admin123`、`ops / ops123`）即可进入，顶栏与状态栏显示「模拟数据」；`--online-check` 会验证全部 23 个模块查询、分页、条件查询、角色权限读取和 `config` 增改删。需要重新生成种子时可用：

```bash
python3 tools/fetch_seed.py --host <测试站点> --password '<密码>' \
  --samples-dir /Users/viviwu/WorkSpace/csp/code/omc/rsc/data --augment-legacy
```

### 命令行

| 参数 | 说明 |
| --- | --- |
| `-c, --config <path>` | 应用配置文件（默认 `config/omc.json`，也可用可执行文件旁的 `config/`） |
| `-d, --data-dir <dir>` | `FAKE_DATA_MODE` 本地仓储数据目录（默认系统应用数据目录） |
| `--host <ip>` | 直接以指定站点 IP 在线登录并进入主窗口（需配合 `--user` / `--password`；也可配合 `--shot` 在线截图验证） |
| `--user <name>` | 配合 `--host`：登录账号（默认取配置中的首个账号） |
| `--password <pwd>` | 配合 `--host`：登录密码 |
| `--online-check` | 配合 `--host`：在线校验全部模块查询、服务端 `offset`/`limit` 分页、条件查询、角色权限读取与 `config` 临时记录增改删后退出 |
| `--no-seed` | 仅 `FAKE_DATA_MODE` 构建：本地数据文件不存在时不写入示例数据 |
| `--shot <path>` | 将主窗口渲染为 PNG 后退出 |
| `--shot-module <key>` | 配合 `--shot`：截图前打开指定模块标签页 |
| `--shot-login <path>` | 将登录窗口渲染为 PNG 后退出 |
| `--shot-dialog <path>` | 打开指定弹窗并渲染为 PNG 后退出 |
| `--dialog-module <key>` | 配合 `--shot-dialog`：弹窗所属模块 |
| `--dialog-kind <kind>` | 配合 `--shot-dialog`：`edit`（默认）/ `permissions` / `password` / `site` |
| `--autotest` | 运行内置端到端自测后退出（直接构造本地仓储） |
| `--theme <mode>` | 界面配色：`system`（跟随系统，默认）/ `light`（典雅白）/ `dark`（时尚黑）；仅本次运行生效，不覆盖已保存的偏好 |

在线登录并截图验证（示例）：

```bash
QT_QPA_PLATFORM=offscreen ./build/omc --config config/omc.json \
  --host 172.16.106.53 --user admin --password '<接口登录密码>' \
  --shot /tmp/omc_online_order.png --shot-module order
```

离屏截图示例：

```bash
export QT_QPA_PLATFORM=offscreen
./build/omc --data-dir /tmp/omc-shots --shot-login docs/login.png
./build/omc --data-dir /tmp/omc-shots --shot docs/dashboard.png
./build/omc --data-dir /tmp/omc-shots --shot docs/module_accounts.png --shot-module legacy_acct
./build/omc --data-dir /tmp/omc-shots --shot docs/module_orders.png --shot-module order
./build/omc --data-dir /tmp/omc-shots --shot-dialog docs/dialog_edit.png --dialog-module indi_trader --dialog-kind edit
./build/omc --data-dir /tmp/omc-shots --shot-dialog docs/dialog_permissions.png --dialog-module adminuser_role --dialog-kind permissions
./build/omc --data-dir /tmp/omc-shots --shot-dialog docs/dialog_password.png --dialog-kind password
./build/omc --data-dir /tmp/omc-shots --shot-dialog docs/dialog_site.png --dialog-kind site
```

## 配置说明

`config/omc.json` 顶层字段：

```jsonc
{
  "appName": "OMC",
  "appTitle": "CSP-OMC 运营运维管理端",
  "appSubtitle": "...",
  "version": "2.0.0",
  "groups":   [ { "name": "客户管理", "modules": ["legacy_acct", "..."] } ],
  "sites":    [ { "name": "QW", "ip": "172.16.106.53" } ],
  "users":    [ { "username": "admin", "password": "admin123", "name": "系统管理员", "role": "超级管理员" } ],
  "permissions": { "adminuser_role": [ { "category": "管理权限", "name": "资金账号", "permission_id": 10121 } ] },
  "modules": {
    "legacy_acct": {
      "group": "客户管理", "icon": "资",
      "canCreate": true, "canEdit": true, "canDelete": true,
      "actions": ["nullify", "export"],
      "api": {
        "list": "/data/account",
        "create": "/data/account", "update": "/data/account", "delete": "/data/account",
        "fixedQuery": { "cust_id": "0" },
        "queryFields": ["account_no", "cust_code"],
        "createDefaults": { "cust_id": 0, "state": 1, "type": 1, "is_primary": 1, "currency_type": 1 },
        "actions": {
          "nullify": { "method": "PUT", "path": "/data/account", "body": { "id": "$id", "state": 0 } }
        }
      },
      "schema": {
        "name": "legacy_acct", "title": "资金账号", "subtitle": "...",
        "recordLabel": "资金账号", "displayField": "account_no",
        "searchFields": ["account_no", "name", "trader_name", "trader_username", "info"],
        "filterFields": ["state", "type", "counter_type"],
        "fields": [ /* 字段定义 */ ]
      }
    }
  }
}
```

字段（`schema.fields[]`）常用属性：`key`、`name`、`type`（`string` / `int` / `double` / `bool` / `date` / `datetime` / `enum` / `optionstr`）、`required`、`editable`、`inTable`（表格列可见性，默认 `true`）、`inCreate` / `inEdit`（新建 / 编辑表单可见性，默认跟随 `editable`；`autoFill` 自动生成字段的 `editable` 自动为 `false`，因此主键、创建/更新时间默认不出现在表单中；显式写 `true` 可让只读字段以只读控件出现在表单中）、`width`、`default`、`placeholder`、`pattern` / `patternHint`、`options`（枚举项可带 `tone`）、`tableStyle`（`badge` / `money` / `pnl` / `masked`）、`decimals`、`autoFill`。

**新增一个业务模块**：在 `omc.json` 的 `modules` 中追加一份 Schema，并把 key 加入对应分组的 `modules` 数组，必要时在 `omc.seed.json` 追加示例记录——无需改 C++。

模块的 `api` 块字段：`enabled`（默认 `true`）、`list` / `create` / `update` / `delete`（为空时回退 `list`）、`createMethod`（默认 `POST`）/ `updateMethod`（默认 `PUT`）/ `deleteMethod`（默认 `DELETE`）、`updateSpecial`（修改时附加 `special_update` 参数）、`dateRange` + `dateField`（显示日期范围并携带 `begin_date` / `end_date`）、`queryFields`（条件输入框与接口查询参数）、`fixedQuery`（固定查询参数，如 `cust_id`）、`createDefaults`（新增默认值，值支持 `$id` / `${field}` 占位）、`actions`（动作 id → `{method, path, specialUpdate, body}` 模板，`body` 值支持 `$id` / `${field}` 占位，整串占位保留 JSON 类型）。

**新增一个业务动作**：在模块 `api.actions` 中配置接口模板（在线 / `FAKE_DATA_MODE` 执行），在 `actions` 列表声明动作名，并在 `OmcModulePage::runAction` 中增加一个分支（含直接本地仓储等价实现与确认/输入弹窗）；按钮、选中校验、结果 Toast 自动生效。

## 测试

```bash
# 单元测试（Qt Test，offscreen）
ctest --test-dir build --output-on-failure

# 端到端自测（配置 / 示例数据 / 显示规则 / 登录窗口 / 主窗口导航与标签 / 搜索筛选 / 弹窗校验与 CRUD / 业务动作 / 权限弹窗 / CSV 导出 / 工作台刷新）
QT_QPA_PLATFORM=offscreen ./build/omc --autotest
```

当前结果：常规构建 `tst_omc` 18 个测试函数全部通过；`FAKE_DATA_MODE` 构建额外运行 `fakeApiWorkflow`（19 个测试函数全部通过），覆盖假登录成功/失败、23 个模块查询、订单 5305 条分页、`symbol` 条件查询、`config` 增改删、管理员 / 交易员角色权限读写、交易员角色绑定与机构交易员资金账号绑定。`--autotest` 输出 `OMC autotest: 119 passed, 0 failed`（本地仓储端到端自测）。`FAKE_DATA_MODE` 构建的 `--online-check` 输出 `OMC online check: 32 passed, 0 failed`（23 个模块查询、订单 `offset=0/5` 分页、`sec_info` 条件查询、角色权限读取与 `config` 临时记录增改删）。

## 说明

- 本工程**不接入行情 API**，不包含 `quote_api` / `quote_spi`、行情监测与 `quota_status_bar`；`market_gateway` 模块仅作为行情网关会话监控（只读）存在。
- 弹窗统一复用 `QUControl`：`QUDialog`（无边框圆角、纯扁平、无投影）、`QUNoticeDialog`、`QUInputDialog`、`QUSwitch`。
- 在线模式对测试环境实测确认：`order` / `cancel_order` / `execution` / `signlog` 缺少 `begin_date` / `end_date` 返回 `Param Error`；带字段条件（如 `account_no`、`symbol`）时接口一次返回全部匹配且不返回 `all_cnt`；`/data/sec_info` 不带 `stock_code` 返回 `can't query all data of the SecInfo.`，故配置 `requireFilter` 提示先输入证券代码；网关接口在测试环境为空，种子数据使用旧工程样例兜底。
- 代码文件均带 Doxygen 文件头（`@file` / `@brief` / `@author wuxw`）。
